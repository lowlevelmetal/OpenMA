#pragma once

// Unit G14's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's callers
// with the real call and deletes the stub; search for "MA_PENDING(0x<address>".
//
// Reads of other units' objects' fields go through stubs too, cited with the
// owning class's constructor (or the function the field belongs to) and the
// offset, so that the owner finds them the same way.

#include "core/Math.h"

#include <cstdint>

namespace ma::engine {
class CameraNode;
class MoeEntity;
class MoePhysicsBody;
class SceneNode;
} // namespace ma::engine

namespace ma::game {

class MechArmor;
// Unit G43's target list (MA 0x00116640 TargetList::TargetList, 0x9c bytes),
// which PlayerTargeting embeds at +0x3c.
class TargetList;

// A target record (TargetRec, 0x30 bytes, unit G43) as this unit reads it
// (local/re/maps/camera.md 11): the bytes the HUD reads and writes. The rest
// of the original record is not read.
struct TargetRecord {
    Vec3 point;            // +0x00 the aim point
    std::uint32_t uid = 0; // +0x0c the entity's UID; 0 for a point target
    Vec3 offset;           // +0x10 its position raised by its model top less its node's (MA 0x001858f0)
    bool locked = false;   // +0x1c
    float lockTime = 0.0f; // +0x20 seconds of lock accumulated
};

// One entry of the target list's memory of recent targets (+0x18, ten of
// them, 0xc bytes each).
struct RecentTarget {
    std::uint32_t uid = 0; // +0x00
    float lockTime = 0.0f; // +0x04
    float time = 0.0f;     // +0x08 the game time it was remembered
};

namespace g14_pending {

// --- G43: the target list ---------------------------------------------------------------------
// MA 0x00116640 TargetList::TargetList and MA 0x001166d0 TargetList::~TargetList
// (PlayerTargeting's constructor and destructor on +0x3c): null while pending.
TargetList* TargetList_create();
void TargetList_destroy(TargetList* list);
// +0x94 and +0x98 (MA 0x00116640): the sizes of the current and previous
// lists (0x30-byte records), which the HUD reads inline; 0 for no vector.
std::int32_t TargetList_currentCount(const TargetList* list);
std::int32_t TargetList_previousCount(const TargetList* list);
// MA 0x00115f90 TargetList::GetCurrent, MA 0x001160e0 TargetList::GetPrevious,
// MA 0x00116070 TargetList::GetLocked (the index-th locked one): false out of
// range.
bool TargetList_getCurrent(TargetList* list, std::int32_t index, TargetRecord* out);
bool TargetList_getPrevious(TargetList* list, std::int32_t index, TargetRecord* out);
bool TargetList_getLocked(TargetList* list, std::int32_t index, TargetRecord* out);
// MA 0x00116040 TargetList::CountLocked
std::int32_t TargetList_countLocked(TargetList* list);
// MA 0x00116280 TargetList::CurrentContains, MA 0x001162f0 TargetList::PreviousContains
bool TargetList_currentContains(TargetList* list, std::uint32_t uid);
bool TargetList_previousContains(TargetList* list, std::uint32_t uid);
// MA 0x001162b0 TargetList::SetLockState(uid, lockTime, locked)
void TargetList_setLockState(TargetList* list, std::uint32_t uid, float lockTime, bool locked);
// MA 0x00116360 TargetList::RememberRecent(record)
void TargetList_rememberRecent(TargetList* list, const TargetRecord& record);
// MA 0x00115f40 TargetList::FindRecent(uid, out)
bool TargetList_findRecent(TargetList* list, std::uint32_t uid, RecentTarget* out);
// MA 0x00115f10 TargetList::ForgetRecent(uid)
void TargetList_forgetRecent(TargetList* list, std::uint32_t uid);
// MA 0x001163d0 TargetList::SwapAndClear
void TargetList_swapAndClear(TargetList* list);
// MA 0x00116320 TargetList::HasTargets
bool TargetList_hasTargets(TargetList* list);
// MA 0x00116720 TargetList::Add: a record whose first 16 bytes are the point
// and the UID (the rest is the caller's stack in the original).
void TargetList_add(TargetList* list, const Vec3& point, std::uint32_t uid);
// MA 0x00116140 TargetList::SetAimPoint, MA 0x001161b0 TargetList::SetOffset
void TargetList_setAimPoint(TargetList* list, std::int32_t index, const Vec3& point);
void TargetList_setOffset(TargetList* list, std::int32_t index, const Vec3& offset);
// MA 0x00116220 TargetList::CopyOffsetFromPrevious(index)
bool TargetList_copyOffsetFromPrevious(TargetList* list, std::int32_t index);

// --- G43: the weapon groups ---------------------------------------------------------------------
// MA 0x00114b40 MAWpnGrp::HasLineOfFire(from, to, shooter, target, mode)
bool MAWpnGrp_hasLineOfFire(const Ray& from, const Vec3& to, engine::MoeEntity* shooter,
                            engine::MoeEntity* target, std::int32_t mode);
// MA 0x00113770 (unnamed): the group's current barrel's node (MAWpnGrp::GetBarrel's
// answer, kept at +0xb4).
engine::SceneNode* MAWpnGrp_currentBarrelNode(engine::MoeEntity* weaponGroup);
// MAWpnGrp +0xa8 (the weapon group index) and +0xb0 (its slot within the
// group), MA 0x001132f0 MAWpnGrp::MAWpnGrp.
std::int32_t MAWpnGrp_groupIndex(const engine::MoeEntity* weaponGroup);
std::int32_t MAWpnGrp_groupSlot(const engine::MoeEntity* weaponGroup);
// MAWpnGrp +0x9c (MA 0x001132f0): the index of its barrel class name (the
// reticle shell names), -1 for none.
std::int32_t MAWpnGrp_classNameIndex(const engine::MoeEntity* weaponGroup);

// --- G08: the weapon loadout ----------------------------------------------------------------------
// MA 0x000c51d0 and MA 0x000c5200: the loadout's first weapon group child,
// and the one after `weaponGroup`.
engine::MoeEntity* MAWeaponLoadout_firstWeaponGroup(engine::MoeEntity* loadout);
engine::MoeEntity* MAWeaponLoadout_nextWeaponGroup(engine::MoeEntity* loadout,
                                                   engine::MoeEntity* weaponGroup);
// MA 0x000c5050 (unnamed): the loadout's selected slot of `group` (+0x9c + 4 * group).
std::int32_t MAWeaponLoadout_groupSelection(engine::MoeEntity* loadout, std::int32_t group);
// MA 0x000c5180 (unnamed): the weapon group of `group` in its selected slot.
engine::MoeEntity* MAWeaponLoadout_selectedWeaponGroup(engine::MoeEntity* loadout, std::int32_t group);
// MA 0x000c5fd0 MAWeaponLoadout::IsOwnerOverheated
bool MAWeaponLoadout_isOwnerOverheated(engine::MoeEntity* loadout);
// MA 0x000c58f0 MAWeaponLoadout::CountActiveBarrels(group, overheated, all)
std::int32_t MAWeaponLoadout_countActiveBarrels(engine::MoeEntity* loadout, std::int32_t group,
                                                bool overheated, bool all);
// MA 0x000c5810, 0x000c5a50, 0x000c5b10 (group, overheated, all): the
// group's largest projectile range, its first barrel's engage arc and engage
// cylinder radius (x87 returns).
X87 MAWeaponLoadout_groupMaxRange(engine::MoeEntity* loadout, std::int32_t group, bool overheated, bool all);
X87 MAWeaponLoadout_groupEngageArc(engine::MoeEntity* loadout, std::int32_t group, bool overheated, bool all);
X87 MAWeaponLoadout_groupEngageCylinder(engine::MoeEntity* loadout, std::int32_t group, bool overheated,
                                        bool all);
// MA 0x000c52e0 MAWeaponLoadout::IsGroupSeeker
bool MAWeaponLoadout_isGroupSeeker(engine::MoeEntity* loadout, std::int32_t group);
// MA 0x000c54d0, 0x000c5570: the group's Time To Lock and Lose Lock Rate.
X87 MAWeaponLoadout_groupTimeToLock(engine::MoeEntity* loadout, std::int32_t group);
X87 MAWeaponLoadout_groupLoseLockRate(engine::MoeEntity* loadout, std::int32_t group);
// MA 0x000c5380 MAWeaponLoadout::IsGroupMissileClass, MA 0x000c5420
// (named maybe_MAWeaponLoadout::IsGroupPPC): the group's barrel class.
bool MAWeaponLoadout_isGroupMissileClass(engine::MoeEntity* loadout, std::int32_t group);
bool MAWeaponLoadout_isGroupPpc(engine::MoeEntity* loadout, std::int32_t group);
// MA 0x000c5610 (unnamed): how long the group's trigger has been held, ms
// (the barrel's +0x140).
std::uint32_t MAWeaponLoadout_groupTriggerHeldMs(engine::MoeEntity* loadout, std::int32_t group);
// MA 0x000c56b0 (unnamed): the group's charge fraction (an x87 return).
X87 MAWeaponLoadout_groupChargeFraction(engine::MoeEntity* loadout, std::int32_t group);

// --- G05: MAMech (MA 0x000f3cd0 MAMech::MAMech) ------------------------------------------------------
// +0x4b0: the torso node (null for a mech without a torso).
engine::SceneNode* MAMech_torsoNode(const engine::MoeEntity* mech);
// +0x23c: the embedded torso body (its angles at +0x74 heading, +0x7c roll).
engine::MoePhysicsBody* MAMech_torsoBody(engine::MoeEntity* mech);
// +0x4bc: the mech type (0x16 is a person, never a target).
std::int32_t MAMech_type(const engine::MoeEntity* mech);
// +0x1e4: the location armour (null when none).
MechArmor* MAMech_armor(const engine::MoeEntity* mech);
// +0x9a8: the UID of an entity the lock markers of missile groups point at
// instead of the mech (local/re/maps/camera.md, open question 1).
std::uint32_t MAMech_lockPointUid(const engine::MoeEntity* mech);

// --- G15: cameras (MA 0x001409f0 MACamera::MACamera) ------------------------------------------------
// +0x9c: the camera's node.
engine::CameraNode* MACamera_node(engine::MoeEntity* camera);
// +0xb0: the far plane; +0xb4: the field of view, degrees.
float MACamera_farPlane(const engine::MoeEntity* camera);
float MACamera_fov(const engine::MoeEntity* camera);
// MA 0x000e24e0 MACameraThird::SetFollowTorso(on)
bool MACameraThird_setFollowTorso(engine::MoeEntity* camera, bool on);

// --- G17: terrain entities ------------------------------------------------------------------------------
// MATerrain +0x98 (MA 0x000debc0 MATerrain::MATerrain).
void* MATerrain_terrain(engine::MoeEntity* terrain);

// --- G20: the targeting ray filter ---------------------------------------------------------------
// MA 0x001a8990 TargetRayFilter::Accept (vtable 0x003120f8, `shooter` at +4):
// false while pending (the ray hits nothing).
bool TargetRayFilter_accept(engine::MoeEntity* shooter, engine::SceneNode* node);

// --- vfs: missing from the file layer's port (docs/parity/files.md) ------------------------------
// MA 0x000242f0 StreamIO::EnableOpenLog
void StreamIO_EnableOpenLog(bool on);

} // namespace g14_pending
} // namespace ma::game
