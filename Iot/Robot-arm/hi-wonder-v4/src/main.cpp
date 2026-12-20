#include <Arduino.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <string.h>

#include "arm_sequence.h"
#include "calibration_page.h"
#include "connect4_page.h"
#include "connect4_players.h"
#include "control_page.h"
#include "display_page.h"
#include "gemini_config.h"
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
constexpr unsigned long kPumpMaxHoldMs = 60000;
constexpr unsigned long kMoveTimeMs = 2000;
constexpr unsigned long kJogLeaseMs = 700;
constexpr unsigned long kPatternLeaseMs = 3000;
constexpr unsigned long kPatternSettleMs = 800;
constexpr int kPatternMsPerUnit = 20;

enum class SuctionState { Off, Holding, Releasing };
HardwareSerial servoBus(2);
WebServer server(80);
SuctionState suctionState = SuctionState::Off;
unsigned long holdStarted = 0;
unsigned long releaseStarted = 0;
bool wifiConnected = false;
unsigned long lastAddressPrint = 0;
uint8_t activeServo = 0;
int activeTarget = 0;
bool xyzMoving = false;
int xyzTargets[3];
constexpr int kBoardTestMaxPoints = 69;
int boardTestPointCount = 0;
bool boardTestRunning = false;
String boardTestToken;
unsigned long boardTestRenewed = 0;
int boardTestTargets[kBoardTestMaxPoints][3];
float boardTestXyz[kBoardTestMaxPoints][3];
int boardTestPoint = 0;
bool boardTestFinalSegment = false;
struct BoardTestDebug {
  const char *state = "Not started";
  String reason;
  unsigned long run = 0;
  unsigned long segments = 0;
  bool segmentIssued = false;
  int feedback[3] = {-1, -1, -1};
  unsigned long feedbackAt = 0;
  bool sampled = false;
  unsigned long elapsedMs = 0;
  unsigned long durationMs = 0;
  unsigned long heartbeatAgeMs = 0;
  int segment[3] = {-1, -1, -1};
};
BoardTestDebug boardDebug;
String gameStateJson;
unsigned long gameStateUpdatedAt = 0;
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
  while (millis() - start < 40) {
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
  for (int attempt = 0; attempt < 3; ++attempt) {
    uint8_t response[8] = {};
    if (readServoResponse(servoId, 28, response, sizeof(response))) {
      const int position = response[5] | (response[6] << 8);
      return position <= 1000 ? position : -1;
    }
    if (attempt < 2) delay(3);
  }
  return -1;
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

void stopMovement(const char *reason = "Stop requested") {
  if (boardTestRunning) {
    boardDebug.state = "Stopped";
    boardDebug.reason = reason;
    boardDebug.elapsedMs = boardDebug.segmentIssued ? millis() - moveStarted : 0;
    boardDebug.heartbeatAgeMs = millis() - boardTestRenewed;
    Serial.printf("Board test stopped: point %d/%d, segment %lu; %s; feedback %d,%d,%d\n",
                  boardTestPoint + 1, boardTestPointCount, boardDebug.segments + 1, reason,
                  boardDebug.feedback[0], boardDebug.feedback[1], boardDebug.feedback[2]);
  }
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
  boardTestRunning = false;
  jogging = false;
  jogToken = "";
  patternRunning = false;
  patternSegmentActive = false;
  patternToken = "";
  pwmMoving = false;
}

bool busy() {
  return activeServo != 0 || xyzMoving || pwmMoving || jogging || patternRunning ||
         boardTestRunning;
}

void writePwm(int pulse) {
  ledcWrite(kPwmChannel, static_cast<uint32_t>(pulse) * 65536UL / 20000UL);
}

void updateSuction() {
  if (suctionState == SuctionState::Holding &&
      millis() - holdStarted >= kPumpMaxHoldMs) {
    digitalWrite(kPumpPin2, LOW);
    digitalWrite(kValvePin2, HIGH);
    releaseStarted = millis();
    suctionState = SuctionState::Releasing;
    Serial.println("Suction auto-released after 60s safety timeout.");
  }
  if (suctionState == SuctionState::Releasing &&
      millis() - releaseStarted >= kReleaseTimeMs) {
    digitalWrite(kValvePin2, LOW);
    suctionState = SuctionState::Off;
  }
}

void updateMovement() {
  if (boardTestRunning && millis() - boardTestRenewed >= kPatternLeaseMs) {
    lastError = "Board test heartbeat timed out; movement stopped.";
    stopMovement(lastError.c_str());
    return;
  }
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
  if (xyzMoving && millis() - moveStarted >=
      activeDuration + (boardTestRunning ? 0 : 300)) {
    int positions[3];
    for (uint8_t id = 1; id <= 3; ++id) positions[id-1] = readPosition(id);
    if (boardTestRunning) {
      for (int i = 0; i < 3; ++i) boardDebug.feedback[i] = positions[i];
      boardDebug.feedbackAt = millis();
      boardDebug.sampled = true;
    }
    for (uint8_t id = 1; id <= 3; ++id) {
      const int reached = positions[id-1];
      const bool valid = kinematics::feedbackWithinLimits(id, reached);
      if (!valid || abs(reached - xyzTargets[id-1]) > kinematics::kFeedbackTolerance) {
        if (valid && millis() - moveStarted < activeDuration + kPatternSettleMs) return;
        lastError = "XYZ servo " + String(id) + " target " + String(xyzTargets[id-1]) +
            ", feedback " + String(reached) + "; position not confirmed. Movement stopped.";
        Serial.println(lastError);
        stopMovement(lastError.c_str());
        return;
      }
    }
    xyzMoving = false;
    if (boardTestRunning) {
      ++boardDebug.segments;
      boardDebug.elapsedMs = millis() - moveStarted;
      boardDebug.state = "Between segments";
      Serial.printf("Board test point %d/%d segment %lu confirmed; feedback %d,%d,%d\n",
                    boardTestPoint+1, boardTestPointCount, boardDebug.segments,
                    positions[0], positions[1], positions[2]);
    }
    if (boardTestRunning && boardTestFinalSegment) {
      ++boardTestPoint;
      if (boardTestPoint == boardTestPointCount) {
        boardDebug.state = "Completed";
        boardDebug.heartbeatAgeMs = millis() - boardTestRenewed;
        boardTestRunning = false;
      }
    }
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
    holdStarted = millis();
    suctionState = SuctionState::Holding;
  } else if (action == "release") {
    digitalWrite(kPumpPin2, LOW);
    digitalWrite(kValvePin2, HIGH);
    releaseStarted = millis();
    suctionState = SuctionState::Releasing;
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

void currentXyz() {
  if (!validateRequest()) return;
  if (busy()) {
    jsonError(409, "Wait for movement to stop before recording a corner.");
    return;
  }
  int positions[3];
  for (uint8_t id = 1; id <= 3; ++id) {
    positions[id-1] = readPosition(id);
    if (!kinematics::feedbackWithinLimits(id, positions[id-1])) {
      jsonError(503, "Servo feedback unavailable or outside the 12-unit limit tolerance.");
      return;
    }
    positions[id-1] = kinematics::clampPosition(id, positions[id-1]);
  }
  float xyz[3];
  if (!kinematics::forward(positions, xyz)) {
    jsonError(400, "Current position is outside the supported kinematics model.");
    return;
  }
  String json = "{\"estimate\":[" + String(xyz[0], 2) + "," +
                String(xyz[1], 2) + "," + String(xyz[2], 2) + "]}";
  server.send(200, "application/json", json);
}

bool startXyzMotion(const int targets[3], int msPerUnit, int minimumDuration,
                    const int *knownPositions = nullptr) {
  int largestDelta = 0;
  for (uint8_t id = 1; id <= 3; ++id) {
    const int current = knownPositions ? knownPositions[id-1] : readPosition(id);
    if (!kinematics::feedbackWithinLimits(id, current)) {
      lastError = "Servo " + String(id) + " feedback " + String(current) +
          " unavailable or outside the 12-unit limit tolerance; no movement.";
      Serial.println(lastError);
      return false;
    }
    largestDelta = max(largestDelta, abs(targets[id-1] - current));
  }
  if (boardTestRunning && millis() - boardTestRenewed >= kPatternLeaseMs) {
    lastError = "Board test heartbeat timed out; no movement.";
    return false;
  }
  activeDuration = max(minimumDuration, largestDelta * msPerUnit);
  for (uint8_t id = 1; id <= 3; ++id) xyzTargets[id-1] = targets[id-1];
  lastError = "";
  xyzMoving = true;
  for (uint8_t id = 1; id <= 3; ++id) {
    moveTo(id, targets[id-1], static_cast<uint16_t>(activeDuration));
    delay(2);
  }
  moveStarted = millis();
  if (boardTestRunning) {
    boardDebug.state = "Moving";
    boardDebug.segmentIssued = true;
    boardDebug.durationMs = activeDuration;
    for (int i = 0; i < 3; ++i) boardDebug.segment[i] = targets[i];
    Serial.printf("Board test point %d/%d XYZ %.2f,%.2f,%.2f; segment %lu target %d,%d,%d; duration %lu ms\n",
                  boardTestPoint+1, boardTestPointCount,
                  boardTestXyz[boardTestPoint][0], boardTestXyz[boardTestPoint][1],
                  boardTestXyz[boardTestPoint][2], boardDebug.segments+1,
                  targets[0], targets[1], targets[2], activeDuration);
  }
  return true;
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
  if (!startXyzMotion(targets, 5, 1000)) {
    jsonError(503, lastError.c_str());
    return;
  }
  server.send(200, "application/json", "{\"ok\":true}");
}

void updateBoardTest() {
  if (!boardTestRunning || xyzMoving) return;
  int segment[3];
  int positions[3];
  for (uint8_t id = 1; id <= 3; ++id) positions[id-1] = readPosition(id);
  for (int i = 0; i < 3; ++i) boardDebug.feedback[i] = positions[i];
  boardDebug.feedbackAt = millis();
  boardDebug.sampled = true;
  int largestDelta = 0;
  for (uint8_t id = 1; id <= 3; ++id) {
    const int current = positions[id-1];
    if (!kinematics::feedbackWithinLimits(id, current)) {
      lastError = "Board test servo " + String(id) + " feedback " + String(current) +
          " unavailable or outside tolerance; movement stopped.";
      stopMovement(lastError.c_str());
      return;
    }
    largestDelta = max(largestDelta, abs(boardTestTargets[boardTestPoint][id-1] - current));
  }
  boardTestFinalSegment = true;
  for (uint8_t id = 1; id <= 3; ++id) {
    const int current = positions[id-1];
    const int target = boardTestTargets[boardTestPoint][id-1];
    segment[id-1] = kinematics::clampPosition(
        id, current + kinematics::boardSegmentStep(target-current, largestDelta));
    if (segment[id-1] != target) boardTestFinalSegment = false;
  }
  if (!startXyzMotion(segment, kPatternMsPerUnit, 100, positions)) stopMovement(lastError.c_str());
}

String boardTestDebugJson() {
  const bool active = boardTestRunning && xyzMoving;
  const unsigned long elapsed = active ? millis() - moveStarted : boardDebug.elapsedMs;
  const char *state = active && elapsed >= activeDuration + 300 ? "Settling" : boardDebug.state;
  String json = "{\"run\":" + String(boardDebug.run) +
      ",\"state\":\"" + state + "\",\"reason\":\"" + boardDebug.reason +
      "\",\"total\":" + String(boardTestPointCount) +
      ",\"point\":" + String(boardTestPointCount ? min(boardTestPoint+1, boardTestPointCount) : 0) +
      ",\"completed\":" + String(boardTestPoint) +
      ",\"segments\":" + String(boardDebug.segments) +
      ",\"elapsedMs\":" + String(elapsed) +
      ",\"durationMs\":" + String(boardDebug.durationMs) +
      ",\"settleMs\":" + String(kPatternSettleMs) +
      ",\"heartbeatAgeMs\":" + String(boardTestRunning ? millis()-boardTestRenewed : boardDebug.heartbeatAgeMs) +
      ",\"feedbackAgeMs\":" + (boardDebug.sampled ? String(millis()-boardDebug.feedbackAt) : String("null"));
  const int point = min(boardTestPoint, boardTestPointCount-1);
  json += ",\"xyz\":[";
  for (int i = 0; i < 3; ++i) {
    if (i) json += ',';
    json += point >= 0 ? String(boardTestXyz[point][i], 2) : String("null");
  }
  json += "],\"target\":[";
  for (int i = 0; i < 3; ++i) {
    if (i) json += ',';
    json += point >= 0 ? String(boardTestTargets[point][i]) : String("null");
  }
  json += "],\"segment\":[";
  for (int i = 0; i < 3; ++i) {
    if (i) json += ',';
    json += boardDebug.segmentIssued ? String(boardDebug.segment[i]) : String("null");
  }
  json += "],\"feedback\":[";
  for (int i = 0; i < 3; ++i) {
    if (i) json += ',';
    json += boardDebug.feedback[i] < 0 ? String("null") : String(boardDebug.feedback[i]);
  }
  return json + "]}";
}

void boardTest() {
  if (!validateRequest(true)) return;
  const String token = server.arg("token"), action = server.arg("action");
  if (token.length() < 8 || token.length() > 40) {
    jsonError(400, "Invalid board test token.");
    return;
  }
  if (action == "stop") {
    if (boardTestRunning && boardTestToken == token) stopMovement();
    server.send(200, "application/json", "{\"ok\":true}");
    return;
  }
  if (action == "renew") {
    if (boardTestToken != token) {
      jsonError(409, "Board test token does not match.");
      return;
    }
    if (boardTestRunning && millis() - boardTestRenewed >= kPatternLeaseMs) {
      lastError = "Board test heartbeat timed out; movement stopped.";
      stopMovement(lastError.c_str());
    }
    String json = "{\"running\":" + String(boardTestRunning ? "true" : "false") +
        ",\"completed\":" + String(boardTestPoint) +
        ",\"debug\":" + boardTestDebugJson() +
        ",\"error\":\"" + lastError + "\"}";
    boardTestRenewed = millis();
    server.send(200, "application/json", json);
    return;
  }
  if (action != "start") {
    jsonError(400, "Invalid board test action.");
    return;
  }
  if (busy()) {
    jsonError(409, "A movement is already in progress.");
    return;
  }
  int pointCount;
  if (!integerArg("count", pointCount) || pointCount < 1 ||
      pointCount > kBoardTestMaxPoints) {
    jsonError(400, "Board test requires 1 to 69 targets.");
    return;
  }
  int targets[kBoardTestMaxPoints][3];
  float xyzPoints[kBoardTestMaxPoints][3];
  for (int point = 0; point < pointCount; ++point) {
    float xyz[3];
    for (int axis = 0; axis < 3; ++axis) {
      const String name = String("xyz"[axis]) + String(point);
      if (!floatArg(name.c_str(), xyz[axis])) {
        jsonError(400, "Enter finite XYZ coordinates for every board test target.");
        return;
      }
      xyzPoints[point][axis] = xyz[axis];
    }
    float estimate[3];
    if (!kinematics::inverse(xyz[0], xyz[1], xyz[2], targets[point]) ||
        !kinematics::forward(targets[point], estimate)) {
      const String error = "Board test point " + String(point+1) + " is unreachable.";
      jsonError(400, error.c_str());
      return;
    }
  }
  memcpy(boardTestTargets, targets, pointCount * sizeof(targets[0]));
  memcpy(boardTestXyz, xyzPoints, pointCount * sizeof(xyzPoints[0]));
  const unsigned long run = boardDebug.run + 1;
  boardDebug = BoardTestDebug{};
  boardDebug.run = run;
  boardDebug.state = "Starting";
  boardTestPointCount = pointCount;
  boardTestPoint = 0;
  boardTestToken = token;
  boardTestRenewed = millis();
  boardTestRunning = true;
  lastError = "";
  server.send(200, "application/json", "{\"ok\":true,\"debug\":" + boardTestDebugJson() + "}");
}

void status() {
  if (!validateRequest()) {
    return;
  }
  String json = "{\"positions\":[";
  int positions[3];
  for (uint8_t id = 1; id <= 3; ++id) {
    if (id > 1) {
      json += ',';
    }
    const int position = readPosition(id);
    positions[id-1] = position;
    json += position < 0 ? String("null") : String(position);
  }
  if (boardTestRunning) {
    for (int i = 0; i < 3; ++i) boardDebug.feedback[i] = positions[i];
    boardDebug.feedbackAt = millis();
    boardDebug.sampled = true;
  }
  json += "],\"boardTestDebug\":" + boardTestDebugJson();
  json += ",\"busy\":";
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
      id < 1 || id > 3 || !kinematics::validManualStep(step)) {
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

String jsonEscape(const String &input) {
  String out;
  out.reserve(input.length() + 32);
  for (size_t i = 0; i < input.length(); ++i) {
    const char c = input[i];
    if (c == '\\') out += "\\\\";
    else if (c == '"') out += "\\\"";
    else if (c == '\n') out += "\\n";
    else if (c == '\r') out += "\\r";
    else if (c == '\t') out += "\\t";
    else if (static_cast<uint8_t>(c) >= 0x20) out += c;
  }
  return out;
}

void connect4Move() {
  if (!validateRequest(true)) return;
  if (busy()) {
    jsonError(409, "Wait for movement to stop before consulting Gemini.");
    return;
  }
  if (GEMINI_API_KEY == nullptr || GEMINI_API_KEY[0] == '\0' ||
      strcmp(GEMINI_API_KEY, "YOUR_GEMINI_API_KEY") == 0) {
    jsonError(500, "Set the Gemini API key in include/gemini_config.h.");
    return;
  }
  const String prompt = server.arg("prompt");
  if (prompt.length() == 0 || prompt.length() > 6000) {
    jsonError(400, "Invalid Connect Four prompt.");
    return;
  }
  String payload = "{\"contents\":[{\"parts\":[{\"text\":\"" + jsonEscape(prompt) +
      "\"}]}],\"generationConfig\":{\"maxOutputTokens\":1536,\"thinkingConfig\":{\"thinkingBudget\":256},\"responseMimeType\":\"application/json\"}}";

  const unsigned long startedAt = millis();
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.setTimeout(25000);
  if (!http.begin(client, GEMINI_URL)) {
    jsonError(502, "Could not start Gemini HTTPS connection.");
    return;
  }
  http.addHeader("Content-Type", "application/json");
  http.addHeader("x-goog-api-key", GEMINI_API_KEY);
  const int code = http.POST(payload);
  const String body = http.getString();
  http.end();
  Serial.printf("Gemini HTTP %d in %lu ms (%u bytes)\n", code, millis() - startedAt,
                static_cast<unsigned>(body.length()));

  if (code != 200) {
    const String msg = "Gemini request failed (HTTP " + String(code) + "). Check API key, model access, and internet connection.";
    jsonError(502, msg.c_str());
    return;
  }
  server.send(200, "application/json", body);
}

void postGameState() {
  if (!validateRequest(true)) return;
  const String state = server.arg("state");
  if (state.length() < 2 || state.length() > 4096 ||
      state[0] != '{' || state[state.length() - 1] != '}') {
    jsonError(400, "Invalid game state payload.");
    return;
  }
  gameStateJson = state;
  gameStateUpdatedAt = millis();
  server.send(200, "application/json", "{\"ok\":true}");
}

void getGameState() {
  if (!validateRequest()) return;
  const char *suction = suctionState == SuctionState::Holding ? "Holding" :
                        suctionState == SuctionState::Releasing ? "Releasing" : "Off";
  String json = "{\"game\":";
  json += gameStateJson.length() ? gameStateJson : String("null");
  json += ",\"gameAgeMs\":";
  json += gameStateJson.length() ? String(millis() - gameStateUpdatedAt) : String("-1");
  json += ",\"arm\":{\"moving\":";
  json += busy() ? "true" : "false";
  json += ",\"suction\":\"";
  json += suction;
  json += "\",\"boardTest\":";
  json += boardTestRunning ? "true" : "false";
  json += ",\"point\":";
  json += String(boardTestPointCount ? min(boardTestPoint + 1, boardTestPointCount) : 0);
  json += ",\"total\":";
  json += String(boardTestPointCount);
  json += ",\"state\":\"";
  json += boardDebug.state;
  json += "\",\"xyz\":";
  float est[3];
  int clamped[3];
  bool hasXyz = boardDebug.sampled;
  if (hasXyz) {
    for (int i = 0; i < 3; ++i) {
      if (!kinematics::feedbackWithinLimits(i + 1, boardDebug.feedback[i])) {
        hasXyz = false;
        break;
      }
      clamped[i] = kinematics::clampPosition(i + 1, boardDebug.feedback[i]);
    }
    if (hasXyz) hasXyz = kinematics::forward(clamped, est);
  }
  if (hasXyz) {
    json += "[" + String(est[0], 1) + "," + String(est[1], 1) + "," + String(est[2], 1) + "]";
  } else {
    json += "null";
  }
  json += ",\"error\":\"";
  json += jsonEscape(lastError);
  json += "\"}}";
  server.send(200, "application/json", json);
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
  server.on("/connect4", HTTP_GET, []() {
    if (validateRequest()) {
      server.send_P(200, "text/html", CONNECT4_PAGE);
    }
  });
  server.on("/calibrate", HTTP_GET, []() {
    if (validateRequest()) {
      server.send_P(200, "text/html", CALIBRATION_PAGE);
    }
  });
  server.on("/display", HTTP_GET, []() {
    if (validateRequest()) {
      server.send_P(200, "text/html", DISPLAY_PAGE);
    }
  });
  server.on("/arm-sequence.js", HTTP_GET, []() {
    if (validateRequest()) {
      server.send_P(200, "application/javascript", ARM_SEQUENCE_JS);
    }
  });
  server.on("/connect4-players.js", HTTP_GET, []() {
    if (validateRequest()) {
      server.send_P(200, "application/javascript", CONNECT4_PLAYERS_JS);
    }
  });
  server.on("/api/connect4-move", HTTP_POST, connect4Move);
  server.on("/api/game-state", HTTP_GET, getGameState);
  server.on("/api/game-state", HTTP_POST, postGameState);
  server.on("/api/status", HTTP_GET, status);
  server.on("/api/extreme-points", HTTP_GET, extremePoints);
  server.on("/api/limits", HTTP_GET, angleLimits);
  server.on("/api/move", HTTP_POST, moveServo);
  server.on("/api/jog", HTTP_POST, jog);
  server.on("/api/pattern", HTTP_POST, pattern);
  server.on("/api/xyz-current", HTTP_GET, currentXyz);
  server.on("/api/xyz-preview", HTTP_POST, previewXyz);
  server.on("/api/xyz", HTTP_POST, moveXyz);
  server.on("/api/board-test", HTTP_POST, boardTest);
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
      stopMovement("Wi-Fi disconnected");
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
  updateBoardTest();
  updatePattern();
  updateSuction();
}
