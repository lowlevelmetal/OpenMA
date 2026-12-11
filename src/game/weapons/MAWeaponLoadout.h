#pragma once

// MAWeaponLoadout (MoeClassInfo 0x0034bcd0, 0xb8 bytes, primary vtable
// 0x002f9a60 with 24 slots, property interface 0x002f9a54 at +0x20, message
// receiver 0x002f9a4c at +0x24; unit G08, local/re/maps/mech.md 7.1): a
// corporal's weapons. Its children are weapon groups (MAWpnGrp, unit G43),
// each with a fire class (0 primary, 1 secondary, 2 tactical, 3 defensive /
// jump jets, 4 special, 5 the sixth slot the corporal cycles to) and an
// upgrade level (0-2); the loadout keeps the current level of each class,
// and "the group" of a class is every child of that class at its current
// level. The loadout answers the HUD's and the AI's questions about a class
// (range, lock-on, ammunition, charge) and fires it.
//
// Slots kept from MAEntity: 0, 2 (MA 0x00133f70, MAEntity's Validate
// forwarded), 5, 6, 8, 9 (MA 0x00122280, MAEntity's Activate), 10 (MA
// 0x00124670, a no-op), 12, 13, 14 (MA 0x00103380 MAEntity::CopyFrom), 15,
// 19, 21-23. The property slots MA 0x00126800 and 0x00126810 jump to
// MAEntity's Save and LoadProperties; the receiver's slot 0 MA 0x00126890 is
// MoeEntity's HandleMessage. Slots 16-18 (MA 0x000c4fd0
// DeclareAttributes, 0x00126870, 0x00126880) are the editor's.

#include "core/Math.h"
#include "game/entity/MAEntity.h"

#include <array>
#include <cstdint>
#include <memory>

namespace ma::game {

class MABarrel;
class TargetList;
struct InputEvent;

class MAWeaponLoadout : public MAEntity {
public:
    static constexpr std::int32_t kClassCount = 6;

    // MA 0x000c50b0 (unnamed; the constructor, inlined in Create): the levels
    // 0, no cursor, flag 0x8 set.
    MAWeaponLoadout();
    // MA 0x000c61b0 MAWeaponLoadout::Create (0xb8 bytes from the
    // "Moe\MoeEntity" heap in the original).
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x002f9a60 --------------------------------------------
    // slot 1 (+0x04) MA 0x000c5100 (scalar deleting), MA 0x000c4fa0 (the
    // destructor: MAEntity's).
    ~MAWeaponLoadout() override;
    // slot 3 (+0x0c) MA 0x000c6c00: a parent that is an MAGroup (asked by
    // name, MA 0x0006ddb0).
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x000c4fc0: "Weapon Loadout".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x000c62a0 (unnamed; OpenMA: MAWeaponLoadout::Update):
    // the first update (or any while the flag 0x00384970 is set) picks the
    // barrels that sound (MA 0x000c6000); then MAEntity's.
    void update(std::uint32_t dtMs) override;
    // slot 20 (+0x50) MA 0x000c4f90 MAWeaponLoadout::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- the groups ------------------------------------------------------------------
    // MA 0x000c5120 (unnamed): the number of MAWpnGrp children.
    std::int32_t groupCount() const;
    // MA 0x000c5150 (unnamed; OpenMA: SetCursor): the cursor (+0x98) becomes
    // the entity; answers whether it is a weapon group (false for none).
    bool setCursor(engine::MoeEntity* group);
    // MA 0x000c6440 (unnamed; OpenMA: NextGroupCursor): the cursor moves to
    // the next weapon group, wrapping (the first one without a cursor).
    engine::MoeEntity* nextGroupCursor();
    // MA 0x000c5180 (unnamed; OpenMA: FindGroup): the first group of the
    // class at its current level.
    engine::MoeEntity* findGroup(std::int32_t fireClass) const;
    // MA 0x000c51d0 (unnamed; OpenMA: FirstGroup) and MA 0x000c5200
    // (OpenMA: NextGroup): the MAWpnGrp children in order.
    engine::MoeEntity* firstGroup() const;
    static engine::MoeEntity* nextGroup(engine::MoeEntity* group);

    // MA 0x000c5030 (unnamed; OpenMA: IsMaxLevel) and MA 0x000c5050
    // (OpenMA: Level): the class's level (+0x9c + class * 4).
    bool isMaxLevel(std::int32_t fireClass) const;
    std::int32_t level(std::int32_t fireClass) const;

