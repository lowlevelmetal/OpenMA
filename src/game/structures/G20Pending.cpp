#include "game/structures/G20Pending.h"

#include "core/Pending.h"

namespace ma::game::g20_pending {

using engine::MoeEntity;
using engine::SceneNode;

// --- G03 -----------------------------------------------------------------------------------------

bool Profile_vibrationP1() {
    MA_PENDING(0x0038637d, "profile Vibration byte (player 1)");
    return false;
}

bool Profile_vibrationP2() {
    MA_PENDING(0x00384b0d, "profile Vibration byte (player 2)");
    return false;
}

// --- G05 -----------------------------------------------------------------------------------------

bool MAMech_playerRumbleOn(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000ef5c0, "MAMech::PlayerRumbleOn");
    return true;
}

std::string MAMech_skin(const MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x9ac (skin)");
    return {};
}

void MAMech_setSkin(MoeEntity& /*mech*/, const char* /*skin*/) {
    MA_PENDING(0x000140b0, "MAMech::SetSkin");
}

// --- G11 -----------------------------------------------------------------------------------------

void MAAIBrain_setEnabled(MAAIBrain* /*brain*/, bool /*enabled*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x84 (enabled)");
}

// --- G13 -----------------------------------------------------------------------------------------

void MAWaypointGroup_resetCursor(MoeEntity& /*group*/) {
    MA_PENDING(0x00177200, "MAWaypointGroup::ResetCursor");
}

// --- G15 -----------------------------------------------------------------------------------------

std::span<MoeEntity* const> CameraManager_cameras() {
    MA_PENDING(0x00011820, "CameraManager::Get (the camera list)");
    return {};
}

bool MACamera_viewEnabled(const MoeEntity& /*camera*/) {
    MA_PENDING(0x001409f0, "MACamera +0xba (view enabled)");
    return false;
}

SceneNode* MACamera_node(const MoeEntity& /*camera*/) {
    MA_PENDING(0x001409f0, "MACamera +0x9c (scene node)");
    return nullptr;
}

// --- G23 -----------------------------------------------------------------------------------------

float MAModSubObjectSpawn_heading(const MoeEntity& /*spawnPoint*/) {
    MA_PENDING(0x0014a6e0, "MAModSubObjectSpawn +0xe0 (SubObjHeading)");
    return 0.0f;
}

// --- G09 -----------------------------------------------------------------------------------------

float MAProjectile_buildingHoleRadius(const MoeEntity& /*projectile*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x204 (BuildingHoleRadius)");
    return 0.0f;
}

std::uint32_t MAProjectile_damage(const MoeEntity& /*projectile*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x218 (damage)");
    return 0;
}

void MAProjectile_setDamage(MoeEntity& /*projectile*/, std::uint32_t /*damage*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x218 (damage, set)");
}

bool MAProjectile_playerFired(const MoeEntity& /*projectile*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x254 (player fired)");
    return false;
}

bool TerrainDecal_update(void* /*decal*/) {
    MA_PENDING(0x00197300, "TerrainDecal slot 6 (update)");
    return false;
}

// --- G15 -----------------------------------------------------------------------------------------

void MABuilding_showInterior(MABuilding& /*building*/, bool /*on*/) {
    MA_PENDING(0x000e22c0, "MABuilding::ShowInterior");
}

// --- G18 -----------------------------------------------------------------------------------------

MoeEntity* MAEnvironment_get() {
    MA_PENDING(0x000d4ee0, "MAEnvironment::Get");
    return nullptr;
}

bool MAEnvironment_buildingLights(const MoeEntity& /*environment*/) {
    MA_PENDING(0x000d6e60, "MAEnvironment +0x208 (building lights)");
    return false;
}

void MAEnvironment_spawnBuildingFire(MoeEntity& /*environment*/, const char* /*path*/, const Vec3& /*local*/,
                                     SceneNode* /*node*/) {
    MA_PENDING(0x000d6ac0, "MAEnvironment::SpawnBuildingFire");
}

} // namespace ma::game::g20_pending
