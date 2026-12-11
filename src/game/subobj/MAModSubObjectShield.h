#pragma once

// MAModSubObjectShield (MoeClassInfo 0x0034ce84, 0x108 bytes, vtables
// 0x003081e8, 0x003081dc at +0x20, 0x003081d4 at +0x24, the node listener
// 0x003081cc at +0xc4; local/re/maps/fx.md 9.4, subobj.md 5.7): binds a
// ShieldShader to the meshes of its node (the bubble of an MAEffectShield,
// the 'Mech's defensive shield) and drives it: the UVs scroll at Uspeed and
// Vspeed, faster (2) for a moment after a hit, a ripple from the hit's
// direction fades at 10 per second, and the shader's strength follows the
// shield entity's.

#include "core/Math.h"
#include "game/subobj/MAModSubObject.h"

#include <array>
#include <cstdint>
#include <memory>

namespace ma::game {

class ShieldShader;

class MAModSubObjectShield : public MAModSubObject {
public:
    // The ripple's fade per second (0x002e8548) and the scroll speed a hit
    // gives (0x40000000).
    static constexpr float kRippleFade = 10.0f;
    static constexpr float kHitSpeed = 2.0f;

    // MA 0x00145b60 MAModSubObjectShield::MAModSubObjectShield:
    // MAModSubObject's; no shader, not bound, no rebind pending, no ripple,
    // the material's colour kept (Unlit), speeds 1.
    MAModSubObjectShield();
    // MA 0x00145e50 MAModSubObjectShield::Create (0x108 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00145bd0 (scalar deleting), MA 0x00145a30 (the destructor:
    // the shader released, slot 3); the listener's slot 0 MA 0x00145b50.
    ~MAModSubObjectShield() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (inherited).
    // slot 4 (+0x10) MA 0x00145b30 (unnamed): "MAModSubObjectShield".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x00145bf0 MAModSubObjectShield::Start: the parent's;
    // a new ShieldShader (0x44 bytes of the vertex-shader heap) held (slot
    // 2) and a rebind pending.
    bool activate() override;
    // slot 10: MA 0x001440e0 (inherited). slot 11: MA 0x001433e0 (true).
    // slot 14 (+0x38) MA 0x00145ac0 (unnamed): unless keepIdentity, a
    // modifier with a shader takes src's (one more reference); then (whatever
    // keepIdentity says) the speeds and Unlit; then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00145a20 MAModSubObjectShield::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00145b40 (unnamed): "Shield Effect (VS) - Node".
    const char* targetLabel() const override;
    // slot 22 (+0x58) MA 0x00145ab0 (unnamed): "Distorts geometery UV's and
    // color to create a cool shield effect."
    const char* helpText() const override;
    // slot 23 (+0x5c) MA 0x00146100 MAModSubObjectShield::Update: inside the
    // time window, with a node: the shader bound to its meshes the first
    // time (MA 0x00145f00) and again after a rebind (the speeds reset to
    // Uspeed and Vspeed); the ripple's amplitude fades by frameDt * 10 (not
    // below 0); the shader gets the colour (MA 0x00194030), the ripple (MA
    // 0x00193e80) and the strength; each speed above its base drops by
    // frameDt (not below 0) and goes to the shader; outside the editor the
    // strength is the target's (the MAEffectShield's +0x238) for the next
    // frame. True.
    bool isActiveNow() override;
    // +0x24 slot 0: MA 0x0015f970 (inherited).

    // +0x20 slot 0: MA 0x001462e0 MAModSubObjectShield::SaveProperties
    // (Uspeed, Vspeed float; Unlit uint32), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00146500 MAModSubObjectShield::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x00145de0 (unnamed; OpenMA: OnHit, called by MAEffectShield's MA
    // 0x001302e0, unit G21): the shader takes the hit's direction, the
    // speeds become 2, and outside the editor the target's strength loses
    // its hit cost (+0x23c; not below 0).
    void onHit(const Vec3& direction);
    // The ripple MAEffectShield's MA 0x001302e0 gives with a hit (+0xfc,
    // +0x100).
    void setRipple(float frequency, float amplitude) {
        m_rippleFrequency = frequency;
        m_rippleAmplitude = amplitude;
    }

    ShieldShader* shader() const { return m_shader; }
    const std::array<std::uint8_t, 4>& colour() const { return m_colour; }
    bool bound() const { return m_bound; }
    bool rebindPending() const { return m_rebindPending; }
    bool unlit() const { return m_unlit; }
    float uSpeed() const { return m_uSpeed; }
    float vSpeed() const { return m_vSpeed; }
    float currentUSpeed() const { return m_currentUSpeed; }
    float currentVSpeed() const { return m_currentVSpeed; }
    float rippleFrequency() const { return m_rippleFrequency; }
    float rippleAmplitude() const { return m_rippleAmplitude; }
    float strength() const { return m_strength; }

protected:
    std::array<std::uint8_t, 4> m_colour{}; // +0xe0 (MA 0x00145f00's output; not set by the constructor)
    ShieldShader* m_shader = nullptr;       // +0xe4 (a reference)
    bool m_bound = false;                   // +0xe8
    bool m_rebindPending = false;           // +0xe9
    bool m_unlit = true;                    // +0xea (key Unlit: the material's colour as it is)
    float m_uSpeed = 1.0f;                  // +0xec (key Uspeed)
    float m_vSpeed = 1.0f;                  // +0xf0 (key Vspeed)
    float m_currentUSpeed = 0.0f;           // +0xf4 (not set by the constructor)
    float m_currentVSpeed = 0.0f;           // +0xf8 (not set by the constructor)
    float m_rippleFrequency = 0.0f;         // +0xfc
    float m_rippleAmplitude = 0.0f;         // +0x100
    float m_strength = 0.0f;                // +0x104 (not set by the constructor)
};

} // namespace ma::game
