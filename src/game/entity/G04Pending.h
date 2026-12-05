#pragma once

// Unit G04's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's callers
// with the real call and deletes the stub; search for "MA_PENDING(0x<address>".
//
// Reads and writes of other units' objects' fields go through stubs too,
// cited with the owning class's constructor (or the function the field
// belongs to) and the offset, so that the owner finds them the same way.
// Where the original calls through World::Get (MA 0x000cb000, unit G02) the
// stub stands for the pair.

#include "core/Math.h"
#include "game/entity/G04Types.h"

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace ma::engine {
class BoundingVolume;
class MoeEntity;
class MoeEntityLibrary;
class MoeMsg;
class MoePathGraph;
class SDS;
class SceneMgr;
class SceneNode;
} // namespace ma::engine

namespace ma::game::g04_pending {

// --- G02: the World singleton, the network game object, MAGameState ------------------
// MA 0x000cb1e0 World::GetText (TextManager::GetString of the world's text):
// the empty string while pending.
std::u16string_view World_getText(std::uint32_t id);
// MA 0x000c7260 (World +0x48 slot 1): the network game's authority test;
// false without a network object (and while pending).
bool World_netIsAuthority();
// MA 0x000c7350 (World +0x48 slot 5): reports a target's new hit points.
void World_netReportDamage(engine::MoeEntity* source, engine::MoeEntity* target, std::int32_t hitPoints,
                           std::int32_t a, std::int32_t b);
// MA 0x000c7330 (World +0x48 slot 6): credits a destruction.
void World_netReportKill(engine::MoeEntity* target, std::int32_t a, std::int32_t b, std::int32_t c,
                         std::int32_t d, std::int32_t e);
// MA 0x000c7370 (World +0x48 slot 4): reports a salvo fired (the shooter,
// the aim object's target list, the group, the firing mode and its value).
void World_netReportFire(engine::MoeEntity* shooter, const void* targets, std::int32_t group,
                         std::uint32_t mode, float value);
// World +0x14 through MA 0x0002fba0 (an ICF getter): the scene manager.
engine::SceneMgr* World_sceneMgr();
// World +0x18 through MA 0x00070b30 (an ICF getter): the spatial database.
engine::SDS* World_sds();
// MA 0x000cb450 World::SpawnTemplate(library, templateUid, a, b, activate).
engine::MoeEntity* World_spawnTemplate(engine::MoeEntityLibrary* library, std::uint32_t templateUid, bool a,
                                       bool b, bool activate);
// MA 0x000c71b0 World::ReportError(world, entity, format, ...): formats the
// message and hands it to the world's error callback (+0x9c) when one is
// set. The stub takes the formatted text.
void World_reportError(engine::MoeEntity* entity, std::string_view message);
// MA 0x000c7cb0 World::AttachModifierTree(entity, tree, flag)
bool World_attachModifierTree(engine::MoeEntity* entity, engine::MoeEntity* tree, bool flag);
// MA 0x000cbff0 MAGameState::Get: null while pending (no game state).
void* MAGameState_get();
// MA 0x00181e70 MAGameState::IsCollisionDue(entity)
bool MAGameState_isCollisionDue(void* state, engine::MoeEntity* entity);
// MA 0x00181ef0 MAGameState::ShouldProcessCollision(entity)
bool MAGameState_shouldProcessCollision(void* state, engine::MoeEntity* entity);
// MA 0x00181f80 MAGameState::ShouldSyncVisual(entity)
bool MAGameState_shouldSyncVisual(void* state, engine::MoeEntity* entity);

// --- G27: the resource cache (World +0x58) and the resource zones ----------------------
// MA 0x000fc7e0 ResourceCache::InstantiateNode(path)
engine::SceneNode* ResourceCache_instantiateNode(std::string_view path);
// MA 0x000fced0 ResourceCache::PreloadNodeByPath(path)
bool ResourceCache_preloadNodeByPath(std::string_view path);
// MA 0x000fcc10 ResourceCache::PreloadEffect(path)
bool ResourceCache_preloadEffect(std::string_view path);
// MA 0x000fd190 ResourceCache::LoadMTB(path)
void ResourceCache_loadMtb(std::string_view path);
// MA 0x000fd290 ResourceCache::InstantiateMTB(path, library)
engine::MoeEntity* ResourceCache_instantiateMtb(std::string_view path, engine::MoeEntityLibrary* library);
// MA 0x0038924c..0x00389250: the resource zones' list (MAResourceUpdate,
// unit G27); empty while pending.
std::span<engine::MoeEntity* const> MAResourceUpdate_zones();
// MAResourceUpdate +0xb0: the zone's radius.
float MAResourceUpdate_radius(const engine::MoeEntity* zone);
// MA 0x00178c00: the zone's position.
Vec3 MAResourceUpdate_position(const engine::MoeEntity* zone);
// MA 0x001789d0, 0x00178a50, 0x001782e0: an entity entered, is inside,
// left the zone.
void MAResourceUpdate_enter(engine::MoeEntity* zone, engine::MoeEntity* entity);
void MAResourceUpdate_inside(engine::MoeEntity* zone, engine::MoeEntity* entity);
void MAResourceUpdate_leave(engine::MoeEntity* zone, engine::MoeEntity* entity);

// --- G03: game options, the player -------------------------------------------------------
// MA 0x000e5620 GameOptions::Get, +0x84: a network game is running.
bool GameOptions_isNetworkGame();
// MA 0x000d2460 MAPlayer::OnWeaponGroupSelected(group, info)
void MAPlayer_onWeaponGroupSelected(engine::MoeEntity* player, std::int32_t group, std::uint32_t info);
// MAPlayer +0xa8 (constructor MA 0x000d3fe0): the player's index.
std::int32_t MAPlayer_index(const engine::MoeEntity* player);
// MAPlayer +0xec (constructor MA 0x000d3fe0): the statistics object; its
// slot 0 reads a statistic, slot 1 writes one. Adds one to `stat`.
void MAPlayer_incrementStat(engine::MoeEntity* player, std::int32_t stat);

// --- G14: the aim object SetWeaponTrigger is handed ------------------------------------------
// The player's HUD (MAPlayerHUD, vtable 0x00311590, or its base
// PlayerTargeting 0x003126f8; local/re/maps/camera.md 10.4), called through
// its slots 10-13.
// MA 0x001852b0 MAPlayerHUD::BeginStickyLock (slot 10, +0x28)
void MAPlayerHUD_beginStickyLock(void* hud);
// MA 0x001852c0 MAPlayerHUD::EndStickyLock (slot 11, +0x2c)
void MAPlayerHUD_endStickyLock(void* hud);
// MA 0x001852d0 MAPlayerHUD::IsStickyLock (slot 12, +0x30)
bool MAPlayerHUD_isStickyLock(void* hud);
// MA 0x00199320 PlayerTargeting::GetTargetList (slot 13, +0x34): the
// target list at +0x3c; null while pending.
const void* PlayerTargeting_getTargetList(void* hud);

// --- G05: MAMech --------------------------------------------------------------------------
// MA 0x000ef620 (unnamed): the index of the player owning a mech, -1 when none.
std::int32_t MAMech_playerIndex(const engine::MoeEntity* mech);
// MAMech +0x500 (constructor MA 0x000f3cd0): a speed MACorporal::ApplyDamage
// compares with 1.0.
float MAMech_field500(const engine::MoeEntity* mech);
// MAMech +0x8ac/+0x8ad/+0x8ae (constructor MA 0x000f3cd0): falling, fallen,
// dying.
bool MAMech_isDown(const engine::MoeEntity* mech);
// MAMech +0x4bc (constructor MA 0x000f3cd0): the mech type (0x16 is exempt
// from the network kill credit).
std::int32_t MAMech_type(const engine::MoeEntity* mech);
// MATank +0x8a5 (constructor MA 0x001399e0): a byte; a ramming mech plays
// "Bld-Metal Hits" on a tank only while it is 0.
bool MATank_field8a5(const engine::MoeEntity* tank);

// --- G07: the damage and destroyed messages, the MA physics body -------------------------
// MA 0x00188670 MADamageMsg::MADamageMsg(receiver, sender), the impact info
// copied in, MA 0x00188760 MADamageMsg::Send, MA 0x001886e0 (destructor).
void MADamageMsg_send(engine::MoeEntity* receiver, engine::MoeEntity* sender, const g04::ImpactInfo& impact);
// MA 0x00186ed0 MADestroyedMsg::MADestroyedMsg(receiver, sender), the impact
// info copied in when given, MA 0x00186fc0 Post, MA 0x00186f40 destructor.
void MADestroyedMsg_post(engine::MoeEntity* receiver, engine::MoeEntity* sender,
                         const g04::ImpactInfo* impact);
// The fields of a damage / destroyed message (types 0x65 / 0x66); the
// constructors' values while pending.
g04::DamageMsgFields MADamageMsg_fields(const engine::MoeMsg& msg);
g04::DestroyedMsgFields MADestroyedMsg_fields(const engine::MoeMsg& msg);
// MA 0x001871a0 MAPhysicsBody::MAPhysicsBody (0x2a4 bytes from the
// "Moe\Physics" heap) and MA 0x001870d0 MAPhysicsBody::SetOwner: null while
// pending.
engine::MoePhysicsBody* MAPhysicsBody_create(engine::MoeEntity* owner);
// The body's slot 0 (its deleting destructor), as MACorporal's destructor
// frees it.
void MAPhysicsBody_destroy(engine::MoePhysicsBody* body);
// MA 0x00187520 MAPhysicsBody::IsOnGround(position)
bool MAPhysicsBody_isOnGround(engine::MoePhysicsBody* body, const Vec3& position);

// --- E16: the physics body ------------------------------------------------------------------
// The fields MACorporal reads and writes (MoePhysicsBody, 0x2a4 bytes with
// MAPhysicsBody's).
Vec3 MoePhysicsBody_position(const engine::MoePhysicsBody* body);                // +0x48
void MoePhysicsBody_setPosition(engine::MoePhysicsBody* body, const Vec3& p);    // +0x48
Vec3 MoePhysicsBody_angles(const engine::MoePhysicsBody* body);                  // +0x74 heading, pitch, roll
void MoePhysicsBody_setAngles(engine::MoePhysicsBody* body, const Vec3& a);      // +0x74
float MoePhysicsBody_field80(const engine::MoePhysicsBody* body);                // +0x80
float MoePhysicsBody_field88(const engine::MoePhysicsBody* body);                // +0x88
void MoePhysicsBody_setField80(engine::MoePhysicsBody* body, float v);           // +0x80
void MoePhysicsBody_setField88(engine::MoePhysicsBody* body, float v);           // +0x88
Vec3 MoePhysicsBody_gravity(const engine::MoePhysicsBody* body);                 // +0x130
void MoePhysicsBody_setGravity(engine::MoePhysicsBody* body, const Vec3& g);     // +0x130
float MoePhysicsBody_maxSpeed(const engine::MoePhysicsBody* body);               // +0x114
float MoePhysicsBody_maxAccel(const engine::MoePhysicsBody* body);               // +0x11c
float MoePhysicsBody_maxRotationSpeed(const engine::MoePhysicsBody* body);       // +0x120
float MoePhysicsBody_maxRotationAccel(const engine::MoePhysicsBody* body);       // +0x128
float MoePhysicsBody_mass(const engine::MoePhysicsBody* body);                   // +0x13c
float MoePhysicsBody_collisionCoeff(const engine::MoePhysicsBody* body);         // +0x158
void MoePhysicsBody_setVelocity1ac(engine::MoePhysicsBody* body, const Vec3& v); // +0x1ac
void MoePhysicsBody_setFlags261(engine::MoePhysicsBody* body);                   // +0x261 = +0x262 = 1
void MoePhysicsBody_setFlags26c(engine::MoePhysicsBody* body);                   // +0x26c = +0x26d = 1
g04::ImpactInfo MoeImpactInfo_initFromBody(const engine::MoePhysicsBody* body);  // MA 0x0021b030
// The body's slot 3 (+0x0c, MA 0x00217080 shared): airborne at a position.
bool MoePhysicsBody_slot3(engine::MoePhysicsBody* body, const Vec3& position);
void MoePhysicsBody_setMass(engine::MoePhysicsBody* body, float v);             // MA 0x002191c0
void MoePhysicsBody_setMaxSpeed(engine::MoePhysicsBody* body, float v);         // MA 0x00216f10
void MoePhysicsBody_setSpeedCap(engine::MoePhysicsBody* body, float v);         // MA 0x00216f30
void MoePhysicsBody_setMaxAccel(engine::MoePhysicsBody* body, float v);         // MA 0x00216f80
void MoePhysicsBody_setMaxRotationSpeed(engine::MoePhysicsBody* body, float v); // MA 0x00216f90
void MoePhysicsBody_setMaxRotationAccel(engine::MoePhysicsBody* body, float v); // MA 0x00216fb0
void MoePhysicsBody_setCollisionCoeff(engine::MoePhysicsBody* body, float v);   // MA 0x00216fc0
void MoePhysicsBody_setSteerToAngle(engine::MoePhysicsBody* body, bool on);     // MA 0x00216fd0
void MoePhysicsBody_setGravityDisabled(engine::MoePhysicsBody* body, bool on);  // MA 0x00216fe0
void MoePhysicsBody_setTerrainFollow(engine::MoePhysicsBody* body, bool on);    // MA 0x00216ff0
void MoePhysicsBody_setDriveEnabled(engine::MoePhysicsBody* body, bool on);     // MA 0x00217000
void MoePhysicsBody_setTurnPercent(engine::MoePhysicsBody* body, std::int32_t a, std::int32_t b,
                                   std::int32_t c,
                                   std::int32_t d);                         // MA 0x00217710
void MoePhysicsBody_step(engine::MoePhysicsBody* body, std::uint32_t dtMs); // MA 0x00219d60
// MA 0x00218080 (unnamed): moves *value toward 0 with *rate (spring a,
// damping b); returns a value the callers drop.
void MoePhysics_approach(float* value, float* rate, float a, float b);

// --- G08: the weapon loadout ----------------------------------------------------------------
// MAWeaponLoadout methods (the loadout is MACorporal +0xbc).
float MAWeaponLoadout_groupMaxRange(engine::MoeEntity* loadout, std::int32_t group, std::int32_t a,
                                    std::int32_t b);                         // MA 0x000c5810
float MAWeaponLoadout_c5760(engine::MoeEntity* loadout, std::int32_t group); // MA 0x000c5760
void MAWeaponLoadout_countActiveBarrels(engine::MoeEntity* loadout, std::int32_t group, std::int32_t a,
                                        std::int32_t b);                             // MA 0x000c58f0
float MAWeaponLoadout_c56b0(engine::MoeEntity* loadout, std::int32_t group);         // MA 0x000c56b0
void MAWeaponLoadout_c5f40(engine::MoeEntity* loadout, bool on);                     // MA 0x000c5f40
void MAWeaponLoadout_c6370(engine::MoeEntity* loadout, std::int32_t i);              // MA 0x000c6370
void MAWeaponLoadout_c6790(engine::MoeEntity* loadout, std::int32_t i);              // MA 0x000c6790
std::uint32_t MAWeaponLoadout_c5240(engine::MoeEntity* loadout, std::int32_t group); // MA 0x000c5240
std::uint32_t MAWeaponLoadout_c5050(engine::MoeEntity* loadout, std::int32_t group); // MA 0x000c5050
void MAWeaponLoadout_c67b0(engine::MoeEntity* loadout, std::int32_t group);          // MA 0x000c67b0
bool MAWeaponLoadout_c6b80(engine::MoeEntity* loadout);                              // MA 0x000c6b80
bool MAWeaponLoadout_c59a0(engine::MoeEntity* loadout, std::int32_t group);          // MA 0x000c59a0
std::uint32_t MAWeaponLoadout_c64e0(engine::MoeEntity* loadout, const void* input, std::int32_t group,
                                    std::uint32_t arg);                              // MA 0x000c64e0
std::uint32_t MAWeaponLoadout_c5dd0(engine::MoeEntity* loadout, std::int32_t group); // MA 0x000c5dd0
float MAWeaponLoadout_c5e80(engine::MoeEntity* loadout, std::int32_t group);         // MA 0x000c5e80
// MA 0x000c6810 MAWeaponLoadout::FireSalvo(targets, group, mode, value, flag)
bool MAWeaponLoadout_fireSalvo(engine::MoeEntity* loadout, const void* targets, std::int32_t group,
                               std::uint32_t mode, float value, bool flag);
void MAWeaponLoadout_setClassEffects(engine::MoeEntity* loadout, std::int32_t group, std::uint32_t mode,
                                     bool firing, float scale); // MA 0x000c66a0

// --- G22/G25: the sub-object modifiers ---------------------------------------------------
// MAModSubObject slot 29 (+0x74, MA 0x00122b30 GetNode): the modifier's node.
engine::SceneNode* MAModSubObject_getNode(engine::MoeEntity* modifier);
// MAModSubObjectState +0xe0 (constructor in unit G25): its flags (0x200000
// marks the target node).
std::uint32_t MAModSubObjectState_flags(const engine::MoeEntity* modifier);

// --- G09/G20/G21: fields of the damage sources ---------------------------------------------
// MAProjectile (constructor MA 0x00128ee0): +0x1f0 splash damage, +0x218
// direct damage, +0x258 the player index of its shooter.
std::uint32_t MAProjectile_splashDamage(const engine::MoeEntity* p);
std::uint32_t MAProjectile_damage(const engine::MoeEntity* p);
std::int32_t MAProjectile_playerIndex(const engine::MoeEntity* p);
// MABuildingDestroyed (constructor MA 0x00126fd0) +0x194 and
// MACorporalDestroyed (constructor MA 0x0017aca0) +0x190: damage per second.
float MABuildingDestroyed_damageRate(const engine::MoeEntity* e);
float MACorporalDestroyed_damageRate(const engine::MoeEntity* e);
// MAEffect (constructor MA 0x001309f0): +0x190 splash damage, +0x220 direct
// damage, +0x22c the player index of its source. SpawnEffect reads and
// writes +0x22c of other classes too (the spawning corporal's, a spawned
// mech's), whatever lies there.
std::uint32_t MAEffect_splashDamage(const engine::MoeEntity* e);
std::uint32_t MAEffect_damage(const engine::MoeEntity* e);
std::int32_t MAEffect_playerIndex(const engine::MoeEntity* e);
void MAEffect_setPlayerIndex(engine::MoeEntity* e, std::int32_t index);
// MA 0x00130d30 MAEffect::AttachTo(entity, arg)
void MAEffect_attachTo(engine::MoeEntity* effect, engine::MoeEntity* to, std::uint32_t arg);
// MA 0x0017b300 MACorporalDestroyed::RegisterWreck
void MACorporalDestroyed_registerWreck(engine::MoeEntity* wreck);
// MA 0x00188ae0 MAPowerupDrop::SpawnPowerups(count, spawned, position, a, b, c);
// MAPowerupDrop +0x9c (constructor in MA 0x00188db0): its powerup count.
void MAPowerupDrop_spawnPowerups(engine::MoeEntity* drop, std::int32_t count, std::int32_t* spawned,
                                 const Vec3& position, std::int32_t a, std::int32_t b, std::int32_t c);
std::int32_t MAPowerupDrop_count(const engine::MoeEntity* drop);

// --- G17/G18/E13: terrain and environment --------------------------------------------------
// MA 0x00387d34: the terrain entity (MATerrain, unit G17) the spawned
// effects and burning wrecks are attached to; null while pending.
engine::MoeEntity* MATerrain_instance();
// MA 0x000de590 MATerrain::GetHeight(position)
X87 MATerrain_getHeight(const Vec3& position);
// MA 0x00062ad0 Terrain::GetHeightAndNormal(position, normal) on the terrain
// MA 0x00387d38: leaves the normal as it was while pending.
void Terrain_getHeightAndNormal(const Vec3& position, Vec3& normal);
// MA 0x000d4ee0 MAEnvironment::Get: null while pending.
void* MAEnvironment_get();
// MA 0x000d6ac0 MAEnvironment::SpawnBuildingFire(path, localPosition, node)
void MAEnvironment_spawnBuildingFire(void* environment, std::string_view path, const Vec3& local,
                                     engine::SceneNode* node);

// --- G30: ChatterBox -------------------------------------------------------------------------
// MA 0x000d2220 ChatterBox::Get, MA 0x000d2060 ChatterBox::PlayEvent(name, entity, 0)
void ChatterBox_playEvent(std::string_view name, engine::MoeEntity* entity);

// --- G11/G13: path graphs and roads ----------------------------------------------------------
// MA 0x00387ae8: the path database (MAPathDB, unit G11); null while pending.
void* MAPathDB_instance();
// MA 0x00132be0 MAPathDB::GetGraph(i)
engine::MoePathGraph* MAPathDB_getGraph(void* db, std::int32_t i);
// MA 0x0011faa0 RoadDef::ParseRoadsSection, MA 0x0011d280 RoadNode::Transform
// (the tools build only; nothing in retail reaches them).
void RoadDef_parseRoadsSection(std::vector<RoadNode*>& nodes, std::uint32_t ownerUid);

// --- E02/E04/E06/E08: sound, meshes, the marker shapes, the scene queries --------------------
// MA 0x00030340 SoundVoice::Release(0)
void SoundVoice_release(SoundVoice* voice);
// MA 0x00011900 RenderHelper::Get (G01); MA 0x0004ae30 and 0x0004abb0 (E06):
// the procedural cone (radius, height, sides, colour, 0) and sphere (radius,
// colour) the disabled marker is built from; false while pending.
bool Procedural_cone(float radius, float height, std::int32_t sides, std::uint32_t colour, mgMesh** out);
bool Procedural_sphere(float radius, std::uint32_t colour, mgMesh** out);
// The mesh's slots 15 (+0x3c) and 29 (+0x74, release).
void mgMesh_slot15(mgMesh* mesh);
void mgMesh_release(mgMesh* mesh);
// MA 0x00055450 Object3D::AddMesh(mesh, 1)
void Object3D_addMesh(engine::SceneNode* object, mgMesh* mesh, bool flag);
// MA 0x0004b7b0 SceneMgr::CollisionQueryB(query, contacts) through the E08
// query object (SceneMgr +0x18, MA 0x00051bb0): the number of contacts.
// (E07's SceneMgr::queryB takes untyped arguments and drops the answer.)
std::int32_t SceneMgr_collisionQuery(engine::SceneMgr* sceneMgr, const g04::CollisionQuery& query,
                                     std::vector<g04::CollisionContact>& contacts);
// MA 0x001f71e0 (core's OBB corner points, not ported yet): the eight
// corners of an OBB volume's world box.
void OBBVolume_corners(const engine::BoundingVolume& volume, Vec3 (&corners)[8]);

// --- the game's file manager ------------------------------------------------------------------
// MA 0x00024920 File::Exists through the game's FileManager singleton (the
// App's, unit G01; vfs::FileManager::exists ports the function): false
// while no singleton is reachable.
bool File_exists(std::string_view path);

} // namespace ma::game::g04_pending
