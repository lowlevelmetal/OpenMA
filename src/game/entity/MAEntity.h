#pragma once

// MAEntity, the base of the game's entities (MoeClassInfo 0x0034c47c, 0x98
// bytes, primary vtable 0x002ffb70 with 24 slots, property interface
// 0x002ffb68 at +0x20, message receiver 0x002ffb60 at +0x24; unit G04,
// local/re/maps/mech.md 1, vtables.md 5.2, objects.md 4.4): hit points, the
// nation, indestructibility and the shadow settings every game entity
// carries, and the damage rule (slot 23) 65 classes share.
//
// Slots it keeps from MoeEntity: 0, 4-6, 8, 12, 13, 15, 19; slot 3 is MA
// 0x00070d30 and slot 10 MA 0x00070d20 (ICF copies of MoeEntity's "true"
// and no-op), the receiver's slot 0 MA 0x00127bf0 (a thunk to MoeEntity's
// HandleMessage, owned by unit G43). Slots 16-18 (MA 0x00103530
// DeclareAttributes, 0x00103720 SetAttribute, 0x00103870 GetAttribute) are
// the editor's and not ported.

#include "engine/moe/MoeEntity.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::game {

// The entity flags word (MoeEntity +0x04) as the MA classes use it.
namespace ma_flag {
// Cleared by MAEntity's constructor, set by MACorporal's and MADummyObj's
// (meaning not known; MACorporal's also sets MoeEntity's flag 0x8).
inline constexpr std::uint32_t Flag400 = 0x400;
// Set by MoeEntity's constructor, cleared by MACorporal's and MADummyObj's:
// MAEntity::TakeDamage ignores an entity that has it.
inline constexpr std::uint32_t NoDamage = engine::moe_flag::Flag100;
} // namespace ma_flag

class MAEntity : public engine::MoeEntity {
public:
    // MA 0x00103400 MAEntity::MAEntity
    MAEntity();
    // MA 0x00103a30 MAEntity::Create (0x98 bytes from the "Moe\MoeEntity"
    // heap in the original).
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x002ffb70 --------------------------------------------
    // slot 1 (+0x04) MA 0x00103470 MAEntity::`scalar deleting dtor', 0x00103280
    // MAEntity::~MAEntity.
    ~MAEntity() override;
    // slot 2 (+0x08) MA 0x00103f50 (unnamed; OpenMA: MAEntity::Validate):
    // MoeEntity's template check, then a negative MAMaxHitPoints fails with
    // "Max Hit points is zero or contains a negative value" (after "... "
    // when the error already says something).
    bool validate(void* context, std::string& error) override;
    // slot 7 (+0x1c) MA 0x00103310 MAEntity::Update: MoeEntity's (a no-op),
    // then slot 21.
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x00103500 MAEntity::Activate: the set members
    // resolved (MoeEntity's), then the hit percentage.
    bool activate() override;
    // slot 14 (+0x38) MA 0x00103380 (unnamed; OpenMA: MAEntity::CopyFrom):
    // hit points, maximum and percentage, Indestructible and the shadow
    // settings; the nation only without keepIdentity; then MoeEntity's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00103270 MAEntity::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00071750 (an ICF "return true" with one
    // argument): the model sync MAEntity::Update calls each frame (MACorporal
    // MA 0x000e8ac0 SyncModelToBody, MAMech MA 0x000ef960).
    virtual bool syncModelToBody(std::uint32_t dtMs);
    // slot 22 (+0x58) MA 0x00011b30 (no-op with one argument); only
    // MAEnvironment overrides it (MA 0x000d4ca0). No caller found.
    virtual void slot22(std::uint32_t /*unused*/) {}
    // slot 23 (+0x5c) MA 0x00103960 MAEntity::TakeDamage(amount, source):
    // nothing for an entity with flag 0x100, nor for an indestructible one;
    // in a network game only where the game's network object is the
    // authority (World +0x48 slot 1, MA 0x000c7260). The hit points lose
    // `amount`, kept within [0, maximum], the percentage follows, and a
    // network game reports the new hit points (MA 0x000c7350). Answers
    // whether the hit points are 0.
    virtual bool takeDamage(std::int32_t amount, engine::MoeEntity* source);

