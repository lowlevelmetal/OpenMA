#include "game/entity/G04Pending.h"

#include "core/Pending.h"

namespace ma::game::g04_pending {

using engine::MoeEntity;
using engine::MoePhysicsBody;

// --- G27 -----------------------------------------------------------------------------------------

engine::SceneNode* ResourceCache_instantiateNode(std::string_view /*path*/) {
    MA_PENDING(0x000fc7e0, "ResourceCache::InstantiateNode");
    return nullptr;
}

bool ResourceCache_preloadNodeByPath(std::string_view /*path*/) {
    MA_PENDING(0x000fced0, "ResourceCache::PreloadNodeByPath");
    return false;
}

bool ResourceCache_preloadEffect(std::string_view /*path*/) {
    MA_PENDING(0x000fcc10, "ResourceCache::PreloadEffect");
    return false;
}

void ResourceCache_loadMtb(std::string_view /*path*/) {
    MA_PENDING(0x000fd190, "ResourceCache::LoadMTB");
}

MoeEntity* ResourceCache_instantiateMtb(std::string_view /*path*/, engine::MoeEntityLibrary* /*library*/) {
    MA_PENDING(0x000fd290, "ResourceCache::InstantiateMTB");
    return nullptr;
}

std::span<MoeEntity* const> MAResourceUpdate_zones() {
    MA_PENDING(0x00178c00, "MAResourceUpdate zone list (0x38924c)");
    return {};
}

float MAResourceUpdate_radius(const MoeEntity* /*zone*/) {
    MA_PENDING(0x00178c00, "MAResourceUpdate +0xb0 (radius)");
    return 0.0f;
}

Vec3 MAResourceUpdate_position(const MoeEntity* /*zone*/) {
    MA_PENDING(0x00178c00, "MAResourceUpdate position");
    return {};
}

void MAResourceUpdate_enter(MoeEntity* /*zone*/, MoeEntity* /*entity*/) {
    MA_PENDING(0x001789d0, "MAResourceUpdate enter");
}

void MAResourceUpdate_inside(MoeEntity* /*zone*/, MoeEntity* /*entity*/) {
    MA_PENDING(0x00178a50, "MAResourceUpdate inside");
}

void MAResourceUpdate_leave(MoeEntity* /*zone*/, MoeEntity* /*entity*/) {
    MA_PENDING(0x001782e0, "MAResourceUpdate leave");
}

// --- G03 -----------------------------------------------------------------------------------------

bool GameOptions_isNetworkGame() {
    MA_PENDING(0x000e5620, "GameOptions::Get +0x84 (network game)");
    return false;
}

void MAPlayer_onWeaponGroupSelected(MoeEntity* /*player*/, std::int32_t /*group*/, std::uint32_t /*info*/) {
    MA_PENDING(0x000d2460, "MAPlayer::OnWeaponGroupSelected");
}

std::int32_t MAPlayer_index(const MoeEntity* /*player*/) {
    MA_PENDING(0x000d3fe0, "MAPlayer +0xa8 (player index)");
    return -1;
}

void MAPlayer_incrementStat(MoeEntity* /*player*/, std::int32_t /*stat*/) {
    MA_PENDING(0x000d3fe0, "MAPlayer +0xec (statistics)");
}

// --- G14 -----------------------------------------------------------------------------------------

void MAPlayerHUD_beginStickyLock(void* /*hud*/) {
    MA_PENDING(0x001852b0, "MAPlayerHUD::BeginStickyLock (slot 10)");
}

void MAPlayerHUD_endStickyLock(void* /*hud*/) {
    MA_PENDING(0x001852c0, "MAPlayerHUD::EndStickyLock (slot 11)");
}

bool MAPlayerHUD_isStickyLock(void* /*hud*/) {
    MA_PENDING(0x001852d0, "MAPlayerHUD::IsStickyLock (slot 12)");
    return false;
}

const void* PlayerTargeting_getTargetList(void* /*hud*/) {
    MA_PENDING(0x00199320, "PlayerTargeting::GetTargetList (slot 13)");
    return nullptr;
}

// --- G05 -----------------------------------------------------------------------------------------

std::int32_t MAMech_playerIndex(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000ef620, "FUN_000ef620 (MAMech player index)");
    return -1;
}

