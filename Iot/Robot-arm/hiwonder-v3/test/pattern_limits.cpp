#include "../src/kinematics.h"

static_assert(kinematics::feedbackWithinLimits(2, 199), "Accept one-unit boundary error");
static_assert(kinematics::feedbackWithinLimits(2, 188), "Accept exactly twelve units");
static_assert(!kinematics::feedbackWithinLimits(2, 187), "Reject larger boundary error");
static_assert(kinematics::feedbackWithinLimits(2, 712), "Accept upper boundary error");
static_assert(!kinematics::feedbackWithinLimits(2, 713), "Reject larger upper error");
static_assert(kinematics::feedbackWithinLimits(3, 478), "Apply tolerance to servo three");
static_assert(!kinematics::feedbackWithinLimits(3, 477), "Reject excessive servo three error");
static_assert(!kinematics::feedbackWithinLimits(1, -1), "Never accept unavailable feedback");
static_assert(!kinematics::feedbackWithinLimits(1, 1001), "Never accept invalid protocol position");
static_assert(!kinematics::feedbackWithinLimits(4, 500), "Reject invalid bus servo ID");
static_assert(!kinematics::withinLimits(2, 199), "Command limits remain strict");
static_assert(kinematics::clampPosition(2, 199) == 200, "Clamp lower command");
static_assert(kinematics::clampPosition(2, 701) == 700, "Clamp upper command");
static_assert(kinematics::clampPosition(3, 470) == 490, "Exclude previously unreachable target");
static_assert(kinematics::clampPosition(2, 450) == 450, "Preserve in-range command");
static_assert(kinematics::kExtremeS3[0][2] == 730, "Keep S2=200 S3 high above z=10 mm");
static_assert(kinematics::kExtremeS3[1][2] == 820, "Keep S2=450 S3 high within linkage beta");
static_assert(kinematics::kExtremeS3[2][2] == 570, "Keep S2=700 S3 high within linkage beta");
static_assert(kinematics::kSampledXMinMm < kinematics::kSampledXMaxMm, "Recorded X bounds ordered");
static_assert(kinematics::kSampledYMinMm < kinematics::kSampledYMaxMm, "Recorded Y bounds ordered");
static_assert(kinematics::kSampledZMinMm < kinematics::kSampledZMaxMm, "Recorded Z bounds ordered");
