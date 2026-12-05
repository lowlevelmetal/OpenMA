#pragma once

// What unit G04 (MAEntity, MACorporal, MADummyObj) holds of other units'
// classes while they are ported in parallel or later (local/re/port/PLAN.md
// 4.7): forward declarations of the classes it keeps pointers to, and plain
// data stand-ins of the few records it builds or reads by value. Every
// access goes through game/entity/G04Pending.h until their units land; the
// unit that ports a class replaces the declaration or the stand-in here with
// its header.

#include "core/Math.h"
#include "engine/physics/MoeImpactInfo.h"

#include <cstdint>

namespace ma::engine {
class BoundingVolume;
class MoeEntity;
class SceneNode;
// Unit E16 (MoePhysics): the body MACorporal +0xa0 points at (an
// MAPhysicsBody of unit G07, 0x2a4 bytes; engine/physics).
class MoePhysicsBody;
// Unit E02: the sound voice MACorporal +0xc4 holds (engine/sound).
class SoundVoice;
// Unit E04: the meshes of the disabled-corporal marker.
class mgMesh;
} // namespace ma::engine

namespace ma::game {

using engine::mgMesh;
using engine::SoundVoice;
// Unit G13: the road nodes of a .road file (0x54 bytes each).
class RoadNode;

namespace g04 {

// The fields of MADamageMsg (unit G07, 0x6c bytes, type 0x65; constructor MA
// 0x00188670) that G04 reads: the impact info at +0x18 and two flags.
struct DamageMsgFields {
    engine::MoeImpactInfo impact; // +0x18
    bool splash = false;          // +0x68 (0 by the constructor)
    bool direct = true;           // +0x69 (1 by the constructor)
};

// The fields of MADestroyedMsg (unit G07, type 0x66; constructor MA
// 0x00186ed0) that G04 reads.
struct DestroyedMsgFields {
    bool flag18 = true;           // +0x18 (1 by the constructor)
    engine::MoeImpactInfo impact; // +0x1c
};

} // namespace g04
} // namespace ma::game
