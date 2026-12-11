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
// MAPhysicsBody of unit G07, 0x2a4 bytes; game/mech).
class MoePhysicsBody;
// Unit E02: the sound voice MACorporal +0xc4 holds (engine/sound).
class SoundVoice;
// Unit E04: the meshes of the disabled-corporal marker.
class mgMesh;
} // namespace ma::engine

namespace ma::game {

using engine::mgMesh;
using engine::SoundVoice;
// Unit G13: the road nodes of a .road file (0x54 bytes each;
// game/world/roads/RoadDef.h).
struct RoadNode;

} // namespace ma::game