float MAMech_field500(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x500");
    return 0.0f;
}

bool MAMech_isDown(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x8ac/+0x8ad/+0x8ae");
    return false;
}

std::int32_t MAMech_type(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x4bc (mech type)");
    return 0;
}

bool MATank_field8a5(const MoeEntity* /*tank*/) {
    MA_PENDING(0x001399e0, "MATank +0x8a5");
    return false;
}

// --- G07 -----------------------------------------------------------------------------------------

void MADamageMsg_send(MoeEntity* /*receiver*/, MoeEntity* /*sender*/,
                      const engine::MoeImpactInfo& /*impact*/) {
    MA_PENDING(0x00188670, "MADamageMsg::MADamageMsg / Send");
}

void MADestroyedMsg_post(MoeEntity* /*receiver*/, MoeEntity* /*sender*/,
                         const engine::MoeImpactInfo* /*impact*/) {
    MA_PENDING(0x00186ed0, "MADestroyedMsg::MADestroyedMsg / Post");
}

g04::DamageMsgFields MADamageMsg_fields(const engine::MoeMsg& /*msg*/) {
    MA_PENDING(0x00188670, "MADamageMsg fields");
    return {};
}

g04::DestroyedMsgFields MADestroyedMsg_fields(const engine::MoeMsg& /*msg*/) {
    MA_PENDING(0x00186ed0, "MADestroyedMsg fields");
    return {};
}

MoePhysicsBody* MAPhysicsBody_create(MoeEntity* /*owner*/) {
    MA_PENDING(0x001871a0, "MAPhysicsBody::MAPhysicsBody / SetOwner");
    return nullptr;
}

void MAPhysicsBody_destroy(MoePhysicsBody* /*body*/) {
    MA_PENDING(0x001871a0, "MAPhysicsBody slot 0 (deleting destructor)");
}

bool MAPhysicsBody_isOnGround(MoePhysicsBody* /*body*/, const Vec3& /*position*/) {
    MA_PENDING(0x00187520, "MAPhysicsBody::IsOnGround");
    return false;
}

// --- G08 -----------------------------------------------------------------------------------------

float MAWeaponLoadout_groupMaxRange(MoeEntity* /*loadout*/, std::int32_t /*group*/, std::int32_t /*a*/,
                                    std::int32_t /*b*/) {
    MA_PENDING(0x000c5810, "MAWeaponLoadout::GetGroupMaxRange");
    return 0.0f;
}

float MAWeaponLoadout_c5760(MoeEntity* /*loadout*/, std::int32_t /*group*/) {
    MA_PENDING(0x000c5760, "FUN_000c5760");
    return 0.0f;
}

void MAWeaponLoadout_countActiveBarrels(MoeEntity* /*loadout*/, std::int32_t /*group*/, std::int32_t /*a*/,
                                        std::int32_t /*b*/) {
    MA_PENDING(0x000c58f0, "MAWeaponLoadout::CountActiveBarrels");
}

float MAWeaponLoadout_c56b0(MoeEntity* /*loadout*/, std::int32_t /*group*/) {
    MA_PENDING(0x000c56b0, "FUN_000c56b0");
    return 0.0f;
}

void MAWeaponLoadout_c5f40(MoeEntity* /*loadout*/, bool /*on*/) {
    MA_PENDING(0x000c5f40, "FUN_000c5f40");
}

void MAWeaponLoadout_c6370(MoeEntity* /*loadout*/, std::int32_t /*i*/) {
    MA_PENDING(0x000c6370, "FUN_000c6370");
}

void MAWeaponLoadout_c6790(MoeEntity* /*loadout*/, std::int32_t /*i*/) {
    MA_PENDING(0x000c6790, "FUN_000c6790");
}

std::uint32_t MAWeaponLoadout_c5240(MoeEntity* /*loadout*/, std::int32_t /*group*/) {
    MA_PENDING(0x000c5240, "FUN_000c5240");
    return 0;
}

