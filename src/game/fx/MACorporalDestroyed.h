#pragma once

// MACorporalDestroyed, a wreck, a limb or a piece of debris (MoeClassInfo
// 0x0034d8cc, 0x19c bytes, primary vtable 0x00310060 with 42 slots, observer
// 0x00310048 at +0x98, receiver 0x00310050 at +0x24, property interface
// 0x00310058 at +0x20; unit G21, local/re/maps/subobj.md 6.6, gameobj.md 8):
// what a destroyed corporal is replaced by (MACorporal::SwapToDestroyed).
// It lies 13 seconds and is removed; debris with a DamageTimer is collidable
// and damages what it touches (DamageAmount per second, MACorporal::PreDamage)
// until then. A registered wreck fades out over a second first, and at most
// 30 are kept (EnforceWreckLimit, every frame from Game::PostUpdate).
//
// Slots it keeps from MACorporal: 2 MA 0x0017ad30 (a forward to
// MACorporal::Validate, ported in game/entity/MACorporal.cpp), 3 MA
// 0x00126cd0 (MACorporal::IsValidParent's copy), 10 MA 0x00126ca0 (a forward
// to MACorporal's OnRemove), 11 MA 0x000fd3a0 (a copy of MACorporal::Preload),
// the receiver's slot 0 MA 0x00130940 (MACorporal's OnMessage's copy). The
// observer's slot 0 MA 0x0017ae00 is the thunk to the deleting destructor.
// Slots 16-18 (MA 0x0017ad60, 0x0017af70, 0x0017afe0) are the editor's.

#include "game/entity/MACorporal.h"

#include <cstdint>
#include <deque>
#include <memory>

namespace ma::game {

class MACorporalDestroyed : public MACorporal {
public:
    // The wreck's life (MA 0x0034d8f4 and 0x0034d8f8, both 13 s), its fade
    // (MA 0x0034d8fc, 1 s) and the most wrecks kept (MA 0x0034d900, 30): the
    // class descriptor's statics.
    static constexpr float kLifeTime = 13.0f;
    static constexpr float kRegisteredLifeTime = 13.0f;
    static constexpr float kFadeTime = 1.0f;
    static constexpr std::int32_t kWreckLimit = 30;

    // MA 0x0017aca0 MACorporalDestroyed::MACorporalDestroyed: MACorporal's,
    // the times and the registered flag 0, corporal flag 0x4 cleared,
    // indestructible.
    MACorporalDestroyed();
    // MA 0x0017ae10 MACorporalDestroyed::Create (0x19c bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x0017aec0 (scalar deleting), MA 0x0017ad00 (the
    // destructor: the vtables reset, then MACorporal's MA 0x000eb4c0).
    ~MACorporalDestroyed() override;
    // slot 4 (+0x10) MA 0x0017ad50: "Generic 3D Object (Destroyed)".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x0017b0f0 MACorporalDestroyed::Update
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x0017aee0 MACorporalDestroyed::Activate
    bool activate() override;
    // slot 14 (+0x38) MA 0x0017add0 (unnamed; OpenMA:
    // MACorporalDestroyed::CopyFrom): DamageTimer and DamageAmount, then
    // MACorporal's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0017ac90 MACorporalDestroyed::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- property interface (+0x20, vtable 0x00310058) -----------------------
    // slot 0 MA 0x0017b360 MACorporalDestroyed::SaveProperties: DamageTimer
    // and DamageAmount (float), then MACorporal's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x0017b4e0 MACorporalDestroyed::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- non-virtual -------------------------------------------------------------
    // MA 0x0017b040 MACorporalDestroyed::UpdateFade: the node's alpha
    // (expiry - game time) / 1 s, in [0, 1], with the alpha blend.
    void updateFade();
    // MA 0x0017b300 MACorporalDestroyed::RegisterWreck: registered, expiry the
    // game time + 13 s, the UID appended to the wrecks (MACorporal's
    // SwapToDestroyed, MA 0x000e8de0 and 0x000e8f10).
    void registerWreck();
    // MA 0x0017b1c0 MACorporalDestroyed::EnforceWreckLimit: while more than
    // 30 UIDs are queued, the oldest that is still a wreck starts its fade
    // (unless fading); see the definition for the exact loop.
    static void enforceWreckLimit();
    // The wrecks' UIDs (the deque 0x00389290, constructed by MA 0x00236490
    // StaticInit_Object_389290, slot 285), oldest first.
    static std::deque<std::uint32_t>& wrecks();
    // The slot-285 static initialiser: the deque constructed empty again.
    static void constructWrecks();

    float expiry() const { return m_expiry; }
    float damageTimer() const { return m_damageTimer; }
    // +0x190: the damage per second MACorporal::PreDamage and the 'Mech
    // armour take from a wreck sender.
    float damageAmount() const { return m_damageAmount; }
    bool registered() const { return m_registered; }
    bool fading() const { return m_fading; }

protected:
    float m_expiry = 0.0f;       // +0x188 game time of the removal (or of the fade's end)
    float m_damageTimer = 0.0f;  // +0x18c DamageTimer (seconds; Activate makes it the end time)
    float m_damageAmount = 0.0f; // +0x190 DamageAmount (per second)
    bool m_registered = false;   // +0x194 a registered wreck
    // +0x195: fading. The constructor (MA 0x0017aca0) does not set it.
    // inferred: false at construction (nothing in the original clears it
    // before Update reads it).
    bool m_fading = false;
};

} // namespace ma::game
