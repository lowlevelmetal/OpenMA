#pragma once

// MAPowerupDrop (MoeClassInfo 0x0034da90, 0xa0 bytes, primary vtable
// 0x00311658 with 24 slots, receiver 0x00311644 at +0x24, property interface
// 0x0031164c at +0x20; unit G21, local/re/maps/mech.md 8): the power-ups a
// corporal leaves when it is destroyed (MACorporal::OnDestroyedMessage, MA
// 0x000e7310, and MACorporal's power-up spawn MA 0x000e84c0), or a crate
// generator respawns: NumPowerups of the PowerupDrop template, laid out in
// a cross around the spot.
//
// Slots it keeps from MAEntity: 2 MA 0x00133f70 (a forward to MAEntity's
// Validate), 7 MA 0x00124720 (MAEntity's Update), 9 MA 0x00122280
// (MAEntity::Activate), 10 MA 0x00124670 (nothing), the receiver's slot 0 MA
// 0x00126890 (MoeEntity's HandleMessage). Slots 16-18 (MA 0x001888d0,
// 0x00188a10, 0x00188a80) are the editor's.

#include "core/Math.h"
#include "game/entity/MAEntity.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAPowerupDrop : public MAEntity {
public:
    // The spacing of the cross of several power-ups (0x40a00000).
    static constexpr float kSpacing = 5.0f;

    // MA 0x00188db0 MAPowerupDrop::Create's inline constructor: MAEntity's,
    // MoeEntity's flag 0x8, no template, one power-up, children not updated
    // (+0x35).
    MAPowerupDrop();
    // MA 0x00188db0 MAPowerupDrop::Create (0xa0 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x00311658 --------------------------------------------
    // slot 1 (+0x04) MA 0x001889f0 (scalar deleting), MA 0x00188870 (the
    // destructor: the vtables reset, then MAEntity's MA 0x00103280).
    ~MAPowerupDrop() override;
    // slot 3 (+0x0c) MA 0x00188890 (unnamed; OpenMA:
    // MAPowerupDrop::IsValidParent): an MACorporal or an MACrateGenerator.
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x00188960: "Powerup Drop".
    const char* typeName() const override;
    // slot 11 (+0x2c) MA 0x00188970 (unnamed; OpenMA: MAPowerupDrop::Preload):
    // the template spawned without activation, pre-activated and destroyed
    // at once (its resources loaded); true.
    bool preActivate() override;
    // slot 14 (+0x38) MA 0x001889b0 (unnamed; OpenMA: MAPowerupDrop::CopyFrom):
    // the template (not the count), then MAEntity's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00188860 MAPowerupDrop::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- property interface (+0x20, vtable 0x0031164c) -----------------------
    // slot 0 MA 0x00188ea0 MAPowerupDrop::SaveAttributes: PowerupDrop and
    // NumPowerups (uint32), then MAEntity's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x00189020 MAPowerupDrop::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x00188ae0 MAPowerupDrop::SpawnPowerups(count, &spawned, at, local,
    // keyBase, limit): see the definition. `spawned` numbers the power-ups
    // of all the drops of one owner (the cross's place) and counts on.
    void spawnPowerups(std::int32_t count, std::int32_t* spawned, const Vec3& at, bool local,
                       std::uint32_t keyBase, bool limit);

    std::uint32_t powerupTemplate() const { return m_powerupTemplate; }
    void setPowerupTemplate(std::uint32_t uid) { m_powerupTemplate = uid; }
    // +0x9c, which MACorporal's destruction sums over its drops.
    std::uint32_t numPowerups() const { return m_numPowerups; }
    void setNumPowerups(std::uint32_t n) { m_numPowerups = n; }

protected:
    std::uint32_t m_powerupTemplate = 0; // +0x98 PowerupDrop (a template UID)
    std::uint32_t m_numPowerups = 1;     // +0x9c NumPowerups
};

// The entity as an MAPowerupDrop: null when it is none.
MAPowerupDrop* asPowerupDrop(engine::MoeEntity* entity);

} // namespace ma::game
