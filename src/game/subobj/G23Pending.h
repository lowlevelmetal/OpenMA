#pragma once

// Unit G23's calls into original functions other units port and that are not
// ported yet (local/re/port/PLAN.md 4.7). Each stub is named after its
// target, logs "pending: <address> <name>" once (core/Pending.h) and returns
// a neutral value its caller copes with. The unit that ports a target
// replaces the stub's callers with the real call and deletes the stub;
// search for "MA_PENDING(0x<address>".
//
// Reads of another unit's fields (MACamera +0x9c, ...) are stubbed the same
// way and cited with the constructor of the class that owns the field.
//
// What the neutral values leave working: without a camera manager no camera
// is shaken and no lens filter is drawn; the profiles' vibration reads off;
// without the decal code no decal is stamped; a 'Mech target never moves for
// MoveFX.

#include "core/Geometry.h"
#include "core/Math.h"
#include "core/X87.h"

#include <cstdint>
#include <span>

namespace ma::engine {
class CameraNode;
class MoeEntity;
class SceneNode;
class mgMaterialBase;
} // namespace ma::engine

namespace ma::game {

class CameraManager;          // G15
class ConformingTerrainDecal; // G09

namespace pendingG23 {

// --- G15: the cameras ----------------------------------------------------------------
// MA 0x00011820 CameraManager::Get (creates it on first use). Neutral: none.
CameraManager* CameraManager_Get();
// CameraManager +0x00/+0x04: its list of cameras (MACamera entities).
std::span<engine::MoeEntity* const> CameraManager_cameras(CameraManager* manager);
// MACamera +0xba (MA 0x001409f0 MACamera::MACamera): the camera's view is
// enabled.
bool MACamera_viewEnabled(const engine::MoeEntity& camera);
// MACamera +0x9c (MA 0x001409f0 MACamera::MACamera): the camera's node.
engine::SceneNode* MACamera_node(const engine::MoeEntity& camera);
// The same node as the CameraNode it is (its controllers and its camera).
engine::CameraNode* MACamera_cameraNode(const engine::MoeEntity& camera);
// MA 0x000dce70 CameraManager::FindCameraByUID(uid, out): the listed camera
// with the UID. Neutral: none (false).
bool CameraManager_findCameraByUid(CameraManager* manager, std::uint32_t uid, engine::MoeEntity** out);

// --- G33: the player profiles (0x00386260 player 1, 0x003849f0 player 2) -------------
// 0x0038637d and 0x00384b0d: the Vibration byte of the first and second
// player's profile (local/re/maps/input.md 6); false while pending.
bool Profile_vibrationP1();
bool Profile_vibrationP2();

// --- G08: MACorporal ---------------------------------------------------------------
// MA 0x000c6c90 MACorporal::SetFlag19(on): bit 19 of the corporal's flags
// (+0x9c). Neutral: nothing.
void MACorporal_setFlag19(engine::MoeEntity* corporal, bool on);

// --- G21: MAEffectShield -------------------------------------------------------------
// MAEffectShield +0x238 (its strength, 0.5 at construction; local/re/maps/
// fx.md 9.4) and +0x23c (what a hit takes from it), read on the modifier's
// target unchecked in the original. Neutral: 0, and nothing written.
float MAEffectShield_strength(const engine::MoeEntity* shield);
void MAEffectShield_setStrength(engine::MoeEntity* shield, float strength);
float MAEffectShield_hitCost(const engine::MoeEntity* shield);

// --- G17: the terrain entity ---------------------------------------------------------
// 0x00387d34: the terrain entity (MATerrain, MA 0x000debc0
// MATerrain::MATerrain) the spawned effects are attached to; null while
// pending.
engine::MoeEntity* MATerrain_instance();
// MA 0x000de970 MATerrain::GetHeightXZ(x, z): the terrain's height there.
// Neutral: 0.
X87 MATerrain_getHeightXZ(float x, float z);

// --- G09: the decal manager and the conforming terrain decal ------------------------
// MA 0x000cc060 DecalMgr::Get (0x387c30). Neutral: none.
void* DecalMgr_Get();
// MA 0x00182c10 DecalMgr::StampConforming(ray, terrain, material, size,
// angle): a decal conforming to the ground the ray meets, owned by the
// caller. Neutral: none.
ConformingTerrainDecal* DecalMgr_stampConforming(void* decalMgr, const Ray& ray, engine::MoeEntity* terrain,
                                                 engine::mgMaterialBase* material, float size, float angleDeg);
// ConformingTerrainDecal (vtable 0x00311e48, MA 0x001966f0 its
// constructor): slot 0 MA 0x001967f0 (deleting destructor), slot 2 MA
// 0x00196610 (the position), slot 3 MA 0x00196640 (the size), slot 5 MA
// 0x00196670 (the size read).
void ConformingTerrainDecal_destroy(ConformingTerrainDecal* decal);
void ConformingTerrainDecal_setPosition(ConformingTerrainDecal* decal, const Vec3& position);
void ConformingTerrainDecal_setSize(ConformingTerrainDecal* decal, float size);
X87 ConformingTerrainDecal_size(ConformingTerrainDecal* decal);

// --- core (foundation): not ported yet -----------------------------------------------
// MA 0x00037d00 Vec3::RotateY(in, radians, out): the vector turned about Y.
// A foundation function core does not have yet (units.json foundation_owned
// F:core); neutral: the vector unchanged.
Vec3 Vec3_rotateY(const Vec3& v, float radians);

} // namespace pendingG23
} // namespace ma::game
