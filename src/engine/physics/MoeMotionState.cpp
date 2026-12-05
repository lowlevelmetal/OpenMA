#include "engine/physics/MoeMotionState.h"

namespace ma::engine {

namespace {

constexpr float kMaxRate = 360.0f; // MA 0x320658

// One rate of MA 0x0021b0d0: below -360 (the limit negated in the FPU and
// stored as a float) gives -360, else above 360 gives 360.
float clampRate(float r) {
    const float lo = -kMaxRate;
    if (r < lo)
        return lo;
    if (r > kMaxRate)
        return kMaxRate;
    return r;
}

} // namespace

// MA 0x0021b190 MoeMotionState::Clear
void MoeMotionState::clear() {
    *this = MoeMotionState{};
}

// MA 0x0021b0d0 MoeMotionState::SetAngularRates
void MoeMotionState::setAngularRates(float yaw, float pitchR, float rollR) {
    yaw = clampRate(yaw);
    pitchR = clampRate(pitchR);
    rollR = clampRate(rollR);
    rollRate = rollR;
    pitchRate = pitchR;
    yawRate = yaw;
}

} // namespace ma::engine
