#include "input/MouseAim.h"

#include "input/Bindings.h"

#include <cmath>

namespace ma::input {

AimDelta aimDeltaFor(Vec2 counts, const MouseSettings& settings) {
    AimDelta d;
    if (!std::isfinite(counts.x) || !std::isfinite(counts.y))
        return d;
    const float perCount = kDegreesPerCount * settings.sensitivity;
    d.yaw = counts.x * perCount * settings.scaleX;
    // SDL's +y is toward the user: mouse forward is -y.
    const float forward = -counts.y * perCount * settings.scaleY;
    switch (settings.lookY) {
    case MouseLookY::Normal:
        d.pitch = forward;
        break;
    case MouseLookY::Inverted:
        d.pitch = -forward;
        break;
    case MouseLookY::Game:
        d.pitch = forward;
        d.flags |= kAimPitchAsStick;
        break;
    }
    // No motion asks for nothing (no flags either; -0 reads as 0).
    if (d.yaw == 0.0f && d.pitch == 0.0f)
        return {};
    if (d.yaw == 0.0f)
        d.yaw = 0.0f;
    if (d.pitch == 0.0f)
        d.pitch = 0.0f;
    if (settings.slowDown)
        d.flags |= kAimSlowDown;
    return d;
}

} // namespace ma::input
