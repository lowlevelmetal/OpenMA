#pragma once

// Unit G08's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's callers
// with the real call and deletes the stub; search for "MA_PENDING(0x<address>".
//
// Reads and writes of other units' objects' fields go through stubs too,
// cited with the owning class's constructor and the offset.

#include "core/Math.h"

#include <cstdint>

namespace ma::engine {
class MoeEntity;
class SceneNode;
} // namespace ma::engine

namespace ma::game {
class MABarrel;
class MAPlayerHUD;
class TargetList;
} // namespace ma::game

namespace ma::game::g08_pending {

// --- G05: MAMech (constructor MA 0x000f3cd0) -------------------------------------------------
// +0x59c the heat percentage (int), +0x598 the heat, +0x590 its maximum.
std::int32_t MAMech_heatPercent(const engine::MoeEntity* mech);
float MAMech_heat(const engine::MoeEntity* mech);
float MAMech_maxHeat(const engine::MoeEntity* mech);
// MA 0x000ef050 MAMech::SetHeat
void MAMech_setHeat(engine::MoeEntity* mech, float heat);
// MA 0x000ef030 (named MAMech::SetResourceZoneFlag): the byte +0x4c0 + slot;
// the barrels set slots 3-6 (their weapon group's fire class plus 3) while
// their trigger is held.
void MAMech_setResourceZoneFlag(engine::MoeEntity* mech, std::int32_t slot, bool on);
// +0x1c4: a float SpawnProjectile sets to 0.7 (MA 0x0034c560) on every shot
// of a mech's barrel (meaning not known).
void MAMech_setField1c4(engine::MoeEntity* mech, float value);
// +0x9a8: a UID; a mech's anti-missile barrels hold fire while it is set, and
// a seeking missile fired at a mech goes for it instead (meaning not known).
std::uint32_t MAMech_field9a8(const engine::MoeEntity* mech);
// +0x4b0: the torso's scene node.
engine::SceneNode* MAMech_torsoNode(const engine::MoeEntity* mech);
// MA 0x000f0a10 MAMech::IsVibrationEnabled. The barrels call it with their
// parent (the weapon group) as `this`; it reads only that object's parent.
bool MAMech_isVibrationEnabled(engine::MoeEntity* self);

// --- G43: the weapon groups (MAWpnGrp, constructor MA 0x001132f0) and target lists ---------
// +0xa8 the fire class, +0xb0 the upgrade level, +0xb8 the seeker flag.
std::int32_t MAWpnGrp_fireClass(const engine::MoeEntity* group);
std::int32_t MAWpnGrp_level(const engine::MoeEntity* group);
bool MAWpnGrp_isSeeker(const engine::MoeEntity* group);
// MA 0x00113630 (unnamed): the group's first child, as its MABarrel.
MABarrel* MAWpnGrp_barrel(engine::MoeEntity* group);
// MA 0x00113770 (unnamed): +0xb4 = MAWpnGrp::GetBarrel (the weapon bay's
// barrel node), returned.
engine::SceneNode* MAWpnGrp_updateBarrelNode(engine::MoeEntity* group);
// MA 0x00113790 MAWpnGrp::Fire(aim, overheated, trigger, target, offset,
// rateScale, locked)
bool MAWpnGrp_fire(engine::MoeEntity* group, const Vec3* aim, bool overheated, std::uint32_t trigger,
                   engine::MoeEntity* target, const Vec3* offset, float rateScale, bool locked);
// MA 0x00113810 MAWpnGrp::FireEffectOnly(overheated, trigger, rateScale)
bool MAWpnGrp_fireEffectOnly(engine::MoeEntity* group, bool overheated, std::uint32_t trigger,
                             float rateScale);
// MA 0x00114c40 MAWpnGrp::AimAtEntity(shooter, from, target, group, scale,
// locked) and MA 0x00114f90 MAWpnGrp::AimAtPoint(shooter, from, point, group,
// scale, locked): the aim adjustment for a barrel at `from` (FireSalvo hands
// it to MAWpnGrp::Fire as the target offset, which the projectile's aim
// point gets added).
Vec3 MAWpnGrp_aimAtEntity(engine::MoeEntity* shooter, const Vec3& from, engine::MoeEntity* target,
                          engine::MoeEntity* group, float scale, bool locked);
Vec3 MAWpnGrp_aimAtPoint(engine::MoeEntity* shooter, const Vec3& from, Vec3 point, engine::MoeEntity* group,
                         float scale, bool locked);

// TargetRec (0x30 bytes; local/re/maps/camera.md 11): the fields FireSalvo
// reads and writes.
struct TargetRecord {
    Vec3 point;          // +0x00 the aim point
    std::uint32_t uid{}; // +0x0c the target (0: a point)
    Vec3 offset;         // +0x10
    bool locked = false; // +0x1c
    float lockTime = 0;  // +0x20
    Vec3 aimOffset;      // +0x24 the aim adjustment the last salvo used
};
// TargetList +0x94 (the current list, an STLport vector of TargetRec;
// constructor MA 0x00116640): its size; 0 without a list.
std::int32_t TargetList_currentCount(const TargetList* list);
// MA 0x00115f90 TargetList::GetCurrent(index, out): a copy of the record.
void TargetList_getCurrent(const TargetList* list, std::int32_t index, TargetRecord& out);
// MA 0x00115ff0 TargetList::GetCurrentPtr(index)
TargetRecord* TargetList_getCurrentPtr(TargetList* list, std::int32_t index);

// --- G09: MAProjectile (constructor MA 0x00128ee0) --------------------------------------------
// +0x1e8 the projectile type (2: dropped on the target from above).
std::int32_t MAProjectile_type(const engine::MoeEntity* projectile);
// +0x1e4 Seeker (read, and cleared for a shot that is not locked).
bool MAProjectile_seeker(const engine::MoeEntity* projectile);
void MAProjectile_clearSeeker(engine::MoeEntity* projectile);
// +0x25c Swarmer
bool MAProjectile_swarmer(const engine::MoeEntity* projectile);
// +0x234 the target's UID, +0x238 the aim point, +0x244 the target offset.
void MAProjectile_setTargetUid(engine::MoeEntity* projectile, std::uint32_t uid);
void MAProjectile_setAimPointField(engine::MoeEntity* projectile, const Vec3& point);
void MAProjectile_setTargetOffset(engine::MoeEntity* projectile, const Vec3& offset);
// MA 0x00129f00 (named maybe_MAProjectile::SetAimPoint)
void MAProjectile_SetAimPoint(engine::MoeEntity* projectile, const Vec3& point);
// MA 0x00128bc0 (named maybe_MAProjectile::InitAntiMissile)
void MAProjectile_initAntiMissile(engine::MoeEntity* projectile);
// +0x228 the shooter's UID.
void MAProjectile_setOwnerUid(engine::MoeEntity* projectile, std::uint32_t uid);
// MA 0x00129ea0 (unnamed), given the barrel.
void MAProjectile_c129ea0(engine::MoeEntity* projectile, MABarrel* barrel);
// +0x21c the launch point.
void MAProjectile_setOrigin(engine::MoeEntity* projectile, const Vec3& origin);
// +0x218 the direct damage, +0x1ec the splash radius, +0x1f0 the splash
// damage, +0x204 the building hole radius.
void MAProjectile_setDamage(engine::MoeEntity* projectile, std::uint32_t damage, float splashRadius,
                            std::uint32_t splashDamage, float holeRadius);
// MA 0x00128ea0 MAProjectile::SetFuse(fused, explodeTime, damage)
void MAProjectile_setFuse(engine::MoeEntity* projectile, bool fused, float explodeTime, std::uint32_t damage);
// +0x254 = 1 and +0x258 = the shooter's player index.
void MAProjectile_setOwnerPlayer(engine::MoeEntity* projectile, std::int32_t playerIndex);

// --- G21: MAEffect (constructor MA 0x001309f0) ------------------------------------------------
// +0x188: what a barrel spawned the effect for (1 the charge effect, 2 the
// fire effect; 0 otherwise).
std::int32_t MAEffect_barrelKind(const engine::MoeEntity* effect);
void MAEffect_setBarrelKind(engine::MoeEntity* effect, std::int32_t kind);

// --- G17: the terrain entity ------------------------------------------------------------------
// MA 0x00387d34: the terrain entity (MATerrain); null while pending.
engine::MoeEntity* MATerrain_instance();
// MA 0x000de970 MATerrain::GetHeightXZ(x, z)
X87 MATerrain_getHeightXZ(float x, float z);

// --- G14: the player's HUD ----------------------------------------------------------------------
// MA 0x001850a0 MAPlayerHUD::GetPrimaryTarget(out) (slot 16, +0x40)
bool MAPlayerHUD_getPrimaryTarget(MAPlayerHUD* hud, Vec3& out);

} // namespace ma::game::g08_pending
