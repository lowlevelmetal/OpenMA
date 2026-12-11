#pragma once

// What unit G04 (MAEntity, MACorporal, MADummyObj) holds of other units'
// classes: forward declarations of the classes it keeps pointers to, so that
// MACorporal.h need not include their headers. (Its stub list,
// G04Pending.h, went when the last of its targets landed with wave 4.)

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
