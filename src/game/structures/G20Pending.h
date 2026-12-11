#pragma once

// Unit G20's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's callers
// with the real call and deletes the stub; search for "MA_PENDING(0x<address>".
//
// Reads and writes of other units' objects' fields go through stubs too,
// cited with the owning class's constructor (or the function the field
// belongs to) and the offset, so that the owner finds them the same way.

#include "core/Math.h"

#include <cstdint>
#include <span>
#include <string>

namespace ma::engine {
class MoeEntity;
class SceneNode;
} // namespace ma::engine

namespace ma::game {
class MAAIBrain;
} // namespace ma::game

namespace ma::game::g20_pending {

// --- G03: the profile ---------------------------------------------------------------------------
// 0x0038637d and 0x00384b0d: the Vibration byte of the first and second
// player's profile (local/re/maps/input.md 6); false while pending.
bool Profile_vibrationP1();
bool Profile_vibrationP2();

// --- G05: MAMech --------------------------------------------------------------------------------
// MA 0x000ef5c0 (unnamed; OpenMA: MAMech::PlayerRumbleOn): under an MAPlayer
// its +0xc2, true otherwise; true while pending.
bool MAMech_playerRumbleOn(const engine::MoeEntity* mech);
// MAMech +0x9ac (constructor MA 0x000f3cd0): the skin's name; "" while
// pending.
std::string MAMech_skin(const engine::MoeEntity& mech);
// MA 0x000140b0 (named _STL::basic_string::assign(const char*); it is
// MAMech::SetSkin, +0x9ac assigned): nothing while pending.
void MAMech_setSkin(engine::MoeEntity& mech, const char* skin);

// --- G11: the brain -----------------------------------------------------------------------------
// MAAIBrain +0x84 (constructor MA 0x0018a230): the brain runs (MAMover's
// "AI Enabled"); nothing while pending.
void MAAIBrain_setEnabled(MAAIBrain* brain, bool enabled);

// --- G13: the waypoint groups -------------------------------------------------------------------
// MA 0x00177200 (unnamed; OpenMA: MAWaypointGroup::ResetCursor): +0xa4 = the
// first MAWaypoint child, +0xa8 = 1; nothing while pending.
void MAWaypointGroup_resetCursor(engine::MoeEntity& group);

// --- G15: the cameras ---------------------------------------------------------------------------
// MA 0x00011820 CameraManager::Get and its camera list (+0x00 begin, +0x04
// end): the cameras (MACamera entities); none while pending.
std::span<engine::MoeEntity* const> CameraManager_cameras();
// MACamera +0xba (constructor MA 0x001409f0): the camera's view is enabled; false while pending.
bool MACamera_viewEnabled(const engine::MoeEntity& camera);
// MACamera +0x9c (constructor MA 0x001409f0): the camera's scene node; null while pending.
engine::SceneNode* MACamera_node(const engine::MoeEntity& camera);

// --- G23: the spawn points ----------------------------------------------------------------------
// MAModSubObjectSpawn +0xe0 SubObjHeading (Create MA 0x0014a6e0): degrees
// added to the spawn point's yaw; 0 while pending.
float MAModSubObjectSpawn_heading(const engine::MoeEntity& spawnPoint);

} // namespace ma::game::g20_pending

namespace ma::game {
class MABuilding;
} // namespace ma::game

namespace ma::game::g20_pending {

// --- G09: the projectiles -----------------------------------------------------------------------
// MAProjectile (constructor MA 0x00128ee0): +0x204 BuildingHoleRadius,
// +0x218 its direct damage (MABuilding::OnMessage cuts it for the AI's shots),
// +0x254 a player fired it. 0 / false while pending.
float MAProjectile_buildingHoleRadius(const engine::MoeEntity& projectile);
std::uint32_t MAProjectile_damage(const engine::MoeEntity& projectile);
void MAProjectile_setDamage(engine::MoeEntity& projectile, std::uint32_t damage);
bool MAProjectile_playerFired(const engine::MoeEntity& projectile);
// TerrainDecal (constructor MA 0x00197300) slot 6 (+0x18), e.g. MA
// 0x00196810 ConformingTerrainDecal::Update: the decal rebuilt; whether it
// changed. False while pending.
bool TerrainDecal_update(void* decal);

// --- G15 (misfiled): MABuilding's interior ------------------------------------------------------
// MA 0x000e22c0 (unnamed; OpenMA: MABuilding::ShowInterior(on), filed under
// unit G15 by the plan): the INTERIOR node (+0x244), when there is one, shown
// or hidden (SetVisible(on, 1)). Nothing while pending.
void MABuilding_showInterior(MABuilding& building, bool on);

// --- G18: the environment -----------------------------------------------------------------------
// MA 0x000d4ee0 MAEnvironment::Get: null while pending.
engine::MoeEntity* MAEnvironment_get();
// MAEnvironment +0x208 (constructor MA 0x000d6e60): the buildings' lights
// are on (night); false while pending.
bool MAEnvironment_buildingLights(const engine::MoeEntity& environment);
// MA 0x000d6ac0 MAEnvironment::SpawnBuildingFire(path, localPosition, node):
// the effect under the node. Nothing while pending.
void MAEnvironment_spawnBuildingFire(engine::MoeEntity& environment, const char* path, const Vec3& local,
                                     engine::SceneNode* node);

} // namespace ma::game::g20_pending