    // --- property interface (+0x20, vtable 0x002ffb68) -----------------------
    // slot 0 MA 0x00103ae0 MAEntity::SaveProperties
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x00103ff0 (named MAWeaponLoadout::LoadProperties; it is
    // MAEntity's, see the G04 parity record): MACurHitPoints, MAMaxHitPoints
    // and Nation (int32, the current values by default), Indestructible
    // (int32, 0 by default), ShadowCasterType, ShadowReceiverType (int32)
    // and ShadowDiffuseFactor (float), the current values by default.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- non-virtual -------------------------------------------------------------
    // MA 0x00103330 (unnamed; OpenMA: MAEntity::UpdateHitPercent):
    // percentage = hit points * 100 / maximum.
    void updateHitPercent();
    // MA 0x00104cb0 MAEntity::ActivateCB: a traversal callback that activates
    // the entity (slot 9) and, when that succeeds, enables its execution
    // (slot 0). Always answers true.
    static bool activateCB(engine::MoeEntity& entity);
    // MA 0x0011d320 MAEntity::FindEnvironmentUID: the UID of the first child
    // of the library's root that is kind of MAEnvironment; 0 without a
    // library, a root or such a child.
    std::uint32_t findEnvironmentUid() const;

    std::int32_t shadowCasterType() const { return m_shadowCasterType; }
    std::int32_t shadowReceiverType() const { return m_shadowReceiverType; }
    float shadowDiffuseFactor() const { return m_shadowDiffuseFactor; }
    std::int32_t maxHitPoints() const { return m_maxHitPoints; }
    void setMaxHitPoints(std::int32_t v) { m_maxHitPoints = v; }
    std::int32_t hitPoints() const { return m_hitPoints; }
    void setHitPoints(std::int32_t v) { m_hitPoints = v; }
    std::int32_t hitPercent() const { return m_hitPercent; }
    std::int32_t nation() const { return m_nation; }
    void setNation(std::int32_t v) { m_nation = v; }
    bool indestructible() const { return m_indestructible; }
    void setIndestructible(bool v) { m_indestructible = v; }
    std::uint8_t byte80() const { return m_byte80; }
    // +0x81: MAMech::PostDamage (MA 0x000f2a90, unit G05) crushes only a
    // corporal whose +0x81 is 0.
    std::uint8_t byte81() const { return m_byte81; }

protected:
    std::int32_t m_shadowCasterType = 0;   // +0x74 ShadowCasterType
    std::int32_t m_shadowReceiverType = 0; // +0x78 ShadowReceiverType
    float m_shadowDiffuseFactor = 1.0f;    // +0x7c ShadowDiffuseFactor
    // +0x80: 0 here, 1 for MACorporal and MADummyObj (meaning not known; no
    // reader found in this unit).
    std::uint8_t m_byte80 = 0;
    std::uint8_t m_byte81 = 0;       // +0x81 (0; no reader found)
    std::int32_t m_maxHitPoints = 1; // +0x84 MAMaxHitPoints
    std::int32_t m_hitPoints = 1;    // +0x88 MACurHitPoints
    std::int32_t m_hitPercent = 100; // +0x8c
    std::int32_t m_nation = 0;       // +0x90 Nation
    bool m_indestructible = false;   // +0x94 Indestructible
};

// MA 0x00103350 (unnamed; OpenMA: ShadowModeOf): a shadow type's scene shadow
// mode: 0 -> 1, 1 -> 2, 2 -> 3, anything else 0 (MACorporal's shadow type,
// MAEnvironment's EnvironmentMaxShadowType).
std::int32_t shadowModeOf(std::int32_t type);

// The percentage MAEntity keeps: value * 100 / maximum in 32-bit integers
// (MA 0x00103330 and its inline copies). OpenMA: a maximum of 0, a division
// by zero in the original, gives 0.
std::int32_t hitPercentOf(std::int32_t value, std::int32_t maximum);

// The entity as an MAEntity: null when it is none (OpenMA: a stand-in of a
// subclass not ported yet is a plain MoeEntity, and is none).
MAEntity* asMAEntity(engine::MoeEntity* entity);

} // namespace ma::game
