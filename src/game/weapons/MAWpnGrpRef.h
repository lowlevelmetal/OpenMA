#pragma once

// MAWpnGrpRef (MoeClassInfo 0x0034ca50, 0x84 bytes, primary vtable 0x00304778
// with 21 slots, property interface 0x00304770 at +0x20, message receiver
// 0x00304768 at +0x24; unit G43, local/re/maps/mech.md 7.1): a child of a
// weapon loadout template naming one weapon group template, with the bay it
// fires from, its fire class and its upgrade level. When a corporal gets its
// loadout (World::AttachWeaponLoadoutCB, MA 0x000cb070) each reference
// becomes an MAWpnGrp made from its template, given those three values.
//
// Slots it keeps: 0, 5-13, 15, 19 MoeEntity's; the receiver's slot 0 MA
// 0x00127bf0 (a thunk to MoeEntity's HandleMessage MA 0x0006d990, ported
// there) and slot 1 MoeEntity's. Slots 16-18 are the editor's.

#include "engine/moe/MoeEntity.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::game {

class MAWpnGrpRef : public engine::MoeEntity {
public:
    // MA 0x00127c60 (unnamed; OpenMA: MAWpnGrpRef::MAWpnGrpRef): the four
    // fields 0, flag 0x8 set.
    MAWpnGrpRef();
    // MA 0x00127e10 MAWpnGrpRef::Create (0x84 bytes from the "Moe\MoeEntity"
    // heap in the original; the constructor inlined).
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x00304778 -------------------------------------------------
    // slot 1 (+0x04) MA 0x00127ca0 (scalar deleting), MA 0x00127a70 (the
    // destructor: MoeEntity's).
    ~MAWpnGrpRef() override;
    // slot 2 (+0x08) MA 0x00128230 (unnamed; OpenMA: MAWpnGrpRef::Validate)
    bool validate(void* context, std::string& error) override;
    // slot 3 (+0x0c) MA 0x00127f00 (unnamed; OpenMA:
    // MAWpnGrpRef::IsValidParent): a parent of class MAWeaponLoadout.
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x00127a90: "Weapon Group Reference".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x00127c10 (unnamed; OpenMA: MAWpnGrpRef::CopyFrom):
    // the four fields whatever keepIdentity says, then MoeEntity's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00127a60 MAWpnGrpRef::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- property interface (+0x20, vtable 0x00304770) -----------------------------
    // slot 0 MA 0x00127f90 MAWpnGrpRef::SaveProperties: WeaponGroupRef and
    // WeaponBay (uint32), WeaponFireClass and WeaponUpgradeLevel (int32);
    // then MoeEntity's (MA 0x00071750, true).
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x001283a0 MAWpnGrpRef::LoadProperties: the same keys, the
    // current values by default.
    bool loadProperties(const moe::PropertyBag& bag) override;

    std::uint32_t groupTemplate() const { return m_groupTemplate; }
    void setGroupTemplate(std::uint32_t uid) { m_groupTemplate = uid; }
    std::uint32_t weaponBay() const { return m_weaponBay; }
    void setWeaponBay(std::uint32_t bits) { m_weaponBay = bits; }
    std::int32_t fireClass() const { return m_fireClass; }
    void setFireClass(std::int32_t c) { m_fireClass = c; }
    std::int32_t upgradeLevel() const { return m_upgradeLevel; }
    void setUpgradeLevel(std::int32_t level) { m_upgradeLevel = level; }

protected:
    std::uint32_t m_groupTemplate = 0; // +0x74 WeaponGroupRef (an MAWpnGrp template UID)
    std::uint32_t m_weaponBay = 0;     // +0x78 WeaponBay (the bay bits)
    std::int32_t m_fireClass = 0;      // +0x7c WeaponFireClass
    std::int32_t m_upgradeLevel = 0;   // +0x80 WeaponUpgradeLevel
};

// The entity as an MAWpnGrpRef: null when it is none.
MAWpnGrpRef* asWpnGrpRef(engine::MoeEntity* entity);

} // namespace ma::game
