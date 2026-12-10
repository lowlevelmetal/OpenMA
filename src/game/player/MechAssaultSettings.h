#pragma once

// MechAssaultSettings, "Mech Assault Settings" (MoeClassInfo 0x0034d674,
// 0x7c bytes, primary vtable 0x0030e520 with 21 slots, property interface
// 0x0030e514 at +0x20, message receiver 0x0030e50c at +0x24; unit G03): the
// single-player rules the global library holds (MechLives, RespawnSpot,
// ReloadMsn). GameOptions finds it by class name under the global library's
// root, or falls back on a default instance (GameOptions::settingsEntity).
//
// Slots kept: 0, 5, 6, 12, 13, 15, 19 MoeEntity's; 2, 3, 7, 9, 10 and 11
// are MoeEntity's bodies (MA 0x00070e90, 0x00070d30, 0x00127c00,
// 0x00070d10, 0x00070d20, 0x001433e0), the receiver's slot 0 MA 0x00127bf0
// (a thunk to MoeEntity's HandleMessage). Slots 16-18 (MA 0x0016f4e0, a body
// without a Ghidra function the plan lists at 0x0016f4db; 0x0016f5d0,
// 0x0016f660) are the editor's DeclareAttributes, SetAttribute and
// GetAttribute.

#include "engine/moe/MoeEntity.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MechAssaultSettings : public engine::MoeEntity {
public:
    // MA 0x0016f570 (unnamed; the constructor, also inline in MA 0x0016f6e0
    // MechAssaultSettings::Create): MoeEntity's, flags (flags & ~0xa8) |
    // 0x100, three lives, respawn at a spot, no mission reload.
    MechAssaultSettings();
    // MA 0x0016f6e0 MechAssaultSettings::Create (0x7c bytes from
    // "Moe\MoeEntity").
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x0016f5b0 MechAssaultSettings::ScalarDeletingDtor,
    // MA 0x0016f470 (the destructor: MoeEntity's).
    ~MechAssaultSettings() override;
    // slot 4 (+0x10) MA 0x0016f4d0: "Mech Assault Settings".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x0016f490 MechAssaultSettings::CopyFrom: the three
    // settings (whatever keepIdentity says; the IsKindOf test before it is
    // unused), then MoeEntity's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0016f460 MechAssaultSettings::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- property interface (+0x20, vtable 0x0030e514) -----------------------
    // slot 0 MA 0x0016f7d0 MechAssaultSettings::SaveProperties: MechLives,
    // RespawnSpot and ReloadMsn as int32, then the interface's default (MA
    // 0x00071750, true).
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x0016f9e0 MechAssaultSettings::LoadProperties: the same keys,
    // the current values by default.
    bool loadProperties(const moe::PropertyBag& bag) override;

    std::int32_t mechLives() const { return m_mechLives; }
    void setMechLives(std::int32_t lives) { m_mechLives = lives; }
    bool respawnSpot() const { return m_respawnSpot; }
    void setRespawnSpot(bool on) { m_respawnSpot = on; }
    bool reloadMission() const { return m_reloadMission; }
    void setReloadMission(bool on) { m_reloadMission = on; }

private:
    std::int32_t m_mechLives = 3; // +0x74 MechLives
    bool m_respawnSpot = true;    // +0x78 RespawnSpot
    bool m_reloadMission = false; // +0x79 ReloadMsn
};

// The entity as MechAssaultSettings: null when it is none.
MechAssaultSettings* asMechAssaultSettings(engine::MoeEntity* entity);
const MechAssaultSettings* asMechAssaultSettings(const engine::MoeEntity* entity);

} // namespace ma::game
