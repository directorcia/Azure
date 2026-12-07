#include <Arduino.h>
#include <WebServer.h>
#include <WiFi.h>
#include <string.h>

#include "control_page.h"
#include "kinematics.h"
#include "wifi_secrets.h"

namespace {
constexpr int kServoRx = 35;
constexpr int kServoTx = 12;
constexpr int kReceiveEnable = 13;
constexpr int kTransmitEnable = 14;
constexpr int kPwmPin = 15;
constexpr int kPwmChannel = 0;
constexpr int kPumpPin1 = 21;
constexpr int kPumpPin2 = 19;
constexpr int kValvePin1 = 18;
constexpr int kValvePin2 = 5;
constexpr unsigned long kReleaseTimeMs = 500;
constexpr unsigned long kMoveTimeMs = 2000;
constexpr unsigned long kJogLeaseMs = 700;
constexpr unsigned long kPatternLeaseMs = 1500;
constexpr unsigned long kPatternSettleMs = 800;
constexpr int kPatternMsPerUnit = 20;

enum class SuctionState { Off, Holding, Releasing };
HardwareSerial servoBus(2);
WebServer server(80);
SuctionState suctionState = SuctionState::Off;
unsigned long releaseStarted = 0;
bool wifiConnected = false;
unsigned long lastAddressPrint = 0;
uint8_t activeServo = 0;
int activeTarget = 0;
bool xyzMoving = false;
int xyzTargets[3];
unsigned long activeDuration = 0;
bool jogging = false;
String jogToken;
unsigned long jogRenewed = 0;
int jogDirection = 0;
unsigned long pwmJogUpdated = 0;
unsigned long moveStarted = 0;
bool pwmEnabled = false;
bool pwmMoving = false;
int pwmPulse = 0;
int pwmStart = 0;
int pwmTarget = 0;
String lastError;
bool patternRunning = false;
bool patternExtreme = false;
bool patternHome = false;
String patternToken;
unsigned long patternRenewed = 0;
int patternStart[3];
uint8_t patternLeg = 0;
int patternPoint = 0;
int patternPointDirection = 1;
uint8_t patternAxis = 0;
uint8_t patternAxisOrder[3] = {0, 1, 2};
unsigned long patternPointsCompleted = 0;
unsigned long patternSegmentsCompleted = 0;
bool patternSegmentActive = false;
bool patternFinalSegment = false;
unsigned long sampleCount = 0;
unsigned long invalidSampleCount = 0;
float sampleMin[3];
float sampleMax[3];
struct PatternFailure {
  bool recorded = false;
  const char *reason = "";
  int point = 0;
  int servo = 0;
  int target = -1;
  int positions[3] = {-1, -1, -1};
  unsigned long pointsCompleted = 0;
  unsigned long segmentsCompleted = 0;
};
PatternFailure patternFailure;
struct GridReport {
  const char *state = "Not attempted";
  unsigned long attempts = 0;
  unsigned long reached = 0;
  int positions[3] = {-1, -1, -1};
};
GridReport gridReports[kinematics::kExtremePointCount];
bool gridPointAnnounced = false;

void reportGridPoint(const char *state, const int *positions = nullptr) {
  GridReport &report = gridReports[patternPoint];
  report.state = state;
  for (int i = 0; i < 3; ++i) report.positions[i] = positions ? positions[i] : -1;
  int targets[3];
  kinematics::extremePoint(patternPoint, targets);
  Serial.printf("Grid point %d/27: %s; target %d,%d,%d; feedback %d,%d,%d\n",
                patternPoint + 1, state, targets[0], targets[1], targets[2],
                report.positions[0], report.positions[1], report.positions[2]);
}

void recordPatternFailure(const char *reason, int servo, int target,
                          const int *positions = nullptr) {
  patternFailure.recorded = true;
  patternFailure.reason = reason;
  patternFailure.point = patternExtreme ? patternPoint + 1 : 0;
  patternFailure.servo = servo;
  patternFailure.target = target;
  patternFailure.pointsCompleted = patternPointsCompleted;
  patternFailure.segmentsCompleted = patternSegmentsCompleted;
  for (int i = 0; i < 3; ++i) {
    patternFailure.positions[i] = positions ? positions[i] : -1;
  }
  if (patternExtreme) reportGridPoint("Failed", positions);
}

void sendPacket(uint8_t *packet, size_t size) {
  uint8_t sum = 0;
  for (size_t i = 2; i < size - 1; ++i) {
    sum += packet[i];
  }
  packet[size - 1] = static_cast<uint8_t>(~sum);
  digitalWrite(kReceiveEnable, LOW);
  digitalWrite(kTransmitEnable, HIGH);
  servoBus.write(packet, size);
  servoBus.flush();
  digitalWrite(kTransmitEnable, LOW);
  digitalWrite(kReceiveEnable, HIGH);
}

bool readServoResponse(uint8_t servoId, uint8_t command, uint8_t *response,
                       size_t size) {
  while (servoBus.available()) {
    servoBus.read();
  }
  uint8_t request[] = {0x55, 0x55, servoId, 3, command, 0};
  sendPacket(request, sizeof(request));

  size_t count = 0;
  const unsigned long start = millis();
  while (millis() - start < 100) {
    if (!servoBus.available()) {
      delay(1);
      continue;
    }
    const uint8_t value = static_cast<uint8_t>(servoBus.read());
    if (count < 2 && value != 0x55) {
      count = 0;
      continue;
    }
    response[count++] = value;
    if (count == size) {
      uint8_t sum = 0;
      for (size_t i = 2; i < size - 1; ++i) {
        sum += response[i];
      }
      return response[2] == servoId && response[3] == size - 3 &&
             response[4] == command &&
             response[size - 1] == static_cast<uint8_t>(~sum);
    }
  }
  return false;
}

int readPosition(uint8_t servoId) {
  uint8_t response[8] = {};
  if (!readServoResponse(servoId, 28, response, sizeof(response))) return -1;
  const int position = response[5] | (response[6] << 8);
  return position <= 1000 ? position : -1;
}

bool readAngleLimits(uint8_t servoId, int &low, int &high) {
  uint8_t response[10] = {};
  if (!readServoResponse(servoId, 21, response, sizeof(response))) return false;
  low = response[5] | (response[6] << 8);
  high = response[7] | (response[8] << 8);
  return low <= high && high <= 1000;
}

void moveTo(uint8_t servoId, int position, uint16_t duration = kMoveTimeMs) {
  uint8_t packet[] = {
      0x55, 0x55, servoId, 7, 1,
      static_cast<uint8_t>(position), static_cast<uint8_t>(position >> 8),
      static_cast<uint8_t>(duration), static_cast<uint8_t>(duration >> 8),
      0};
  sendPacket(packet, sizeof(packet));
}

void stopMovement() {
  if (patternRunning && patternExtreme && gridPointAnnounced &&
      strcmp(gridReports[patternPoint].state, "Moving") == 0) {
    reportGridPoint("Stopped");
  }
  for (uint8_t id = 1; id <= 3; ++id) {
    if (!xyzMoving && activeServo != id) continue;
    uint8_t packet[] = {0x55, 0x55, id, 3, 12, 0};
    sendPacket(packet, sizeof(packet));
  }
  activeServo = 0;
  xyzMoving = false;
  jogging = false;
  jogToken = "";
  patternRunning = false;
  patternSegmentActive = false;
  patternToken = "";
  pwmMoving = false;
}

bool busy() {
  return activeServo != 0 || xyzMoving || pwmMoving || jogging || patternRunning;
}

void writePwm(int pulse) {
  ledcWrite(kPwmChannel, static_cast<uint32_t>(pulse) * 65536UL / 20000UL);
}

void updateSuction() {
  if (suctionState == SuctionState::Releasing &&
      millis() - releaseStarted >= kReleaseTimeMs) {
    digitalWrite(kValvePin2, LOW);
    suctionState = SuctionState::Off;
  }
}

void updateMovement() {
  if (jogging && millis() - jogRenewed >= kJogLeaseMs) {
    stopMovement();
    lastError = "Hold timed out; movement stopped.";
  }
  if (jogging && activeServo == 4) {
    const unsigned long elapsed = millis() - pwmJogUpdated;
    const int delta = elapsed / 5;
    if (delta > 0) {
      pwmPulse = constrain(pwmPulse + jogDirection * delta, 500, 2500);
      writePwm(pwmPulse);
      pwmJogUpdated += delta * 5;
      if (pwmPulse == 500 || pwmPulse == 2500) stopMovement();
    }
  }
  if (jogging && activeServo >= 1 && activeServo <= 3 &&
      millis() - moveStarted >= activeDuration + 20) {
    const int reached = readPosition(activeServo);
    if (reached < 0 || abs(reached - activeTarget) > 12) {
      lastError = "Jog position not confirmed; movement stopped.";
      stopMovement();
    } else {
      const int low = kinematics::lowerLimit(activeServo);
      const int high = kinematics::upperLimit(activeServo);
      const int target = constrain(reached + jogDirection * 40, low, high);
      if (target == reached) {
        stopMovement();
      } else {
        activeTarget = target;
        activeDuration = max(100, abs(target - reached) * 5);
        moveTo(activeServo, target, static_cast<uint16_t>(activeDuration));
        moveStarted = millis();
      }
    }
  }
  if (xyzMoving && millis() - moveStarted >= activeDuration + 300) {
    for (uint8_t id = 1; id <= 3; ++id) {
      const int reached = readPosition(id);
      if (reached < 0 || abs(reached - xyzTargets[id-1]) > 12) {
        lastError = "XYZ position not confirmed; movement stopped. Check the arm.";
        stopMovement();
        return;
      }
    }
    xyzMoving = false;
  }
  if (!jogging && !xyzMoving && !patternRunning && activeServo != 0 &&
      millis() - moveStarted >= activeDuration + 300) {
    const int reached = readPosition(activeServo);
    if (reached < 0 || abs(reached - activeTarget) > 12) {
      lastError = "Servo position not confirmed; movement stopped. Check the arm.";
      Serial.println(lastError);
      stopMovement();
    } else {
      activeServo = 0;
    }
  }
  if (pwmMoving) {
    const unsigned long elapsed = millis() - moveStarted;
    if (elapsed >= kMoveTimeMs) {
      pwmPulse = pwmTarget;
      pwmMoving = false;
    } else {
      pwmPulse = pwmStart + (pwmTarget - pwmStart) * static_cast<long>(elapsed) /
                                static_cast<long>(kMoveTimeMs);
    }
    writePwm(pwmPulse);
  }
}

void jsonError(int status, const char *error) {
  server.send(status, "application/json", String("{\"error\":\"") + error + "\"}");
}

bool validateRequest(bool changing = false) {
  server.sendHeader("Cache-Control", "no-store");
  server.sendHeader("X-Content-Type-Options", "nosniff");
  const String host = server.header("Host");
  const String ip = WiFi.localIP().toString();
  if (host != ip && host != ip + ":80") {
    jsonError(403, "Use the controller IP address.");
    return false;
  }
  if (changing && server.header("X-MaxArm-Request") != "1") {
    jsonError(403, "Missing control request header.");
    return false;
  }
  return true;
}

void setSuction() {
  if (!validateRequest(true)) {
    return;
  }
  const String action = server.arg("action");
  if (action == "hold") {
    if (suctionState == SuctionState::Releasing) {
      jsonError(409, "Wait for release to finish.");
      return;
    }
    digitalWrite(kValvePin2, LOW);
    digitalWrite(kPumpPin2, HIGH);
    suctionState = SuctionState::Holding;
  } else if (action == "release") {
    if (suctionState != SuctionState::Releasing) {
      digitalWrite(kPumpPin2, LOW);
      digitalWrite(kValvePin2, HIGH);
      releaseStarted = millis();
      suctionState = SuctionState::Releasing;
    }
  } else {
    jsonError(400, "Invalid suction action.");
    return;
  }
  server.send(200, "application/json", "{\"ok\":true}");
}

bool integerArg(const char *name, int &value) {
  if (!server.hasArg(name)) {
    return false;
  }
  const String text = server.arg(name);
  if (text.isEmpty()) {
    return false;
  }
  char *end = nullptr;
  const long parsed = strtol(text.c_str(), &end, 10);
  if (*end != '\0' || parsed < -10000 || parsed > 10000) {
    return false;
  }
  value = static_cast<int>(parsed);
  return true;
}

bool floatArg(const char *name, float &value) {
  if (!server.hasArg(name)) return false;
  const String text = server.arg(name);
  if (text.isEmpty() || text.length() > 20) return false;
  char *end = nullptr;
  value = strtof(text.c_str(), &end);
  return end != text.c_str() && *end == '\0' && isfinite(value) &&
         value >= -400 && value <= 400;
}

bool samplePattern(int positions[3], uint8_t *failedId = nullptr) {
  for (int i = 0; i < 3; ++i) positions[i] = -1;
  for (uint8_t id = 1; id <= 3; ++id) {
    positions[id-1] = readPosition(id);
    if (!kinematics::feedbackWithinLimits(id, positions[id-1])) {
      if (failedId) *failedId = id;
      return false;
    }
  }
  float xyz[3];
  if (!kinematics::forward(positions, xyz)) {
    ++invalidSampleCount;
    return true;
  }
  for (int i = 0; i < 3; ++i) {
    if (sampleCount == 0) sampleMin[i] = sampleMax[i] = xyz[i];
    else {
      sampleMin[i] = min(sampleMin[i], xyz[i]);
      sampleMax[i] = max(sampleMax[i], xyz[i]);
    }
  }
  ++sampleCount;
  return true;
}

void updatePattern() {
  if (!patternRunning) return;
  if (millis() - patternRenewed >= kPatternLeaseMs) {
    recordPatternFailure("Pattern heartbeat timed out.", activeServo,
                         activeServo ? activeTarget : -1);
    stopMovement();
    lastError = "Pattern heartbeat timed out; movement stopped.";
    return;
  }
  if (patternSegmentActive && millis() - moveStarted < activeDuration + 50) return;
  int positions[3];
  bool feedbackValid = true;
  uint8_t failedId = 0;
  if (patternHome) {
    for (uint8_t id = 1; id <= 3; ++id) {
      positions[id-1] = readPosition(id);
      if (positions[id-1] < 0) {
        feedbackValid = false;
        if (!failedId) failedId = id;
      }
    }
  } else {
    feedbackValid = samplePattern(positions, &failedId);
  }
  if (!feedbackValid) {
    recordPatternFailure("Servo feedback unavailable or outside software limits.",
                         failedId, activeServo == failedId ? activeTarget : -1, positions);
    stopMovement();
    lastError = "Pattern servo feedback invalid; movement stopped.";
    return;
  }
  if (millis() - patternRenewed >= kPatternLeaseMs) {
    recordPatternFailure("Pattern heartbeat timed out.", activeServo,
                         activeServo ? activeTarget : -1, positions);
    stopMovement();
    lastError = "Pattern heartbeat timed out; movement stopped.";
    return;
  }
  if (patternSegmentActive) {
    if (abs(positions[activeServo-1] - activeTarget) > kinematics::kFeedbackTolerance) {
      if (millis() - moveStarted < activeDuration + kPatternSettleMs) return;
      recordPatternFailure("Segment target not confirmed.", activeServo,
                           activeTarget, positions);
      stopMovement();
      lastError = "Pattern target not confirmed; movement stopped.";
      return;
    }
    ++patternSegmentsCompleted;
    if (patternFinalSegment) {
      if (patternHome) patternLeg += 3;
      else if (patternExtreme) ++patternAxis;
      else patternLeg = (patternLeg + 1) % 9;
    }
    patternSegmentActive = false;
    activeServo = 0;
  }
  if (patternHome) {
    uint8_t id = patternLeg / 3 + 1;
    while (id <= 3) {
      const int target = (kinematics::lowerLimit(id) + kinematics::upperLimit(id)) / 2;
      if (positions[id-1] != target) break;
      ++id;
    }
    if (id > 3) {
      patternRunning = false;
      return;
    }
    const int target = (kinematics::lowerLimit(id) + kinematics::upperLimit(id)) / 2;
    const int step = constrain(target - positions[id-1], -40, 40);
    patternLeg = (id - 1) * 3;
    activeServo = id;
    activeTarget = positions[id-1] + step;
    activeDuration = max(100, abs(activeTarget - positions[id-1]) * kPatternMsPerUnit);
    patternFinalSegment = activeTarget == target;
    patternSegmentActive = true;
    moveTo(id, activeTarget, static_cast<uint16_t>(activeDuration));
    moveStarted = millis();
    return;
  }
  if (patternExtreme) {
    int targets[3];
    kinematics::extremePoint(patternPoint, targets);
    if (!gridPointAnnounced) {
      // Decrease S3 before lowering S2 so parallel-linkage transitions stay above z=10 mm.
      patternAxisOrder[0] = 0;
      if (targets[2] < positions[2]) {
        patternAxisOrder[1] = 2;
        patternAxisOrder[2] = 1;
      } else {
        patternAxisOrder[1] = 1;
        patternAxisOrder[2] = 2;
      }
      ++gridReports[patternPoint].attempts;
      reportGridPoint("Moving", positions);
      gridPointAnnounced = true;
    }
    while (patternAxis < 3 &&
           abs(positions[patternAxisOrder[patternAxis]] -
               targets[patternAxisOrder[patternAxis]]) <= kinematics::kFeedbackTolerance) {
      ++patternAxis;
    }
    if (patternAxis == 3) {
      for (int i = 0; i < 3; ++i) {
        if (abs(positions[i] - targets[i]) > kinematics::kFeedbackTolerance) {
          recordPatternFailure("Grid point not confirmed.", i + 1, targets[i], positions);
          stopMovement();
          lastError = "Pattern point not confirmed; movement stopped.";
          return;
        }
      }
      ++patternPointsCompleted;
      ++gridReports[patternPoint].reached;
      reportGridPoint("Reached", positions);
      if (patternPoint == kinematics::kExtremePointCount - 1) patternPointDirection = -1;
      else if (patternPoint == 0) patternPointDirection = 1;
      patternPoint += patternPointDirection;
      patternAxis = 0;
      gridPointAnnounced = false;
      return;
    }
    const uint8_t axis = patternAxisOrder[patternAxis];
    const uint8_t id = axis + 1;
    const int step = constrain(targets[axis] - positions[axis], -40, 40);
    activeServo = id;
    activeTarget = kinematics::clampPosition(id, positions[axis] + step);
    activeDuration = max(100, abs(activeTarget - positions[axis]) * kPatternMsPerUnit);
    patternFinalSegment = activeTarget == targets[axis];
    patternSegmentActive = true;
    moveTo(id, activeTarget, static_cast<uint16_t>(activeDuration));
    moveStarted = millis();
    return;
  }
  // Each joint goes low, high, then back to the position at pattern start.
  const uint8_t id = patternLeg / 3 + 1;
  const int low = kinematics::lowerLimit(id);
  const int high = kinematics::upperLimit(id);
  const int original = patternStart[id-1];
  const int target = patternLeg % 3 == 2 ? original :
      patternLeg % 3 == 0 ? max(low, original - 20) :
                            min(high, original + 20);
  const int delta = target - positions[id-1];
  if (delta == 0) {
    patternLeg = (patternLeg + 1) % 9;
    return;
  }
  const int step = constrain(delta, -40, 40);
  activeServo = id;
  activeTarget = kinematics::clampPosition(id, positions[id-1] + step);
  activeDuration = max(100, abs(activeTarget - positions[id-1]) * kPatternMsPerUnit);
  patternFinalSegment = activeTarget == target;
  patternSegmentActive = true;
  moveTo(id, activeTarget, static_cast<uint16_t>(activeDuration));
  moveStarted = millis();
}

void pattern() {
  if (!validateRequest(true)) return;
  const String token = server.arg("token");
  const String action = server.arg("action");
  if (token.length() < 8 || token.length() > 40) {
    jsonError(400, "Invalid pattern token.");
    return;
  }
  if (action == "stop") {
    if (patternRunning && patternToken == token) stopMovement();
    server.send(200, "application/json", "{\"ok\":true}");
    return;
  }
  if (action == "renew") {
    if (patternRunning && millis() - patternRenewed >= kPatternLeaseMs) {
      recordPatternFailure("Pattern heartbeat timed out.", activeServo,
                           activeServo ? activeTarget : -1);
      stopMovement();
      lastError = "Pattern heartbeat timed out; movement stopped.";
    }
    if (!patternRunning && patternHome && patternToken == token) {
      server.send(200, "application/json", "{\"running\":false}");
      return;
    }
    if (!patternRunning || patternToken != token) {
      jsonError(409, "Pattern stopped; start again to continue.");
      return;
    }
    patternRenewed = millis();
    server.send(200, "application/json", "{\"running\":true}");
    return;
  }
  const String kind = server.arg("kind");
  if (action != "start" || (kind != "small" && kind != "extremes" && kind != "home")) {
    jsonError(400, "Select a valid pattern.");
    return;
  }
  if (busy()) {
    jsonError(409, "A movement is already in progress.");
    return;
  }
  sampleCount = 0;
  invalidSampleCount = 0;
  if (kind == "home") {
    for (uint8_t id = 1; id <= 3; ++id) {
      if (readPosition(id) < 0) {
        jsonError(503, "Cannot read all servo positions; no movement.");
        return;
      }
    }
  } else {
    if (!samplePattern(patternStart)) {
      jsonError(503, "Cannot read all servo positions within limits.");
      return;
    }
    for (uint8_t id = 1; id <= 3; ++id) {
      patternStart[id-1] = kinematics::clampPosition(id, patternStart[id-1]);
    }
  }
  patternHome = kind == "home";
  patternExtreme = kind == "extremes";
  if (patternExtreme) {
    for (auto &report : gridReports) report = GridReport{};
    gridPointAnnounced = false;
  }
  patternLeg = 0;
  patternPoint = 0;
  patternPointDirection = 1;
  patternAxis = 0;
  patternPointsCompleted = 0;
  patternSegmentsCompleted = 0;
  patternSegmentActive = false;
  patternToken = token;
  patternRenewed = millis();
  patternRunning = true;
  lastError = "";
  server.send(200, "application/json", "{\"ok\":true}");
}

void jog() {
  if (!validateRequest(true)) return;
  const String token = server.arg("token");
  const String action = server.arg("action");
  if (token.length() < 8 || token.length() > 40) {
    jsonError(400, "Invalid hold token.");
    return;
  }
  if (action == "stop") {
    if (jogging && jogToken == token) stopMovement();
    server.send(200, "application/json", "{\"ok\":true}");
    return;
  }
  if (action == "renew") {
    if (!jogging || jogToken != token) {
      jsonError(409, "Hold ended; release and press again.");
      return;
    }
    jogRenewed = millis();
    server.send(200, "application/json", "{\"ok\":true}");
    return;
  }
  int id, direction;
  if (action != "start" || !integerArg("id", id) ||
      !integerArg("direction", direction) || id < 1 || id > 4 ||
      (direction != -1 && direction != 1)) {
    jsonError(400, "Invalid jog request.");
    return;
  }
  if (busy() || (id == 4 && !pwmEnabled)) {
    jsonError(409, "Movement in progress or PWM not enabled.");
    return;
  }
  int position = id == 4 ? pwmPulse : readPosition(id);
  if (position < 0 || (id <= 3 && !kinematics::withinLimits(id, position))) {
    jsonError(503, "Servo position unavailable or outside limits.");
    return;
  }
  const int low = id == 4 ? 500 : kinematics::lowerLimit(id);
  const int high = id == 4 ? 2500 : kinematics::upperLimit(id);
  if ((direction < 0 && position <= low) || (direction > 0 && position >= high)) {
    jsonError(400, "Servo already at its limit.");
    return;
  }
  lastError = "";
  activeServo = id;
  jogging = true;
  jogDirection = direction;
  jogToken = token;
  jogRenewed = millis();
  if (id == 4) {
    pwmJogUpdated = millis();
  } else {
    activeTarget = constrain(position + direction * 40, low, high);
    activeDuration = max(100, abs(activeTarget - position) * 5);
    moveTo(id, activeTarget, static_cast<uint16_t>(activeDuration));
    moveStarted = millis();
  }
  server.send(200, "application/json", "{\"ok\":true}");
}

bool xyzTarget(int targets[3]) {
  float x, y, z;
  return floatArg("x", x) && floatArg("y", y) && floatArg("z", z) &&
         kinematics::inverse(x, y, z, targets);
}

void previewXyz() {
  if (!validateRequest(true)) return;
  int targets[3];
  if (!xyzTarget(targets)) {
    jsonError(400, "Invalid, unreachable, or out-of-limit XYZ target.");
    return;
  }
  float estimate[3];
  if (!kinematics::forward(targets, estimate)) {
    jsonError(400, "Target is outside the supported kinematics model.");
    return;
  }
  String json = "{\"targets\":[" + String(targets[0]) + "," +
                String(targets[1]) + "," + String(targets[2]) +
                "],\"estimate\":[" + String(estimate[0], 1) + "," +
                String(estimate[1], 1) + "," + String(estimate[2], 1) + "]}";
  server.send(200, "application/json", json);
}

void moveXyz() {
  if (!validateRequest(true)) return;
  int targets[3];
  if (!xyzTarget(targets)) {
    jsonError(400, "Invalid, unreachable, or out-of-limit XYZ target.");
    return;
  }
  if (busy()) {
    jsonError(409, "A movement is already in progress.");
    return;
  }
  int largestDelta = 0;
  for (uint8_t id = 1; id <= 3; ++id) {
    const int current = readPosition(id);
    if (current < 0 || !kinematics::withinLimits(id, current)) {
      jsonError(503, "Cannot read all servo positions within limits.");
      return;
    }
    largestDelta = max(largestDelta, abs(targets[id-1] - current));
  }
  activeDuration = max(1000, largestDelta * 5);
  for (uint8_t id = 1; id <= 3; ++id) xyzTargets[id-1] = targets[id-1];
  lastError = "";
  xyzMoving = true;
  for (uint8_t id = 1; id <= 3; ++id) {
    moveTo(id, targets[id-1], static_cast<uint16_t>(activeDuration));
    delay(2);
  }
  moveStarted = millis();
  server.send(200, "application/json", "{\"ok\":true}");
}

void status() {
  if (!validateRequest()) {
    return;
  }
  String json = "{\"positions\":[";
  for (uint8_t id = 1; id <= 3; ++id) {
    if (id > 1) {
      json += ',';
    }
    const int position = readPosition(id);
    json += position < 0 ? String("null") : String(position);
  }
  json += "],\"busy\":";
  json += busy() ? "true" : "false";
  json += ",\"pwmEnabled\":";
  json += pwmEnabled ? "true" : "false";
  json += ",\"pwm\":" + String(pwmPulse);
  json += ",\"patternRunning\":";
  json += patternRunning ? "true" : "false";
  json += ",\"patternHome\":";
  json += patternHome ? "true" : "false";
  json += ",\"patternExtreme\":";
  json += patternExtreme ? "true" : "false";
  json += ",\"patternLeg\":" + String(patternLeg);
  json += ",\"patternPoint\":" + String(patternPoint + 1);
  json += ",\"patternPointsCompleted\":" + String(patternPointsCompleted);
  json += ",\"patternSegmentsCompleted\":" + String(patternSegmentsCompleted);
  json += ",\"patternSpeed\":" + String(1000 / kPatternMsPerUnit);
  json += ",\"patternSegmentDurationMs\":";
  json += patternRunning && patternSegmentActive ? String(activeDuration) : String("null");
  json += ",\"patternServo\":" + String(activeServo);
  json += ",\"patternSegmentTarget\":";
  json += patternRunning && activeServo >= 1 && activeServo <= 3 ?
          String(activeTarget) : String("null");
  json += ",\"patternFailure\":";
  if (!patternFailure.recorded) {
    json += "null";
  } else {
    json += "{\"reason\":\"" + String(patternFailure.reason) +
            "\",\"point\":" + String(patternFailure.point) +
            ",\"servo\":" + String(patternFailure.servo) +
            ",\"pointsCompleted\":" + String(patternFailure.pointsCompleted) +
            ",\"segmentsCompleted\":" + String(patternFailure.segmentsCompleted) +
            ",\"target\":";
    json += patternFailure.target < 0 ? String("null") : String(patternFailure.target);
    json += ",\"positions\":[";
    for (int i = 0; i < 3; ++i) {
      if (i) json += ',';
      json += patternFailure.positions[i] < 0 ? String("null") :
              String(patternFailure.positions[i]);
    }
    json += "]}";
  }
  if (patternExtreme) {
    int target[3];
    kinematics::extremePoint(patternPoint, target);
    json += ",\"patternTarget\":[" + String(target[0]) + "," +
            String(target[1]) + "," + String(target[2]) + "]";
  }
  json += ",\"gridReports\":[";
  for (int point = 0; point < kinematics::kExtremePointCount; ++point) {
    if (point) json += ',';
    const GridReport &report = gridReports[point];
    int targets[3];
    kinematics::extremePoint(point, targets);
    json += "{\"point\":" + String(point + 1) + ",\"state\":\"" +
            String(report.state) + "\",\"attempts\":" + String(report.attempts) +
            ",\"reached\":" + String(report.reached) + ",\"target\":[" +
            String(targets[0]) + "," + String(targets[1]) + "," +
            String(targets[2]) + "],\"positions\":[";
    for (int i = 0; i < 3; ++i) {
      if (i) json += ',';
      json += report.positions[i] < 0 ? String("null") : String(report.positions[i]);
    }
    json += "]}";
  }
  json += "]";
  json += ",\"samples\":" + String(sampleCount);
  json += ",\"invalidSamples\":" + String(invalidSampleCount);
  json += ",\"bounds\":";
  if (sampleCount == 0) {
    json += "null";
  } else {
    json += "[";
    for (int i = 0; i < 3; ++i) {
      if (i) json += ',';
      json += "[" + String(sampleMin[i], 1) + "," + String(sampleMax[i], 1) + "]";
    }
    json += "]";
  }
  json += ",\"suction\":\"";
  json += suctionState == SuctionState::Holding ? "holding" :
          suctionState == SuctionState::Releasing ? "releasing" : "off";
  json += "\"";
  json += ",\"error\":\"" + lastError + "\"}";
  server.send(200, "application/json", json);
}

void moveServo() {
  if (!validateRequest(true)) {
    return;
  }
  int id, step;
  if (!integerArg("id", id) || !integerArg("step", step) ||
      id < 1 || id > 3 || (step != -20 && step != 20)) {
    jsonError(400, "Invalid servo or step.");
    return;
  }
  if (busy()) {
    jsonError(409, "A movement is already in progress.");
    return;
  }
  const int position = readPosition(static_cast<uint8_t>(id));
  if (position < 0) {
    jsonError(503, "Servo did not respond; no movement.");
    return;
  }
  const int target = position + step;
  if (!kinematics::withinLimits(id, position) ||
      !kinematics::withinLimits(id, target)) {
    jsonError(400, "Target exceeds the servo limit; no movement.");
    return;
  }
  lastError = "";
  activeServo = static_cast<uint8_t>(id);
  activeTarget = target;
  moveTo(activeServo, target);
  activeDuration = kMoveTimeMs;
  moveStarted = millis();
  server.send(200, "application/json", "{\"ok\":true}");
}

void extremePoints() {
  if (!validateRequest()) return;
  String json = "{\"points\":[";
  for (int point = 0; point < kinematics::kExtremePointCount; ++point) {
    int target[3];
    kinematics::extremePoint(point, target);
    if (point) json += ',';
    json += "[" + String(target[0]) + "," + String(target[1]) + "," +
            String(target[2]) + "]";
  }
  json += "]}";
  server.send(200, "application/json", json);
}

void angleLimits() {
  if (!validateRequest()) return;
  if (busy()) {
    jsonError(409, "Wait for movement to stop before reading limits.");
    return;
  }
  String json = "{\"limits\":[";
  for (uint8_t id = 1; id <= 3; ++id) {
    if (id > 1) json += ',';
    int low, high;
    if (readAngleLimits(id, low, high)) {
      json += "[" + String(low) + "," + String(high) + "]";
    } else {
      json += "null";
    }
  }
  json += "]}";
  server.send(200, "application/json", json);
}

void enablePwm() {
  if (!validateRequest(true)) {
    return;
  }
  int pulse;
  if (!integerArg("pulse", pulse) || pulse < 500 || pulse > 2500) {
    jsonError(400, "Enter a 500-2500 pulse.");
    return;
  }
  if (busy() || pwmEnabled) {
    jsonError(409, "PWM is enabled or a movement is in progress.");
    return;
  }
  if (ledcSetup(kPwmChannel, 50, 16) == 0) {
    jsonError(500, "PWM setup failed.");
    return;
  }
  pwmPulse = pulse;
  writePwm(pwmPulse);
  ledcAttachPin(kPwmPin, kPwmChannel);
  pwmEnabled = true;
  lastError = "";
  server.send(200, "application/json", "{\"ok\":true}");
}

void stepPwm() {
  if (!validateRequest(true)) {
    return;
  }
  int step;
  if (!integerArg("step", step) || (step != -50 && step != 50)) {
    jsonError(400, "Invalid PWM step.");
    return;
  }
  if (busy() || !pwmEnabled) {
    jsonError(409, "PWM is not enabled or a movement is in progress.");
    return;
  }
  const int target = pwmPulse + step;
  if (target < 500 || target > 2500) {
    jsonError(400, "Target exceeds PWM limits; no movement.");
    return;
  }
  lastError = "";
  pwmStart = pwmPulse;
  pwmTarget = target;
  pwmMoving = true;
  moveStarted = millis();
  server.send(200, "application/json", "{\"ok\":true}");
}
}  // namespace

