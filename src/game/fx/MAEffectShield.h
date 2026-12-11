#pragma once

// MAEffectShield (MoeClassInfo 0x0034caf0, 0x250 bytes, primary vtable
// 0x00305be0 with 42 slots, observer 0x00305bc8 at +0x98, receiver
// 0x00305bd0 at +0x24, property interface 0x00305bd8 at +0x20; unit G21,
// local/re/maps/fx.md 9.4): the shield effect MAMover::SpawnShield (MA
// 0x00106ac0) spawns around a mover: scaled to its radius, attached to its
// parent, its strength recharging; a hit tells the shield modifier
// (MAModSubObjectShield, unit G23) of its tree where it was hit.
//
// Slots it keeps from MAEffect: 2 MA 0x001378e0 (MACorporal's Validate), 3
// MA 0x0012fb30 (MACorporal::IsValidParent's copy), 10 MA 0x0012fb20
// (MAEffect's OnRemove's copy), the receiver's slot 0 MA 0x0012fbb0
// (MACorporal's OnMessage's copy). The observer's slot 0 MA 0x00130330 is the
// thunk to the deleting destructor. Slots 16-18 (MA 0x00130230, 0x00130410,
// 0x00130460) are the editor's.

#include "game/fx/MAEffect.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAEffectShield : public MAEffect {
public:
    // MA 0x00130180 MAEffectShield::MAEffectShield: radius 1, strength and
    // its maximum 0.5, the hit cost and the recharge rate 0.09.
    MAEffectShield();
    // MA 0x00130340 MAEffectShield::Create (0x250 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x001303f0 (scalar deleting), MA 0x001301e0 (the
    // destructor: the vtables reset, then MAEffect's).
    ~MAEffectShield() override;
    // slot 4 (+0x10) MA 0x00130290: "Shield Effect".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x001304a0 MAEffectShield::Update
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x00130210 (unnamed; OpenMA:
    // MAEffectShield::Activate): MAEffect's, then collidable (slot 5).
    bool activate() override;
    // slot 14 (+0x38) MA 0x001302a0 (unnamed; OpenMA:
    // MAEffectShield::CopyFrom): see the definition, then MAEffect's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00130170 MAEffectShield::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 39 (+0x9c) MA 0x00130530 MAEffectShield::ApplyDamage
    void applyDamage(const engine::MoeMsg& msg, bool wasAlive, bool isAlive) override;

    // --- property interface (+0x20, vtable 0x00305bd8) -----------------------
    // slot 0 MA 0x001305d0 MAEffectShield::SaveProperties: Radius (float),
    // then MAEffect's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x001306b0 MAEffectShield::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x001302e0 MAEffectShield::NotifyShieldModifier(modifier, direction):
    // the traversal callback of ApplyDamage. An MAModSubObjectShield gets the
    // hit direction (MA 0x00145de0), ripple frequency 30 and amplitude 5,
    // and ends the walk; any other entity lets it go on.
    static bool notifyShieldModifier(engine::MoeEntity& modifier, const Vec3* direction);

    float radius() const { return m_radius; }
    // +0x230 as MAMover::SpawnShield sets it (the mover's ShieldRadius).
    void setRadius(float radius) { m_radius = radius; }
    float maxStrength() const { return m_maxStrength; }
    // +0x238 and +0x23c as the shield modifier (unit G23) reads and writes
    // them: the strength its shader draws, the cost of a hit.
    float strength() const { return m_strength; }
    void setStrength(float strength) { m_strength = strength; }
    float hitCost() const { return m_hitCost; }
    float rechargeRate() const { return m_rechargeRate; }

protected:
    float m_radius = 1.0f;        // +0x230 Radius
    float m_maxStrength = 0.5f;   // +0x234
    float m_strength = 0.5f;      // +0x238
    float m_hitCost = 0.09f;      // +0x23c
    float m_rechargeRate = 0.09f; // +0x240 (per second)
    // +0x244..+0x24f: not written by the constructor; no reader found.
};

} // namespace ma::game
