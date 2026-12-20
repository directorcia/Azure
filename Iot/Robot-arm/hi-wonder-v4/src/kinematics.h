#pragma once

#include <math.h>

namespace kinematics {
constexpr float kL0 = 84.4f, kL1 = 8.14f, kL2 = 128.4f;
constexpr float kL3 = 138.0f, kL4 = 16.8f;
constexpr float kPi = 3.14159265358979323846f;

constexpr int kServo1Min = 0;
constexpr int kServo1Max = 1000;
constexpr int kServo1Mid = (kServo1Min + kServo1Max) / 2;
constexpr int kServo2Min = 200;
constexpr int kServo2Max = 700;
constexpr int kServo2Mid = (kServo2Min + kServo2Max) / 2;
constexpr int kServo3Min = 490;
constexpr int kServo3Max = 1000;
constexpr int kServo3Mid = (kServo3Min + kServo3Max) / 2;

// Coupled S3 upper limits at S2 = 200, 450, 700 for the 27-point reachable grid.
constexpr int kServo3MaxAtS2Min = 730;
constexpr int kServo3MaxAtS2Mid = 820;
constexpr int kServo3MaxAtS2Max = 570;
constexpr int kInverseServo3Max = 940;
constexpr float kMinLinkageBetaRad = 25.0f * kPi / 180.0f;

// Estimated XYZ bounds (mm) from the verified 27-point grid run (not physical measurements).
constexpr float kSampledXMinMm = -284.5f;
constexpr float kSampledXMaxMm = 248.7f;
constexpr float kSampledYMinMm = -284.6f;
constexpr float kSampledYMaxMm = 139.2f;
constexpr float kSampledZMinMm = 9.8f;
constexpr float kSampledZMaxMm = 217.2f;

constexpr int lowerLimit(int id) {
  return id == 2 ? kServo2Min : id == 3 ? kServo3Min : kServo1Min;
}

constexpr int upperLimit(int id) {
  return id == 2 ? kServo2Max : id == 3 ? kServo3Max : kServo1Max;
}

constexpr bool withinLimits(int id, int position) {
  return id >= 1 && id <= 3 &&
         position >= lowerLimit(id) && position <= upperLimit(id);
}

constexpr bool validManualStep(int step) {
  return step >= -20 && step <= 20 && step != 0;
}

constexpr int kFeedbackTolerance = 12;

constexpr bool feedbackWithinLimits(int id, int position) {
  return id >= 1 && id <= 3 && position >= 0 && position <= 1000 &&
         position >= lowerLimit(id) - kFeedbackTolerance &&
         position <= upperLimit(id) + kFeedbackTolerance;
}

constexpr int clampPosition(int id, int position) {
  return position < lowerLimit(id) ? lowerLimit(id) :
         position > upperLimit(id) ? upperLimit(id) : position;
}

constexpr int kBoardSegmentMaxUnits = 40;
constexpr int boardSegmentStep(int delta, int largestDelta) {
  return largestDelta <= kBoardSegmentMaxUnits ? delta :
      (delta * kBoardSegmentMaxUnits +
       (delta < 0 ? -largestDelta / 2 : largestDelta / 2)) / largestDelta;
}

constexpr int kExtremePointCount = 27;

// Coupled S3 low/mid/high targets per S2 level (200, 450, 700) so every pose
// stays within the parallel-linkage kinematic model (beta >= 25 deg, z >= 10 mm).
constexpr int kExtremeS3[3][3] = {
    {kServo3Min, (kServo3Min + kServo3MaxAtS2Min) / 2, kServo3MaxAtS2Min},
    {kServo3Min, (kServo3Min + kServo3MaxAtS2Mid) / 2, kServo3MaxAtS2Mid},
    {kServo3Min, (kServo3Min + kServo3MaxAtS2Max) / 2, kServo3MaxAtS2Max},
};

inline void extremePoint(int point, int out[3]) {
  const int plane = point / 9;
  const int row = (point / 3) % 3;
  const int column = point % 3;
  const int s1Level = plane;
  const int s2Level = plane % 2 ? 2 - row : row;
  const int s3Level = (plane * 3 + row) % 2 ? 2 - column : column;
  const int s1Low = lowerLimit(1), s1High = upperLimit(1);
  const int s2Low = lowerLimit(2), s2High = upperLimit(2);
  out[0] = s1Level == 0 ? s1Low : s1Level == 1 ? (s1Low + s1High) / 2 : s1High;
  out[1] = s2Level == 0 ? s2Low : s2Level == 1 ? (s2Low + s2High) / 2 : s2High;
  out[2] = kExtremeS3[s2Level][s3Level];
}

inline bool forward(const int pulses[3], float out[3]) {
  for (int i = 0; i < 3; ++i) {
    if (!withinLimits(i + 1, pulses[i])) return false;
  }
  const float base = (pulses[0] * 240.0f / 1000.0f + 150.0f) * kPi / 180.0f;
  const float joint2 = (210.0f - pulses[1] * 240.0f / 1000.0f) * kPi / 180.0f;
  const float joint3 = (pulses[2] * 240.0f / 1000.0f - 120.0f) * kPi / 180.0f;
  const float beta = joint2 - joint3;
  if (beta < 0 || beta > kPi) return false;
  const float side = sqrtf(kL2*kL2 + kL3*kL3 - 2*kL2*kL3*cosf(beta));
  if (side <= 0) return false;
  const float gammaCos = (side*side + kL2*kL2 - kL3*kL3) / (2*side*kL2);
  if (gammaCos < -1.00001f || gammaCos > 1.00001f) return false;
  const float alpha = kPi - joint2 - acosf(fmaxf(-1, fminf(1, gammaCos)));
  if (cosf(alpha) < 0) return false;
  const float radius = side*cosf(alpha) + kL1 + kL4;
  out[0] = -radius*cosf(base);
  out[1] = radius*sinf(base);
  out[2] = kL0 + side*sinf(alpha);
  return isfinite(out[0]) && isfinite(out[1]) && isfinite(out[2]);
}

// Hiwonder MaxArm geometry and pulse conventions; reject unreachable targets.
inline bool inverse(float x, float y, float z, int out[3]) {
  if (!isfinite(x) || !isfinite(y) || !isfinite(z) || z > 255.0f) return false;
  const float radius = hypotf(x, y);
  if (radius < 50.0f) return false;
  const float r = radius - kL1 - kL4;
  const float dz = z - kL0;
  const float distance = hypotf(r, dz);
  if (r <= 0 || distance < fabsf(kL2 - kL3) || distance > kL2 + kL3) return false;
  const float betaCos = (kL2*kL2 + kL3*kL3 - distance*distance) / (2*kL2*kL3);
  const float gammaCos = (kL2*kL2 + distance*distance - kL3*kL3) / (2*kL2*distance);
  if (betaCos < -1.00001f || betaCos > 1.00001f ||
      gammaCos < -1.00001f || gammaCos > 1.00001f) return false;
  const float beta = acosf(fmaxf(-1, fminf(1, betaCos)));
  if (beta < kMinLinkageBetaRad) return false;
  const float gamma = acosf(fmaxf(-1, fminf(1, gammaCos)));
  const float alpha = atan2f(dz, r);
  float base = atan2f(y, -x) * 180.0f / kPi;
  if (base < 0) base += 360;
  if (base <= 30) base += 360;
  const float p[] = {(base - 150) * 1000 / 240,
      (210 - (kPi-alpha-gamma)*180/kPi) * 1000/240,
      ((kPi-alpha-beta-gamma)*180/kPi + 120) * 1000/240};
  for (int i = 0; i < 3; ++i) {
    if (!isfinite(p[i])) return false;
    out[i] = lroundf(p[i]);
    if (!withinLimits(i+1, out[i])) return false;
  }
  if (out[2] > kInverseServo3Max) return false;
  return true;
}
}
