#include "game/entity/G04Pending.h"

#include "core/Pending.h"

namespace ma::game::g04_pending {

using engine::MoeEntity;
using engine::MoePhysicsBody;

// --- G02 -----------------------------------------------------------------------------------------

std::u16string_view World_getText(std::uint32_t /*id*/) {
    MA_PENDING(0x000cb1e0, "World::GetText");
    return u"";
}

bool World_netIsAuthority() {
    MA_PENDING(0x000c7260, "World net object slot 1 (authority)");
    return false;
}

void World_netReportDamage(MoeEntity* /*source*/, MoeEntity* /*target*/, std::int32_t /*hitPoints*/,
                           std::int32_t /*a*/, std::int32_t /*b*/) {
    MA_PENDING(0x000c7350, "World net object slot 5 (damage report)");
}

void World_netReportKill(MoeEntity* /*target*/, std::int32_t /*a*/, std::int32_t /*b*/, std::int32_t /*c*/,
                         std::int32_t /*d*/, std::int32_t /*e*/) {
    MA_PENDING(0x000c7330, "World net object slot 6 (kill report)");
}

void World_netReportFire(MoeEntity* /*shooter*/, const void* /*targets*/, std::int32_t /*group*/,
                         std::uint32_t /*mode*/, float /*value*/) {
    MA_PENDING(0x000c7370, "World net object slot 4 (fire report)");
}

engine::SceneMgr* World_sceneMgr() {
    MA_PENDING(0x000cb000, "World::Get +0x14 (the scene manager)");
    return nullptr;
}

engine::SDS* World_sds() {
    MA_PENDING(0x000cb000, "World::Get +0x18 (the spatial database)");
    return nullptr;
}

MoeEntity* World_spawnTemplate(engine::MoeEntityLibrary* /*library*/, std::uint32_t /*templateUid*/,
                               bool /*a*/, bool /*b*/, bool /*activate*/) {
    MA_PENDING(0x000cb450, "World::SpawnTemplate");
    return nullptr;
}

void World_reportError(MoeEntity* /*entity*/, std::string_view /*message*/) {
    MA_PENDING(0x000c71b0, "World::ReportError");
}

bool World_attachModifierTree(MoeEntity* /*entity*/, MoeEntity* /*tree*/, bool /*flag*/) {
    MA_PENDING(0x000c7cb0, "World::AttachModifierTree");
    return false;
}

void* MAGameState_get() {
    MA_PENDING(0x000cbff0, "MAGameState::Get");
    return nullptr;
}

bool MAGameState_isCollisionDue(void* /*state*/, MoeEntity* /*entity*/) {
    MA_PENDING(0x00181e70, "MAGameState::IsCollisionDue");
    return false;
}

bool MAGameState_shouldProcessCollision(void* /*state*/, MoeEntity* /*entity*/) {
    MA_PENDING(0x00181ef0, "MAGameState::ShouldProcessCollision");
    return false;
}

bool MAGameState_shouldSyncVisual(void* /*state*/, MoeEntity* /*entity*/) {
    MA_PENDING(0x00181f80, "MAGameState::ShouldSyncVisual");
    return false;
}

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

void MADamageMsg_send(MoeEntity* /*receiver*/, MoeEntity* /*sender*/, const g04::ImpactInfo& /*impact*/) {
    MA_PENDING(0x00188670, "MADamageMsg::MADamageMsg / Send");
}

void MADestroyedMsg_post(MoeEntity* /*receiver*/, MoeEntity* /*sender*/, const g04::ImpactInfo* /*impact*/) {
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

// --- E16 -----------------------------------------------------------------------------------------

Vec3 MoePhysicsBody_position(const MoePhysicsBody* /*body*/) {
    MA_PENDING(0x002191c0, "MoePhysicsBody +0x48 (position)");
    return {};
}

void MoePhysicsBody_setPosition(MoePhysicsBody* /*body*/, const Vec3& /*p*/) {
    MA_PENDING(0x002191c0, "MoePhysicsBody +0x48 (set position)");
}

Vec3 MoePhysicsBody_angles(const MoePhysicsBody* /*body*/) {
    MA_PENDING(0x002191c0, "MoePhysicsBody +0x74 (angles)");
    return {};
}

void MoePhysicsBody_setAngles(MoePhysicsBody* /*body*/, const Vec3& /*a*/) {
    MA_PENDING(0x002191c0, "MoePhysicsBody +0x74 (set angles)");
}

float MoePhysicsBody_field80(const MoePhysicsBody* /*body*/) {
    MA_PENDING(0x002191c0, "MoePhysicsBody +0x80");
    return 0.0f;
}

float MoePhysicsBody_field88(const MoePhysicsBody* /*body*/) {
    MA_PENDING(0x002191c0, "MoePhysicsBody +0x88");
    return 0.0f;
}

void MoePhysicsBody_setField80(MoePhysicsBody* /*body*/, float /*v*/) {
    MA_PENDING(0x002191c0, "MoePhysicsBody +0x80 (set)");
}

void MoePhysicsBody_setField88(MoePhysicsBody* /*body*/, float /*v*/) {
    MA_PENDING(0x002191c0, "MoePhysicsBody +0x88 (set)");
}

Vec3 MoePhysicsBody_gravity(const MoePhysicsBody* /*body*/) {
    MA_PENDING(0x002191c0, "MoePhysicsBody +0x130 (gravity)");
    return {};
}

void MoePhysicsBody_setGravity(MoePhysicsBody* /*body*/, const Vec3& /*g*/) {
    MA_PENDING(0x002191c0, "MoePhysicsBody +0x130 (set gravity)");
}

float MoePhysicsBody_maxSpeed(const MoePhysicsBody* /*body*/) {
    MA_PENDING(0x00216f10, "MoePhysicsBody +0x114 (max speed)");
    return 0.0f;
}

float MoePhysicsBody_maxAccel(const MoePhysicsBody* /*body*/) {
    MA_PENDING(0x00216f80, "MoePhysicsBody +0x11c (max accel)");
    return 0.0f;
}

float MoePhysicsBody_maxRotationSpeed(const MoePhysicsBody* /*body*/) {
    MA_PENDING(0x00216f90, "MoePhysicsBody +0x120 (max rotation speed)");
    return 0.0f;
}

float MoePhysicsBody_maxRotationAccel(const MoePhysicsBody* /*body*/) {
    MA_PENDING(0x00216fb0, "MoePhysicsBody +0x128 (max rotation accel)");
    return 0.0f;
}

float MoePhysicsBody_mass(const MoePhysicsBody* /*body*/) {
    MA_PENDING(0x002191c0, "MoePhysicsBody +0x13c (mass)");
    return 0.0f;
}

float MoePhysicsBody_collisionCoeff(const MoePhysicsBody* /*body*/) {
    MA_PENDING(0x00216fc0, "MoePhysicsBody +0x158 (collision coefficient)");
    return 0.0f;
}

void MoePhysicsBody_setVelocity1ac(MoePhysicsBody* /*body*/, const Vec3& /*v*/) {
    MA_PENDING(0x002191c0, "MoePhysicsBody +0x1ac");
}

void MoePhysicsBody_setFlags261(MoePhysicsBody* /*body*/) {
    MA_PENDING(0x001871a0, "MAPhysicsBody +0x261/+0x262");
}

void MoePhysicsBody_setFlags26c(MoePhysicsBody* /*body*/) {
    MA_PENDING(0x001871a0, "MAPhysicsBody +0x26c/+0x26d");
}

g04::ImpactInfo MoeImpactInfo_initFromBody(const MoePhysicsBody* /*body*/) {
    MA_PENDING(0x0021b030, "MoeImpactInfo::InitFromBody");
    return {};
}

bool MoePhysicsBody_slot3(MoePhysicsBody* /*body*/, const Vec3& /*position*/) {
    MA_PENDING(0x00217080, "MoePhysicsBody slot 3 (airborne)");
    return false;
}

void MoePhysicsBody_setMass(MoePhysicsBody* /*body*/, float /*v*/) {
    MA_PENDING(0x002191c0, "MoePhysicsBody::SetMass");
}

void MoePhysicsBody_setMaxSpeed(MoePhysicsBody* /*body*/, float /*v*/) {
    MA_PENDING(0x00216f10, "MoePhysicsBody::SetMaxSpeed");
}

void MoePhysicsBody_setSpeedCap(MoePhysicsBody* /*body*/, float /*v*/) {
    MA_PENDING(0x00216f30, "MoePhysicsBody::SetSpeedCap");
}

void MoePhysicsBody_setMaxAccel(MoePhysicsBody* /*body*/, float /*v*/) {
    MA_PENDING(0x00216f80, "MoePhysicsBody::SetMaxAccel");
}

void MoePhysicsBody_setMaxRotationSpeed(MoePhysicsBody* /*body*/, float /*v*/) {
    MA_PENDING(0x00216f90, "MoePhysicsBody::SetMaxRotationSpeed");
}

void MoePhysicsBody_setMaxRotationAccel(MoePhysicsBody* /*body*/, float /*v*/) {
    MA_PENDING(0x00216fb0, "MoePhysicsBody::SetMaxRotationAccel");
}

void MoePhysicsBody_setCollisionCoeff(MoePhysicsBody* /*body*/, float /*v*/) {
    MA_PENDING(0x00216fc0, "MoePhysicsBody::SetCollisionCoeff");
}

void MoePhysicsBody_setSteerToAngle(MoePhysicsBody* /*body*/, bool /*on*/) {
    MA_PENDING(0x00216fd0, "MoePhysicsBody::SetSteerToAngle");
}

void MoePhysicsBody_setGravityDisabled(MoePhysicsBody* /*body*/, bool /*on*/) {
    MA_PENDING(0x00216fe0, "MoePhysicsBody::SetGravityDisabled");
}

void MoePhysicsBody_setTerrainFollow(MoePhysicsBody* /*body*/, bool /*on*/) {
    MA_PENDING(0x00216ff0, "MoePhysicsBody::SetTerrainFollow");
}

void MoePhysicsBody_setDriveEnabled(MoePhysicsBody* /*body*/, bool /*on*/) {
    MA_PENDING(0x00217000, "MoePhysicsBody::SetDriveEnabled");
}

void MoePhysicsBody_setTurnPercent(MoePhysicsBody* /*body*/, std::int32_t /*a*/, std::int32_t /*b*/,
                                   std::int32_t /*c*/, std::int32_t /*d*/) {
    MA_PENDING(0x00217710, "MoePhysicsBody::SetTurnPercent");
}

void MoePhysicsBody_step(MoePhysicsBody* /*body*/, std::uint32_t /*dtMs*/) {
    MA_PENDING(0x00219d60, "MoePhysicsBody::Step");
}

void MoePhysics_approach(float* /*value*/, float* /*rate*/, float /*a*/, float /*b*/) {
    MA_PENDING(0x00218080, "FUN_00218080 (approach)");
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

// --- G22/G25 -------------------------------------------------------------------------------------

engine::SceneNode* MAModSubObject_getNode(MoeEntity* /*modifier*/) {
    MA_PENDING(0x00122b30, "MAModSubObject::GetNode (slot 29)");
    return nullptr;
}

std::uint32_t MAModSubObjectState_flags(const MoeEntity* /*modifier*/) {
    MA_PENDING(0x00122b30, "MAModSubObjectState +0xe0 (flags)");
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

void Terrain_getHeightAndNormal(const Vec3& /*position*/, Vec3& /*normal*/) {
    MA_PENDING(0x00062ad0, "Terrain::GetHeightAndNormal");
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

// --- E02/E04/E06/E08 -----------------------------------------------------------------------------

void SoundVoice_release(SoundVoice* /*voice*/) {
    MA_PENDING(0x00030340, "SoundVoice::Release");
}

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

void Object3D_addMesh(engine::SceneNode* /*object*/, mgMesh* /*mesh*/, bool /*flag*/) {
    MA_PENDING(0x00055450, "Object3D::AddMesh");
}

std::int32_t SceneMgr_collisionQuery(engine::SceneMgr* /*sceneMgr*/, const g04::CollisionQuery& /*query*/,
                                     std::vector<g04::CollisionContact>& /*contacts*/) {
    MA_PENDING(0x00051bb0, "SceneMgr::CollisionQueryB (SceneMgr +0x18)");
    return 0;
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