void setup() {
  Serial.begin(115200);
  digitalWrite(kPumpPin1, LOW);
  digitalWrite(kPumpPin2, LOW);
  digitalWrite(kValvePin1, LOW);
  digitalWrite(kValvePin2, LOW);
  pinMode(kPumpPin1, OUTPUT);
  pinMode(kPumpPin2, OUTPUT);
  pinMode(kValvePin1, OUTPUT);
  pinMode(kValvePin2, OUTPUT);
  pinMode(kReceiveEnable, OUTPUT);
  pinMode(kTransmitEnable, OUTPUT);
  digitalWrite(kTransmitEnable, LOW);
  digitalWrite(kReceiveEnable, HIGH);
  servoBus.begin(115200, SERIAL_8N1, kServoRx, kServoTx);

  const char *headers[] = {"Host", "X-MaxArm-Request"};
  server.collectHeaders(headers, 2);
  server.on("/", HTTP_GET, []() {
    if (validateRequest()) {
      server.send_P(200, "text/html", CONTROL_PAGE);
    }
  });
  server.on("/api/status", HTTP_GET, status);
  server.on("/api/extreme-points", HTTP_GET, extremePoints);
  server.on("/api/limits", HTTP_GET, angleLimits);
  server.on("/api/move", HTTP_POST, moveServo);
  server.on("/api/jog", HTTP_POST, jog);
  server.on("/api/pattern", HTTP_POST, pattern);
  server.on("/api/xyz-preview", HTTP_POST, previewXyz);
  server.on("/api/xyz", HTTP_POST, moveXyz);
  server.on("/api/pwm-enable", HTTP_POST, enablePwm);
  server.on("/api/pwm-step", HTTP_POST, stepPwm);
  server.on("/api/suction", HTTP_POST, setSuction);
  server.on("/api/stop", HTTP_POST, []() {
    if (validateRequest(true)) {
      stopMovement();
      lastError = "";
      server.send(200, "application/json", "{\"ok\":true}");
    }
  });
  server.onNotFound([]() { server.send(404, "text/plain", "Not found"); });

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(wifi_secrets::ssid, wifi_secrets::password);
  Serial.println("Connecting to Wi-Fi...");
}

void loop() {
  const bool connected = WiFi.status() == WL_CONNECTED;
  if (connected != wifiConnected) {
    wifiConnected = connected;
    if (connected) {
      server.begin();
      Serial.print("Open http://");
      Serial.println(WiFi.localIP());
      lastAddressPrint = millis();
    } else {
      if (patternRunning) {
        recordPatternFailure("Wi-Fi disconnected.", activeServo,
                             activeServo ? activeTarget : -1);
      }
      stopMovement();
      server.stop();
      Serial.println("Wi-Fi disconnected; movement stopped.");
    }
  }
  if (wifiConnected) {
    server.handleClient();
    if (millis() - lastAddressPrint >= 15000) {
      Serial.print("Open http://");
      Serial.println(WiFi.localIP());
      lastAddressPrint = millis();
    }
  } else if (millis() - lastAddressPrint >= 15000) {
    Serial.printf("Wi-Fi not connected (status %d).\n", WiFi.status());
    lastAddressPrint = millis();
  }
  updateMovement();
  updatePattern();
  updateSuction();
}
