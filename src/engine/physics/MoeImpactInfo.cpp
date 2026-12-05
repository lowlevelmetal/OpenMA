#include "engine/physics/MoeImpactInfo.h"

#include "engine/physics/MoePhysicsBody.h"

namespace ma::engine {

// MA 0x0021b030 MoeImpactInfo::InitFromBody
void MoeImpactInfo::initFromBody(const MoePhysicsBody* body) {
    mass = 0.0f;
    invInertia = {0.0f, 0.0f, 0.0f};
    velocity = {0.0f, 0.0f, 0.0f};
    collisionCoeff = 0.0f;
    leverArm = {0.0f, 0.0f, 0.0f};
    normal = {0.0f, 0.0f, 0.0f};
    other = nullptr;
    unknown48 = 0;
    unknown4c = 0;
    if (body) {
        mass = body->mass();
        invInertia = body->inverseInertia();
        velocity = body->state().velocity;
        collisionCoeff = body->collisionCoeff();
    }
}

} // namespace ma::engine
