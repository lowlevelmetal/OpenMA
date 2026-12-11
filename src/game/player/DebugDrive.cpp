#include "game/player/DebugDrive.h"

#include "core/X87.h"
#include "engine/core/GameTimer.h"
#include "engine/physics/MoePhysicsBody.h"
#include "game/entity/MACorporal.h"
#include "game/player/ControlMap.h"
#include "game/player/MAInputMsg.h"
#include "game/units/MAElemental.h"
#include "input/Channels.h"

namespace ma::game {

namespace {

// MA 0x002ef238 and 0x00306768 (doubles): the stick's dead zone.
constexpr double kDeadZone = 0.1;
// MA 0x002e95d0 and 0x002fca24: the throttle and turn percentages.
constexpr float kFull = 100.0f;
constexpr float kFullBack = -100.0f;
// MA 0x00306770: the upward thrust, per second; MA 0x002e9550: its cap.
constexpr float kThrust = 15.0f;
constexpr float kThrustCap = 30.0f;

} // namespace

// MA 0x00137a70 (named maybe_DebugDriveController::Update)
void debugDriveUpdate(MACorporal& entity, const MAInputMsg& msg) {
    const int device = msg.device();
    engine::MoePhysicsBody* body = entity.physicsBody();
    if (body == nullptr)
        return; // OpenMA: the original uses the body unchecked
    body->setSteerToAngle(false);
    const float* thrust = bindInputChannel(input::kChX, device);
    const float* forward = bindInputChannel(input::kChLeftY, device);
    const float* turn = bindInputChannel(input::kChLeftX, device);
    const float* click = bindInputChannel(input::kChLeftThumb, device);

    X87 throttle = 0.0;
    if (static_cast<double>(*forward) > kDeadZone)
        throttle = kFull;
    else if (static_cast<double>(*forward) < -kDeadZone)
        throttle = kFullBack;

    if (!(*thrust == 0.0f)) {
        Vec3& velocity = body->freeState().velocity;
        const X87 y =
            engine::gameTimer().frameDt() * static_cast<X87>(kThrust) + static_cast<X87>(velocity.y);
        auto stored = static_cast<float>(y);
        // The cap is skipped when the sum rounded up to the float.
        if (!(y < static_cast<X87>(stored)) && stored > kThrustCap)
            stored = kThrustCap;
        velocity.y = stored;
    }

    if (body->steerToAngle())
        return;
    if (!(*click == 0.0f) || throttle < 0.0) {
        // MAElemental +0x1e8 (unit G10); OpenMA: 0 for another class (only
        // the elemental's handler calls the drive).
        const MAElemental* elemental = asElemental(&entity);
        const float scale = elemental != nullptr ? elemental->runThreshold() : 0.0f;
        const auto high = static_cast<float>(static_cast<X87>(scale) * static_cast<X87>(kFull));
        if (!(throttle < static_cast<X87>(high)))
            throttle = high;
        const auto low = static_cast<float>(static_cast<X87>(scale) * static_cast<X87>(kFullBack));
        if (!(throttle > static_cast<X87>(low)))
            throttle = low;
    }
    body->setThrottlePercent(ftol32(throttle), true);
    body->setTurnPercent(ftol32(static_cast<X87>(*turn) * static_cast<X87>(kFull)), 0, 0, true);
}

} // namespace ma::game