    // --- questions about a class (the first group of the class, or all) ------------
    // MA 0x000c5240 (unnamed; OpenMA: TargetsMultiple): the first group's
    // barrel's BarrelEngagesMultipleTargets.
    bool targetsMultiple(std::int32_t fireClass) const;
    // MA 0x000c52e0 MAWeaponLoadout::IsGroupSeeker (the group's +0xb8)
    bool isGroupSeeker(std::int32_t fireClass) const;
    // MA 0x000c5380 MAWeaponLoadout::IsGroupMissileClass
    bool isGroupMissileClass(std::int32_t fireClass) const;
    // MA 0x000c5420 (named maybe_MAWeaponLoadout::IsGroupPPC): the barrel's
    // class name is 6.
    bool isGroupPPC(std::int32_t fireClass) const;
    // MA 0x000c54d0 MAWeaponLoadout::GetGroupTimeToLock, MA 0x000c5570
    // GetGroupLoseLockRate, MA 0x000c5610 (OpenMA: GroupFireRate)
    float groupTimeToLock(std::int32_t fireClass) const;
    float groupLoseLockRate(std::int32_t fireClass) const;
    std::uint32_t groupFireRate(std::int32_t fireClass) const;
    // MA 0x000c56b0 (OpenMA: GroupRefireProgress) and MA 0x000c5760 (OpenMA:
    // GroupFuseProgress): the first barrel's MABarrel::RefireProgress and
    // FuseProgress; 0 without a group.
    X87 groupRefireProgress(std::int32_t fireClass) const;
    X87 groupFuseProgress(std::int32_t fireClass) const;
    // MA 0x000c5810 MAWeaponLoadout::GetGroupMaxRange(class, overheated,
    // ignoreAmmo): the longest range among the barrels that can fire (all
    // with ignoreAmmo); 0 when none.
    float groupMaxRange(std::int32_t fireClass, bool overheated, bool ignoreAmmo) const;
    // MA 0x000c58f0 (named maybe_MAWeaponLoadout::CountActiveBarrels)
    std::int32_t countActiveBarrels(std::int32_t fireClass, bool overheated, bool ignoreAmmo) const;
    // MA 0x000c59a0 (unnamed; OpenMA: IsGroupDisabled): no barrel of the
    // class is undamaged (true without a group).
    bool isGroupDisabled(std::int32_t fireClass) const;
    // MA 0x000c5a50 MAWeaponLoadout::GetGroupEngageArc and MA 0x000c5b10
    // GetGroupEngageCylinder(class, overheated, ignoreAmmo): the first barrel
    // that can fire.
    float groupEngageArc(std::int32_t fireClass, bool overheated, bool ignoreAmmo) const;
    float groupEngageCylinder(std::int32_t fireClass, bool overheated, bool ignoreAmmo) const;
    // MA 0x000c5c90 and MA 0x000c5d30 (unnamed; OpenMA: GroupCurrentAmmo,
    // GroupMaxAmmo): the sums over the class's barrels.
    std::int32_t groupCurrentAmmo(std::int32_t fireClass) const;
    std::int32_t groupMaxAmmo(std::int32_t fireClass) const;
    // MA 0x000c5dd0 and MA 0x000c5e80 (unnamed; OpenMA: GroupMaxCharge,
    // GroupMaxFuseTime): the largest charge and fuse time among them.
    std::uint32_t groupMaxCharge(std::int32_t fireClass) const;
    float groupMaxFuseTime(std::int32_t fireClass) const;
    // MA 0x000c62e0 (unnamed; OpenMA: IsGroupFull) and MA 0x000c6320
    // (OpenMA: AreAllGroupsFull): no ammunition or all of it.
    bool isGroupFull(std::int32_t fireClass) const;
    bool areAllGroupsFull() const;
    // MA 0x000c5fd0 MAWeaponLoadout::IsOwnerOverheated: the parent is a mech
    // at 100 percent heat or more.
    bool isOwnerOverheated() const;
    // MA 0x000c64e0 (unnamed; OpenMA: TriggerMode(input, class,
    // forcePress)): the first undamaged barrel's trigger state; held (1)
    // without one.
    std::uint32_t triggerMode(const InputEvent& input, std::int32_t fireClass, bool forcePress) const;

