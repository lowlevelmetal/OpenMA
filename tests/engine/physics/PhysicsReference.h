#pragma once

// A reference model of MA 0x00219d60 MoePhysicsBody::Step for a ground unit
// on the base body's flat ground (y = 0, MA 0x00212420), written from the
// listing with its roundings: no impulses, overrides, contacts or network
// correction, steer-to-angle off, terrain follow on, no turn radius. The
// rate and angle helpers it calls are tested on their own.

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/physics/MoePhysics.h"

#include <cstdint>

namespace ma::engine::test {

struct ReferenceGroundBody {
    // Parameters and commands.
    float maxAccel = 0.0f;
    float maxRotAccel = 0.0f;
    float maxRot = 0.0f;
    float gravityY = -10.0f;
    float targetSpeed = 0.0f;
    float targetYawRate = 0.0f;

    // The state, the free velocity.
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float vx = 0.0f, vy = 0.0f, vz = 0.0f;
    float speed = 0.0f;
    float heading = 0.0f;
    float yawRate = 0.0f;
    float freeY = 0.0f;

    static bool airborne(float py, float pvy) {
        return static_cast<X87>(py) - 0.0f > 0.05f || pvy > 0.0f;
    }

    void step(std::uint32_t dtMs) {
        const X87 dt = MoePhysics::msToSeconds(dtMs);
        const auto dtF = static_cast<float>(dt);

        // IntegrateRotation: approach the target rate, limit to maxRot (no
        // turn radius), integrate.
        yawRate = static_cast<float>(MoePhysics::approachRate(yawRate, targetYawRate, maxRotAccel, dtMs));
        if (math::abs(yawRate) > maxRot)
            yawRate = yawRate > 0.0f ? maxRot : -maxRot;
        heading = static_cast<float>(static_cast<X87>(yawRate) * dtF + heading);

        // The forward vector: (0, 0, 1) turned by Math::SinCos of the heading.
        float s = 0.0f;
        float c = 0.0f;
        math::sinCos(static_cast<float>(static_cast<X87>(heading) * 0.017453292f), &s, &c);
        const auto fx = static_cast<float>(static_cast<X87>(1.0f) * s + static_cast<X87>(0.0f) * c);
        const auto fz = static_cast<float>(static_cast<X87>(1.0f) * c - static_cast<X87>(s) * 0.0f);

        // IntegrateLinear: drive velocity, gravity on the free velocity while
        // airborne (a downward free velocity cleared on the ground), the move.
        const auto drive = static_cast<float>(MoePhysics::approachRate(speed, targetSpeed, maxAccel, dtMs));
        const bool air = airborne(y, vy);
        if (!air && freeY < 0.0f)
            freeY = 0.0f;
        const float g = air ? gravityY : 0.0f;
        freeY = static_cast<float>(static_cast<X87>(freeY) + static_cast<X87>(g) * dtF);
        float nvx = (0.0f + drive * fx) + 0.0f;
        float nvy = (0.0f + drive * 0.0f) + freeY;
        float nvz = (0.0f + drive * fz) + 0.0f;
        x = static_cast<float>(dt * nvx + x);
        y = static_cast<float>(dt * nvy) + y;
        z = static_cast<float>(dt * nvz) + z;
        speed = static_cast<float>(((static_cast<X87>(nvy) - freeY) * 0.0f + static_cast<X87>(nvz) * fz) +
                                   static_cast<X87>(nvx) * fx);
        // ClampToGround.
        if (!airborne(y, nvy) && nvy < 0.0f)
            nvy = 0.0f;
        if (y < 0.0f)
            y = 0.0f;
        vx = nvx;
        vy = nvy;
        vz = nvz;
    }
};

} // namespace ma::engine::test
