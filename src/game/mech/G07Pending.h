#pragma once

// Unit G07's calls into original functions other units port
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
#include <string_view>

namespace ma::engine {
class MoeEntity;
class MoeMsg;
class SceneNode;
} // namespace ma::engine

namespace ma::game {
class MAAIBrain;
struct ArmorLocation;
} // namespace ma::game

namespace ma::game::g07_pending {

// --- G03: game options, the players, the profile -------------------------------------------
// MA 0x000e5620 GameOptions::Get, +0x84: a network game is running.
bool GameOptions_isNetworkGame();
// MA 0x000d2770 PlayerList::GetPlayer(index, 0): null while pending.
engine::MoeEntity* PlayerList_getPlayer(std::int32_t index);
// MA 0x000d2880 MAPlayer::GetVehicle: null while pending.
engine::MoeEntity* MAPlayer_getVehicle(engine::MoeEntity* player);
// MA 0x000d2700 MAPlayer::GetLocalIndex(index): 0 while pending.
std::int32_t MAPlayer_getLocalIndex(engine::MoeEntity* player, std::int32_t index);
// MA 0x000d2390 MAPlayer::GetPort: -1 while pending.
std::int32_t MAPlayer_getPort(engine::MoeEntity* player);
// MAPlayer +0xa8 (constructor MA 0x000d3fe0): the player's index; -1 while
// pending.
std::int32_t MAPlayer_index(const engine::MoeEntity* player);
// MAPlayer +0xc2 (constructor MA 0x000d3fe0): a byte the damage rumble
// requires (the player's rumble on); false while pending.
bool MAPlayer_rumbleOn(const engine::MoeEntity* player);
// MAPlayer +0xe8 (constructor MA 0x000d3fe0): the game time (s) MechArmor's
// network cooldown measures from; 0 while pending.
float MAPlayer_lastDamageTime(const engine::MoeEntity* player);
// MAPlayer +0xec (constructor MA 0x000d3fe0): the statistics object; its
// slot 0 reads a statistic, slot 1 writes one. Adds one to `stat` and reads
// it once more (the original's third call, whose answer is dropped).
void MAPlayer_incrementStat(engine::MoeEntity* player, std::int32_t stat);
// 0x0038637d and 0x00384b0d: the Vibration byte of the first and second
// player's profile (local/re/maps/input.md 6); false while pending.
bool Profile_vibrationP1();
bool Profile_vibrationP2();

// --- G05: MAMech ----------------------------------------------------------------------------
// MA 0x000ef5c0 (unnamed; OpenMA: MAMech::PlayerRumbleOn): under an MAPlayer
// its +0xc2, true otherwise; true while pending.
bool MAMech_playerRumbleOn(const engine::MoeEntity* mech);
// MA 0x000ef5f0 (unnamed; OpenMA: MAMech::GetPlayerPort): under an MAPlayer
// its port, -1 otherwise; -1 while pending.
std::int32_t MAMech_playerPort(const engine::MoeEntity* mech);
// MA 0x000eeef0 (unnamed; OpenMA: MAMech::GetAnimationIndex): the index of
// the playing animation among the 26 at +0x83c; 0 while pending.
std::int32_t MAMech_animationIndex(const engine::MoeEntity* mech);
// MA 0x000f25f0 MAMech::ApplyAnimSpeed(speed, out): leaves `out` as it is
// while pending.
void MAMech_applyAnimSpeed(engine::MoeEntity* mech, float speed, Vec3& out);
// MA 0x000f15d0 MAMech::Stomp(corporal)
void MAMech_stomp(engine::MoeEntity* mech, engine::MoeEntity* target);
// MAMech +0x970 / +0x974 (constructor MA 0x000f3cd0): the left and right
// arm limb templates; 0 while pending.
std::uint32_t MAMech_limbTemplate(const engine::MoeEntity* mech, bool left);
// MAMech +0x4bc (constructor MA 0x000f3cd0): the mech type (0x16 gets no
// network kill credit); 0 while pending.
std::int32_t MAMech_type(const engine::MoeEntity* mech);
// MAMech slot 57 (+0xe4): one of the air/jump queries (local/re/maps/
// vtables.md 5.2); false while pending.
bool MAMech_slot57(engine::MoeEntity* mech);
// MA 0x000f5f30 (classified STL by the plan's index, in no unit; MAMech's
// code): prepares a spawned arm limb from the mech (its model path).
void MAMech_prepareLimb(engine::MoeEntity* mech, engine::MoeEntity* limb);

// --- G08: the weapon loadout ----------------------------------------------------------------
// MA 0x000c6110 (unnamed): the loadout walks its weapon groups again after a
// limb was lost.
void MAWeaponLoadout_c6110(engine::MoeEntity* loadout);

// --- G09/G10/G20/G21: fields of the damage sources and other classes ---------------------
// MAProjectile (constructor MA 0x00128ee0): +0x1f0 splash damage, +0x218
// direct damage, +0x228 (handed to MAAIBrain::NotifyAttacker), +0x258 the
// player index of its shooter.
std::uint32_t MAProjectile_splashDamage(const engine::MoeEntity* p);
std::uint32_t MAProjectile_damage(const engine::MoeEntity* p);
std::uint32_t MAProjectile_field228(const engine::MoeEntity* p);
std::int32_t MAProjectile_playerIndex(const engine::MoeEntity* p);
// MAEffect (constructor MA 0x001309f0): +0x190 splash damage, +0x220 direct
// damage, +0x22c the player index of its source.
std::uint32_t MAEffect_splashDamage(const engine::MoeEntity* e);
std::uint32_t MAEffect_damage(const engine::MoeEntity* e);
std::int32_t MAEffect_playerIndex(const engine::MoeEntity* e);
// MAEffectShield +0x230 (class of unit G21): the shield's radius.
void MAEffectShield_setRadius(engine::MoeEntity* shield, float radius);
// MARubble +0x230 (class of unit G21): the damage its contact does.
std::uint32_t MARubble_damage(const engine::MoeEntity* rubble);
// MABuildingDestroyed (constructor MA 0x00126fd0) +0x194 and
// MACorporalDestroyed (constructor MA 0x0017aca0) +0x190: damage per second.
float MABuildingDestroyed_damageRate(const engine::MoeEntity* e);
float MACorporalDestroyed_damageRate(const engine::MoeEntity* e);
// MATurret +0x890 (constructor MA 0x001381b0): the turret's engagement
// radius.
float MATurret_engageRadius(const engine::MoeEntity* turret);
// MATank +0x8a5 (constructor MA 0x001399e0): a byte that keeps a tank out
// of zone-less ground and from being pushed (a boat's, by its use).
bool MATank_field8a5(const engine::MoeEntity* tank);

// --- G11: the AI brain and the armour location ------------------------------------------------
// MA 0x00189ef0 ArmorLocation::Damage(amount) (filed with the AI brains by
// the plan; it belongs with MechArmor): leaves the location as it is and
// answers false while pending.
bool ArmorLocation_damage(ArmorLocation& location, std::int32_t amount);
// MAAIBrain +0x84 (class of unit G11): the brain runs (MAMover's "AI
// Enabled").
void MAAIBrain_setEnabled(MAAIBrain* brain, bool enabled);
// MA 0x0018ac50 MAAIBrain::NotifyAttacker(arg)
void MAAIBrain_notifyAttacker(MAAIBrain* brain, std::uint32_t arg);
// MAAIBrain +0x100: the brain's mode; 0 while pending.
std::int32_t MAAIBrain_mode(const MAAIBrain* brain);

// --- G17/E13: the terrain and its zones -------------------------------------------------------
// MA 0x000de590 MATerrain::GetHeight(position): 0 while pending.
X87 MATerrain_getHeight(const Vec3& position);
// MA 0x000de9d0 MATerrain::GetNormal(out, position): (0, 1, 0) while
// pending.
void MATerrain_getNormal(Vec3& out, const Vec3& position);
// MA 0x0013b9f0 MATerrainInfo::Get: null while pending.
void* MATerrainInfo_get();
// MA 0x0013baa0 MATerrainInfo::IsInZone(a, zone, x, z): false while pending.
bool MATerrainInfo_isInZone(void* info, std::int32_t a, std::int32_t zone, float x, float z);
// MA 0x0013ba70 (unnamed): the zone layer (a, n); null while pending.
const void* MATerrainInfo_layer(void* info, std::int32_t a, std::int32_t n);
// TerrainLayer +0x10 (class of unit G17): the layer's zone bits.
std::uint32_t TerrainLayer_bits(const void* layer);
// MA 0x0013bb00 (unnamed): the zone bits at (x, z); 0 while pending.
std::uint32_t MATerrainInfo_zoneBitsAt(void* info, float x, float z);
// MA 0x000628a0 Terrain::GetHeight(position) on the terrain 0x00387d38:
// 0 while pending.
X87 Terrain_getHeight(const Vec3& position);
// MA 0x00062ad0 Terrain::GetHeightAndNormal(position, normal) on the
// terrain 0x00387d38: leaves the normal as it is while pending.
X87 Terrain_getHeightAndNormal(const Vec3& position, Vec3& normal);

// --- E10: the animated node -------------------------------------------------------------------
// MA 0x00053d30 (unnamed; OpenMA: AnimNode::RebindBones): the mech's node
// binds its bones again after an arm was removed.
void AnimNode_rebindBones(engine::SceneNode* node);

// --- G25: MAModSubObjectState -----------------------------------------------------------------
// MAModSubObjectState +0xe0 (class of unit G25): its flags (0x800..0x8000
// name the armour location it shows).
std::uint32_t MAModSubObjectState_flags(const engine::MoeEntity* modifier);

// --- G28: MAMsg -------------------------------------------------------------------------------
// MA 0x00195180 MAMsg::IsValid, the slot 1 every MA message shares: while
// pending, MoeMsg's own check, which is all it adds to.
bool MAMsg_isValid(const engine::MoeMsg& msg);

// --- G30: ChatterBox --------------------------------------------------------------------------
// MA 0x000d2220 ChatterBox::Get, MA 0x000d2060 ChatterBox::PlayEvent(name,
// entity, 0)
void ChatterBox_playEvent(std::string_view name, engine::MoeEntity* entity);

} // namespace ma::game::g07_pending