    // --- changes -------------------------------------------------------------------------
    // MA 0x000c5bd0 (unnamed; OpenMA: SetGroupMaxAmmo): the undamaged
    // barrels' maximum (not below 0).
    void setGroupMaxAmmo(std::int32_t fireClass, std::int32_t maximum);
    // MA 0x000c6370 (unnamed; OpenMA: RefillGroup): the undamaged barrels'
    // ammunition to their maximum.
    void refillGroup(std::int32_t fireClass);
    // MA 0x000c6790 (unnamed; OpenMA: EmptyGroup): maximum 0, refilled.
    void emptyGroup(std::int32_t fireClass);
    // MA 0x000c67b0 (unnamed; OpenMA: UpgradeGroup): one level up (below 3)
    // and refilled, back down when the new level has no barrel that fires.
    void upgradeGroup(std::int32_t fireClass);
    // MA 0x000c6b80 (unnamed; OpenMA: DowngradeSpentGroups): every upgraded
    // class whose barrels are ready (refire progress 1) but cannot fire or
    // are out of ammunition goes down a level; whether any did.
    bool downgradeSpentGroups();
    // MA 0x000c5f40 (unnamed; OpenMA: ReleaseTriggers(clearTrigger)): every
    // group's barrel released (MA 0x0010a710), then every barrel below loses
    // its charge effects (post-order, MA 0x000c5080).
    void releaseTriggers(bool clearTrigger);
    // MA 0x000c6000 (unnamed; OpenMA: RefreshGroups): the first undamaged
    // barrel of each class and level sounds (at the volume for the class's
    // active barrels), the others do not.
    void refreshGroups();
    // MA 0x000c6110 (unnamed; OpenMA: UpdateDamagedBarrels): a group whose
    // barrel node is gone has a damaged, empty barrel; then RefreshGroups.
    void updateDamagedBarrels();

    // --- firing ------------------------------------------------------------------------
    // MA 0x000c65a0 MAWeaponLoadout::FireClass(aim, class, trigger, target,
    // offset, rateScale, locked): every group of the class fires (an
    // overheated mech's barrels do not); whether any shot.
    bool fireClass(const Vec3* aim, std::int32_t fireClass, std::uint32_t trigger, engine::MoeEntity* target,
                   const Vec3* offset, float rateScale, bool locked);
    // MA 0x000c66a0 MAWeaponLoadout::SetClassEffects(class, trigger, pressed,
    // rateScale): every group of the class fires without an aim (the
    // mech's heat is only asked while not pressed).
    bool setClassEffects(std::int32_t fireClass, std::uint32_t trigger, bool pressed, float rateScale);
    // MA 0x000c6810 MAWeaponLoadout::FireSalvo(targets, class, trigger,
    // rateScale, storeAim): the class's active barrels shared out over the
    // target list's current records (each barrel aimed at its record's
    // entity or point; with storeAim the aim goes into the record, else the
    // record's stored aim is used); without records the class effects.
    bool fireSalvo(TargetList* targets, std::int32_t fireClass, std::uint32_t trigger, float rateScale,
                   bool storeAim);
    // MA 0x000c5060 (unnamed; OpenMA: FireGroupEffect): MAWpnGrp::FireEffectOnly
    // of the group (the loadout itself unused).
    static bool fireGroupEffect(engine::MoeEntity* group, bool overheated, std::uint32_t trigger,
                                float rateScale);
    // MA 0x000c5080 (unnamed): a traversal callback; an MABarrel loses its
    // charge effects. Always answers true.
    static bool removeChargeEffectsCB(engine::MoeEntity& entity);

    // The flag 0x00384970: while set every update refreshes the groups.
    // Nothing in retail sets it; App::EndSessionFlags (MA 0x00011000) clears it.
    static bool refreshAll();
    static void setRefreshAll(bool on);

    engine::MoeEntity* cursor() const { return m_cursor; }
    void setLevel(std::int32_t fireClass, std::int32_t level);
    bool refreshed() const { return m_refreshed; }

private:
    // The class's current level, as the groups compare it (OpenMA: -1 outside
    // 0-5, which no group has; the original reads past the array).
    std::int32_t levelOf(std::int32_t fireClass) const;
    bool matches(const engine::MoeEntity* group, std::int32_t fireClass) const;
    // The barrel of the first group of the class; null without one.
    MABarrel* firstBarrel(std::int32_t fireClass) const;

    engine::MoeEntity* m_cursor = nullptr;            // +0x98
    std::array<std::int32_t, kClassCount> m_levels{}; // +0x9c the current level per fire class
    bool m_refreshed = false;                         // +0xb4 the first update's refresh done
};

// The entity as an MAWeaponLoadout: null when it is none.
MAWeaponLoadout* asWeaponLoadout(engine::MoeEntity* entity);

} // namespace ma::game