std::uint32_t MAWeaponLoadout_c5050(MoeEntity* /*loadout*/, std::int32_t /*group*/) {
    MA_PENDING(0x000c5050, "FUN_000c5050");
    return 0;
}

void MAWeaponLoadout_c67b0(MoeEntity* /*loadout*/, std::int32_t /*group*/) {
    MA_PENDING(0x000c67b0, "FUN_000c67b0");
}

bool MAWeaponLoadout_c6b80(MoeEntity* /*loadout*/) {
    MA_PENDING(0x000c6b80, "FUN_000c6b80");
    return false;
}

bool MAWeaponLoadout_c59a0(MoeEntity* /*loadout*/, std::int32_t /*group*/) {
    MA_PENDING(0x000c59a0, "FUN_000c59a0");
    return false;
}

std::uint32_t MAWeaponLoadout_c64e0(MoeEntity* /*loadout*/, const void* /*input*/, std::int32_t /*group*/,
                                    std::uint32_t /*arg*/) {
    MA_PENDING(0x000c64e0, "FUN_000c64e0");
    return 0;
}

std::uint32_t MAWeaponLoadout_c5dd0(MoeEntity* /*loadout*/, std::int32_t /*group*/) {
    MA_PENDING(0x000c5dd0, "FUN_000c5dd0");
    return 0;
}

float MAWeaponLoadout_c5e80(MoeEntity* /*loadout*/, std::int32_t /*group*/) {
    MA_PENDING(0x000c5e80, "FUN_000c5e80");
    return 0.0f;
}

bool MAWeaponLoadout_fireSalvo(MoeEntity* /*loadout*/, const void* /*targets*/, std::int32_t /*group*/,
                               std::uint32_t /*mode*/, float /*value*/, bool /*flag*/) {
    MA_PENDING(0x000c6810, "MAWeaponLoadout::FireSalvo");
    return false;
}

void MAWeaponLoadout_setClassEffects(MoeEntity* /*loadout*/, std::int32_t /*group*/, std::uint32_t /*mode*/,
                                     bool /*firing*/, float /*scale*/) {
    MA_PENDING(0x000c66a0, "MAWeaponLoadout::SetClassEffects");
}

// --- G25 -----------------------------------------------------------------------------------------

std::uint32_t MAModSubObjectState_flags(const MoeEntity* /*modifier*/) {
    MA_PENDING(0x0015d530, "MAModSubObjectState +0xe0 (flags)");
    return 0;
}

// --- G09/G20/G21 ---------------------------------------------------------------------------------

std::uint32_t MAProjectile_splashDamage(const MoeEntity* /*p*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x1f0 (splash damage)");
    return 0;
}

std::uint32_t MAProjectile_damage(const MoeEntity* /*p*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x218 (damage)");
    return 0;
}

std::int32_t MAProjectile_playerIndex(const MoeEntity* /*p*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x258 (player index)");
    return -1;
}

float MABuildingDestroyed_damageRate(const MoeEntity* /*e*/) {
    MA_PENDING(0x00126fd0, "MABuildingDestroyed +0x194");
    return 0.0f;
}

float MACorporalDestroyed_damageRate(const MoeEntity* /*e*/) {
    MA_PENDING(0x0017aca0, "MACorporalDestroyed +0x190");
    return 0.0f;
}

std::uint32_t MAEffect_splashDamage(const MoeEntity* /*e*/) {
    MA_PENDING(0x001309f0, "MAEffect +0x190 (splash damage)");
    return 0;
}

std::uint32_t MAEffect_damage(const MoeEntity* /*e*/) {
    MA_PENDING(0x001309f0, "MAEffect +0x220 (damage)");
    return 0;
}

std::int32_t MAEffect_playerIndex(const MoeEntity* /*e*/) {
    MA_PENDING(0x001309f0, "MAEffect +0x22c (player index)");
    return -1;
}

void MAEffect_setPlayerIndex(MoeEntity* /*e*/, std::int32_t /*index*/) {
    MA_PENDING(0x001309f0, "MAEffect +0x22c (set player index)");
}

void MAEffect_attachTo(MoeEntity* /*effect*/, MoeEntity* /*to*/, std::uint32_t /*arg*/) {
    MA_PENDING(0x00130d30, "MAEffect::AttachTo");
}

