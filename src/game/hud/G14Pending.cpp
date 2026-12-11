#include "game/hud/G14Pending.h"

#include "core/Pending.h"

namespace ma::game::g14_pending {

using engine::MoeEntity;

// --- G43: the target list ---------------------------------------------------------------------------

TargetList* TargetList_create() {
    MA_PENDING(0x00116640, "TargetList::TargetList");
    return nullptr;
}

void TargetList_destroy(TargetList* /*list*/) {
    MA_PENDING(0x001166d0, "TargetList::~TargetList");
}

std::int32_t TargetList_currentCount(const TargetList* /*list*/) {
    MA_PENDING(0x00116640, "TargetList +0x94 (the current list's size)");
    return 0;
}

std::int32_t TargetList_previousCount(const TargetList* /*list*/) {
    MA_PENDING(0x00116640, "TargetList +0x98 (the previous list's size)");
    return 0;
}

bool TargetList_getCurrent(TargetList* /*list*/, std::int32_t /*index*/, TargetRecord* /*out*/) {
    MA_PENDING(0x00115f90, "TargetList::GetCurrent");
    return false;
}

bool TargetList_getPrevious(TargetList* /*list*/, std::int32_t /*index*/, TargetRecord* /*out*/) {
    MA_PENDING(0x001160e0, "TargetList::GetPrevious");
    return false;
}

bool TargetList_getLocked(TargetList* /*list*/, std::int32_t /*index*/, TargetRecord* /*out*/) {
    MA_PENDING(0x00116070, "TargetList::GetLocked");
    return false;
}

std::int32_t TargetList_countLocked(TargetList* /*list*/) {
    MA_PENDING(0x00116040, "TargetList::CountLocked");
    return 0;
}

bool TargetList_currentContains(TargetList* /*list*/, std::uint32_t /*uid*/) {
    MA_PENDING(0x00116280, "TargetList::CurrentContains");
    return false;
}

bool TargetList_previousContains(TargetList* /*list*/, std::uint32_t /*uid*/) {
    MA_PENDING(0x001162f0, "TargetList::PreviousContains");
    return false;
}

void TargetList_setLockState(TargetList* /*list*/, std::uint32_t /*uid*/, float /*lockTime*/,
                             bool /*locked*/) {
    MA_PENDING(0x001162b0, "TargetList::SetLockState");
}

void TargetList_rememberRecent(TargetList* /*list*/, const TargetRecord& /*record*/) {
    MA_PENDING(0x00116360, "TargetList::RememberRecent");
}

bool TargetList_findRecent(TargetList* /*list*/, std::uint32_t /*uid*/, RecentTarget* /*out*/) {
    MA_PENDING(0x00115f40, "TargetList::FindRecent");
    return false;
}

void TargetList_forgetRecent(TargetList* /*list*/, std::uint32_t /*uid*/) {
    MA_PENDING(0x00115f10, "TargetList::ForgetRecent");
}

void TargetList_swapAndClear(TargetList* /*list*/) {
    MA_PENDING(0x001163d0, "TargetList::SwapAndClear");
}

bool TargetList_hasTargets(TargetList* /*list*/) {
    MA_PENDING(0x00116320, "TargetList::HasTargets");
    return false;
}

void TargetList_add(TargetList* /*list*/, const Vec3& /*point*/, std::uint32_t /*uid*/) {
    MA_PENDING(0x00116720, "TargetList::Add");
}

void TargetList_setAimPoint(TargetList* /*list*/, std::int32_t /*index*/, const Vec3& /*point*/) {
    MA_PENDING(0x00116140, "TargetList::SetAimPoint");
}

void TargetList_setOffset(TargetList* /*list*/, std::int32_t /*index*/, const Vec3& /*offset*/) {
    MA_PENDING(0x001161b0, "TargetList::SetOffset");
}

bool TargetList_copyOffsetFromPrevious(TargetList* /*list*/, std::int32_t /*index*/) {
    MA_PENDING(0x00116220, "TargetList::CopyOffsetFromPrevious");
    return false;
}

// --- G43: the weapon groups ----------------------------------------------------------------------------

bool MAWpnGrp_hasLineOfFire(const Ray& /*from*/, const Vec3& /*to*/, MoeEntity* /*shooter*/,
                            MoeEntity* /*target*/, std::int32_t /*mode*/) {
    MA_PENDING(0x00114b40, "MAWpnGrp::HasLineOfFire");
    return false;
}

engine::SceneNode* MAWpnGrp_currentBarrelNode(MoeEntity* /*weaponGroup*/) {
    MA_PENDING(0x00113770, "FUN_00113770 (MAWpnGrp current barrel node)");
    return nullptr;
}

std::int32_t MAWpnGrp_groupIndex(const MoeEntity* /*weaponGroup*/) {
    MA_PENDING(0x001132f0, "MAWpnGrp +0xa8 (group index)");
    return -1;
}

std::int32_t MAWpnGrp_groupSlot(const MoeEntity* /*weaponGroup*/) {
    MA_PENDING(0x001132f0, "MAWpnGrp +0xb0 (slot in the group)");
    return -1;
}

std::int32_t MAWpnGrp_classNameIndex(const MoeEntity* /*weaponGroup*/) {
    MA_PENDING(0x001132f0, "MAWpnGrp +0x9c (barrel class name index)");
    return -1;
}

// --- G08: the weapon loadout -----------------------------------------------------------------------------

MoeEntity* MAWeaponLoadout_firstWeaponGroup(MoeEntity* /*loadout*/) {
    MA_PENDING(0x000c51d0, "FUN_000c51d0 (MAWeaponLoadout first weapon group)");
    return nullptr;
}

MoeEntity* MAWeaponLoadout_nextWeaponGroup(MoeEntity* /*loadout*/, MoeEntity* /*weaponGroup*/) {
    MA_PENDING(0x000c5200, "FUN_000c5200 (MAWeaponLoadout next weapon group)");
    return nullptr;
}

std::int32_t MAWeaponLoadout_groupSelection(MoeEntity* /*loadout*/, std::int32_t /*group*/) {
    MA_PENDING(0x000c5050, "FUN_000c5050 (MAWeaponLoadout group selection)");
    return 0;
}

MoeEntity* MAWeaponLoadout_selectedWeaponGroup(MoeEntity* /*loadout*/, std::int32_t /*group*/) {
    MA_PENDING(0x000c5180, "FUN_000c5180 (MAWeaponLoadout selected weapon group)");
    return nullptr;
}

bool MAWeaponLoadout_isOwnerOverheated(MoeEntity* /*loadout*/) {
    MA_PENDING(0x000c5fd0, "MAWeaponLoadout::IsOwnerOverheated");
    return false;
}

std::int32_t MAWeaponLoadout_countActiveBarrels(MoeEntity* /*loadout*/, std::int32_t /*group*/,
                                                bool /*overheated*/, bool /*all*/) {
    MA_PENDING(0x000c58f0, "MAWeaponLoadout::CountActiveBarrels");
    return 0;
}

X87 MAWeaponLoadout_groupMaxRange(MoeEntity* /*loadout*/, std::int32_t /*group*/, bool /*overheated*/,
                                  bool /*all*/) {
    MA_PENDING(0x000c5810, "MAWeaponLoadout::GetGroupMaxRange");
    return 0.0;
}

X87 MAWeaponLoadout_groupEngageArc(MoeEntity* /*loadout*/, std::int32_t /*group*/, bool /*overheated*/,
                                   bool /*all*/) {
    MA_PENDING(0x000c5a50, "MAWeaponLoadout::GetGroupEngageArc");
    return 0.0;
}

X87 MAWeaponLoadout_groupEngageCylinder(MoeEntity* /*loadout*/, std::int32_t /*group*/, bool /*overheated*/,
                                        bool /*all*/) {
    MA_PENDING(0x000c5b10, "MAWeaponLoadout::GetGroupEngageCylinder");
    return 0.0;
}

bool MAWeaponLoadout_isGroupSeeker(MoeEntity* /*loadout*/, std::int32_t /*group*/) {
    MA_PENDING(0x000c52e0, "MAWeaponLoadout::IsGroupSeeker");
    return false;
}

X87 MAWeaponLoadout_groupTimeToLock(MoeEntity* /*loadout*/, std::int32_t /*group*/) {
    MA_PENDING(0x000c54d0, "MAWeaponLoadout::GetGroupTimeToLock");
    return 0.0;
}

X87 MAWeaponLoadout_groupLoseLockRate(MoeEntity* /*loadout*/, std::int32_t /*group*/) {
    MA_PENDING(0x000c5570, "MAWeaponLoadout::GetGroupLoseLockRate");
    return 0.0;
}

bool MAWeaponLoadout_isGroupMissileClass(MoeEntity* /*loadout*/, std::int32_t /*group*/) {
    MA_PENDING(0x000c5380, "MAWeaponLoadout::IsGroupMissileClass");
    return false;
}

bool MAWeaponLoadout_isGroupPpc(MoeEntity* /*loadout*/, std::int32_t /*group*/) {
    MA_PENDING(0x000c5420, "maybe_MAWeaponLoadout::IsGroupPPC");
    return false;
}

std::uint32_t MAWeaponLoadout_groupTriggerHeldMs(MoeEntity* /*loadout*/, std::int32_t /*group*/) {
    MA_PENDING(0x000c5610, "FUN_000c5610 (MAWeaponLoadout trigger held ms)");
    return 0;
}

X87 MAWeaponLoadout_groupChargeFraction(MoeEntity* /*loadout*/, std::int32_t /*group*/) {
    MA_PENDING(0x000c56b0, "FUN_000c56b0 (MAWeaponLoadout charge fraction)");
    return 0.0;
}

// --- G05: MAMech ------------------------------------------------------------------------------------------

engine::SceneNode* MAMech_torsoNode(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x4b0 (torso node)");
    return nullptr;
}

engine::MoePhysicsBody* MAMech_torsoBody(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x23c (torso body)");
    return nullptr;
}

std::int32_t MAMech_type(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x4bc (mech type)");
    return 0;
}

MechArmor* MAMech_armor(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x1e4 (armour)");
    return nullptr;
}

std::uint32_t MAMech_lockPointUid(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x9a8 (lock point UID)");
    return 0;
}

// --- G15: cameras ------------------------------------------------------------------------------------------

engine::CameraNode* MACamera_node(MoeEntity* /*camera*/) {
    MA_PENDING(0x001409f0, "MACamera +0x9c (node)");
    return nullptr;
}

float MACamera_farPlane(const MoeEntity* /*camera*/) {
    MA_PENDING(0x001409f0, "MACamera +0xb0 (far plane)");
    return 0.0f;
}

float MACamera_fov(const MoeEntity* /*camera*/) {
    MA_PENDING(0x001409f0, "MACamera +0xb4 (field of view)");
    return 0.0f;
}

bool MACameraThird_setFollowTorso(MoeEntity* /*camera*/, bool /*on*/) {
    MA_PENDING(0x000e24e0, "MACameraThird::SetFollowTorso");
    return false;
}

// --- G17: terrain entities ------------------------------------------------------------------------------

void* MATerrain_terrain(MoeEntity* /*terrain*/) {
    MA_PENDING(0x000debc0, "MATerrain +0x98");
    return nullptr;
}

// --- G20: the targeting ray filter -------------------------------------------------------------------------

bool TargetRayFilter_accept(MoeEntity* /*shooter*/, engine::SceneNode* /*node*/) {
    MA_PENDING(0x001a8990, "TargetRayFilter::Accept");
    return false;
}

// --- vfs ---------------------------------------------------------------------------------------------------

void StreamIO_EnableOpenLog(bool /*on*/) {
    MA_PENDING(0x000242f0, "StreamIO::EnableOpenLog (vfs)");
}

} // namespace ma::game::g14_pending
