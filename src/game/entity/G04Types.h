#pragma once

// What unit G04 (MAEntity, MACorporal, MADummyObj) holds of other units'
// classes while they are ported in parallel or later (local/re/port/PLAN.md
// 4.7): forward declarations of the classes it keeps pointers to, and plain
// data stand-ins of the few records it builds or reads by value. Every
// access goes through game/entity/G04Pending.h until their units land; the
// unit that ports a class replaces the declaration or the stand-in here with
// its header.

#include "core/Math.h"

#include <cstdint>

namespace ma::engine {
class BoundingVolume;
class MoeEntity;
class SceneNode;
// Unit E16 (MoePhysics): the body MACorporal +0xa0 points at (an
// MAPhysicsBody of unit G07, 0x2a4 bytes).
class MoePhysicsBody;
} // namespace ma::engine

namespace ma::game {

// Unit E02: the sound voice MACorporal +0xc4 holds.
class SoundVoice;
// Unit E04: the meshes of the disabled-corporal marker.
class mgMesh;
// Unit G13: the road nodes of a .road file (0x54 bytes each).
class RoadNode;

namespace g04 {

// MoeImpactInfo (unit E16, 0x50 bytes; MA 0x0021b030
// MoeImpactInfo::InitFromBody fills the first 0x20 bytes from a body and
// zeroes the rest but +0x2c..+0x34). Field names are G04's reading.
struct ImpactInfo {
    float mass = 0;                     // +0x00 body +0x13c
    Vec3 velocity;                      // +0x04 body +0x14c
    Vec3 position;                      // +0x10 body +0x54
    float collisionCoeff = 0;           // +0x1c body +0x158
    Vec3 hitPoint;                      // +0x20 (zero from a collision)
    Vec3 unknown2c;                     // +0x2c (left as it was)
    Vec3 normal;                        // +0x38 the contact's normal
    engine::MoeEntity* other = nullptr; // +0x44 the other party
    std::uint32_t contactData = 0;      // +0x48 the contact record's +0x10
    float amount = 0;                   // +0x4c an MAMech's damage amount
};

// The fields of MADamageMsg (unit G07, 0x6c bytes, type 0x65; constructor MA
// 0x00188670) that G04 reads: the impact info at +0x18 and two flags.
struct DamageMsgFields {
    ImpactInfo impact;   // +0x18
    bool splash = false; // +0x68 (0 by the constructor)
    bool direct = true;  // +0x69 (1 by the constructor)
};

// The fields of MADestroyedMsg (unit G07, type 0x66; constructor MA
// 0x00186ed0) that G04 reads.
struct DestroyedMsgFields {
    bool flag18 = true; // +0x18 (1 by the constructor)
    ImpactInfo impact;  // +0x1c
};

// The scene's collision query (unit E08's object behind SceneMgr +0x18,
// reached through MA 0x0004b7b0 SceneMgr::CollisionQueryB): the parameters
// MACorporal passes (0x14 bytes) and one contact of the answer (0x28 bytes).
struct CollisionQuery {
    std::int32_t type = 0;              // +0x00 MACorporal +0xb4 (2 for crushable)
    engine::SceneNode* node = nullptr;  // +0x04
    engine::SceneNode* other = nullptr; // +0x08
    bool flag = false;                  // +0x0c
    // +0x10: nonzero collects every contact; 0 stops the walk over the two
    // nodes' trees at the first (MA 0x000519e0 reads it as an int).
    std::int32_t allContacts = 0;
};
struct CollisionContact {
    std::uint32_t data[4] = {};                     // +0x00
    std::uint32_t data10 = 0;                       // +0x10 (into the impact's +0x48)
    std::uint32_t data14 = 0;                       // +0x14
    const engine::BoundingVolume* volume = nullptr; // +0x18 the volume hit (MA 0x000e83e0)
    Vec3 normal;                                    // +0x1c
};

} // namespace g04
} // namespace ma::game