void MACorporalDestroyed_registerWreck(MoeEntity* /*wreck*/) {
    MA_PENDING(0x0017b300, "MACorporalDestroyed::RegisterWreck");
}

void MAPowerupDrop_spawnPowerups(MoeEntity* /*drop*/, std::int32_t /*count*/, std::int32_t* /*spawned*/,
                                 const Vec3& /*position*/, std::int32_t /*a*/, std::int32_t /*b*/,
                                 std::int32_t /*c*/) {
    MA_PENDING(0x00188ae0, "MAPowerupDrop::SpawnPowerups");
}

std::int32_t MAPowerupDrop_count(const MoeEntity* /*drop*/) {
    MA_PENDING(0x00188db0, "MAPowerupDrop +0x9c (count)");
    return 0;
}

// --- G17/G18/E13 ---------------------------------------------------------------------------------

MoeEntity* MATerrain_instance() {
    MA_PENDING(0x000de590, "MATerrain instance (0x387d34)");
    return nullptr;
}

X87 MATerrain_getHeight(const Vec3& position) {
    MA_PENDING(0x000de590, "MATerrain::GetHeight");
    return position.y;
}

engine::Terrain* Terrain_instance() {
    MA_PENDING(0x000dea40, "the terrain global 0x387d38 (MATerrain::Activate)");
    return nullptr;
}

void* MAEnvironment_get() {
    MA_PENDING(0x000d4ee0, "MAEnvironment::Get");
    return nullptr;
}

void MAEnvironment_spawnBuildingFire(void* /*environment*/, std::string_view /*path*/, const Vec3& /*local*/,
                                     engine::SceneNode* /*node*/) {
    MA_PENDING(0x000d6ac0, "MAEnvironment::SpawnBuildingFire");
}

// --- G30 -----------------------------------------------------------------------------------------

void ChatterBox_playEvent(std::string_view /*name*/, MoeEntity* /*entity*/) {
    MA_PENDING(0x000d2060, "ChatterBox::PlayEvent");
}

// --- G11/G13 -------------------------------------------------------------------------------------

void* MAPathDB_instance() {
    MA_PENDING(0x00132be0, "MAPathDB instance (0x387ae8)");
    return nullptr;
}

engine::MoePathGraph* MAPathDB_getGraph(void* /*db*/, std::int32_t /*i*/) {
    MA_PENDING(0x00132be0, "MAPathDB::GetGraph");
    return nullptr;
}

void RoadDef_parseRoadsSection(std::vector<RoadNode*>& /*nodes*/, std::uint32_t /*ownerUid*/) {
    MA_PENDING(0x0011faa0, "RoadDef::ParseRoadsSection");
}

// --- E04/E06 -------------------------------------------------------------------------------------

bool Procedural_cone(float /*radius*/, float /*height*/, std::int32_t /*sides*/, std::uint32_t /*colour*/,
                     mgMesh** /*out*/) {
    MA_PENDING(0x0004ae30, "FUN_0004ae30 (procedural cone)");
    return false;
}

bool Procedural_sphere(float /*radius*/, std::uint32_t /*colour*/, mgMesh** /*out*/) {
    MA_PENDING(0x0004abb0, "FUN_0004abb0 (procedural sphere)");
    return false;
}

void mgMesh_slot15(mgMesh* /*mesh*/) {
    MA_PENDING(0x0004ae30, "mesh slot 15");
}

void mgMesh_release(mgMesh* /*mesh*/) {
    MA_PENDING(0x0004ae30, "mesh slot 29 (release)");
}

void OBBVolume_corners(const engine::BoundingVolume& /*volume*/, Vec3 (&corners)[8]) {
    MA_PENDING(0x001f71e0, "OBB corner points");
    for (Vec3& c : corners)
        c = Vec3{};
}

// --- the game's file manager -----------------------------------------------------------------------

bool File_exists(std::string_view /*path*/) {
    MA_PENDING(0x00024920, "File::Exists (the game's FileManager singleton)");
    return false;
}

} // namespace ma::game::g04_pending
