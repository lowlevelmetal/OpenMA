#pragma once

// MoeImpactInfo (0x50 bytes): what a body knows of the other side of an
// impact (local/re/maps/mech.md 3). The collision code fills one from the
// other body (InitFromBody), adds the contact geometry and hands it to
// MoePhysicsBody::ApplyImpact; MADamageMsg carries a copy (MACorporal's
// collision damage, MA 0x000e6be0).

#include "core/Vector.h"

#include <cstdint>

namespace ma::engine {

class MoeEntity;
class MoePhysicsBody;

struct MoeImpactInfo {
    float mass = 0.0f;           // +0x00 (the other body's mass)
    Vec3 invInertia;             // +0x04 (its inverse inertia, body +0x14c)
    Vec3 velocity;               // +0x10 (its velocity, body +0x54)
    float collisionCoeff = 0.0f; // +0x1c (its restitution, body +0x158)
    Vec3 leverArm;               // +0x20 (the contact point from the centre)
    // +0x2c: three words InitFromBody does not write (the original leaves the
    // stack's contents; OpenMA's are 0). No reader in unit E16.
    Vec3 unknown2c;
    Vec3 normal;                 // +0x38 (the contact normal)
    MoeEntity* other = nullptr;  // +0x44 (the entity hit; the body keeps it at +0x1e4)
    std::uint32_t unknown48 = 0; // +0x48 (set by the collision code; no reader in E16)
    std::uint32_t unknown4c = 0; // +0x4c

    // MA 0x0021b030 MoeImpactInfo::InitFromBody(body): every field but
    // +0x2c..+0x34 zeroed; with a body, its mass, inverse inertia, velocity
    // and restitution copied in.
    void initFromBody(const MoePhysicsBody* body);
};

} // namespace ma::engine
