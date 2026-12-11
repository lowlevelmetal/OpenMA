#pragma once

// MAPowerUp, a power-up crate (MoeClassInfo 0x0034bd00, 0x1d4 bytes, primary
// vtable 0x002fa200 with 42 slots, observer 0x002fa1e4 at +0x98, receiver
// 0x002fa1ec at +0x24, property interface 0x002fa1f4 at +0x20; unit G21,
// local/re/maps/mech.md 8, gameobj.md 8): what a vehicle that touches it
// collects (the mech's pickup check, MA 0x000f2a90, unit G05): armour scaled
// by difficulty, an ammunition refill, weapon upgrades, cloaking, a sound, a
// HUD icon on the collector's player. Spawned power-ups count towards a limit
// of 50 (EnforceActiveLimit, every frame from Game::PostUpdate); in a network
// game they expire after 60 seconds; either way they fade out over a second.
//
// The HUD icons are a table shared by all power-ups (the vector 0x00387c40):
// Preload loads the icon's texture and enters it; the HUD's power-up icon
// (MAComponentPowerupIcon, unit G34) takes them by index.
//
// Slots it keeps from MACorporal: 3 MA 0x00126cd0 (MACorporal::IsValidParent's
// copy), 9 MA 0x000cec60 (a forward to MACorporal::Activate), 10 MA
// 0x00126ca0 (a forward to MACorporal's OnRemove), the receiver's slot 0 MA
// 0x00130940 (MACorporal's OnMessage's copy). The observer's slot 0 MA
// 0x000cfb80 is the thunk to the deleting destructor. Slots 16-18 (MA
// 0x000cec70 DeclareAttributes, 0x000cff10 SetAttribute, 0x000cf040
// GetAttribute) are the editor's.

#include "game/entity/MACorporal.h"

#include <array>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

namespace ma::engine {
class mgTexture;
} // namespace ma::engine

namespace ma::game {

class MAPowerUp : public MACorporal {
public:
    // The network expiry (MA 0x0034bd28, 60 s), the fade (MA 0x0034bd2c, 1 s)
    // and the most power-ups kept (MA 0x0034bd30, 50): the class
    // descriptor's statics.
    static constexpr float kNetworkLifeTime = 60.0f;
    static constexpr float kFadeTime = 1.0f;
    static constexpr std::int32_t kActiveLimit = 50;
    // The weapon groups the upgrades go to (PowerupWeaponFireClass0..5).
    static constexpr int kWeaponClasses = 6;

    // MA 0x000cfa50 MAPowerUp::MAPowerUp: MACorporal's; nothing granted, no
    // HUD icon (-1); MoeEntity's flag 0x8; collidable (MoeEntity's, then the
    // node's both bits); shadows (0x8000) and 0x4000 cleared.
    MAPowerUp();
    // MA 0x000cfc40 MAPowerUp::Create (0x1d4 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x002fa200 --------------------------------------------
    // slot 1 (+0x04) MA 0x000cfcf0 (scalar deleting), MA 0x000cfb90 (the
    // destructor: the strings, then MACorporal's MA 0x000eb4c0).
    ~MAPowerUp() override;
    // slot 2 (+0x08) MA 0x000cfe50 (unnamed; OpenMA: MAPowerUp::Validate)
    bool validate(void* context, std::string& error) override;
    // slot 4 (+0x10) MA 0x000cede0: "Powerup Crate".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x000cf4e0 (unnamed; OpenMA: MAPowerUp::Update)
    void update(std::uint32_t dtMs) override;
    // slot 11 (+0x2c) MA 0x000cfdd0 (unnamed; OpenMA: MAPowerUp::Preload)
    bool preActivate() override;
    // slot 14 (+0x38) MA 0x000d0160 (unnamed; OpenMA: MAPowerUp::CopyFrom):
    // the armour, the refill, the six upgrades, the sound and the HUD icon's
    // name, then MACorporal's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x000cec50 MAPowerUp::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- property interface (+0x20, vtable 0x002fa1f4) -----------------------
    // slot 0 MA 0x000d0230 MAPowerUp::SaveProperties
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x000d0890 MAPowerUp::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- non-virtual -------------------------------------------------------------
    // MA 0x000cedf0 (unnamed; OpenMA: MAPowerUp::IsUseful(collector)): whether
    // collecting it would change anything for `collector` (the mech's pickup
    // check asks; a mech whose location 0 is destroyed takes nothing).
    bool isUseful(engine::MoeEntity* collector);
    // MA 0x000cf3b0 (unnamed; OpenMA: MAPowerUp::Collect(collector)): once:
    // the sound, the destruction effect (slot 32), the armour, the refill,
    // the upgrades, the cloak and the HUD icon.
    void collect(engine::MoeEntity* collector);
    // MA 0x000cf1e0 MAPowerUp::ApplyArmor(collector)
    void applyArmor(engine::MoeEntity* collector);
    // MA 0x000cef20 (unnamed; OpenMA: ApplyWeaponUpgrades): each group gets
    // its upgrade count of MACorporal::SelectWeaponGroupFor (MA 0x000e9260).
    void applyWeaponUpgrades(engine::MoeEntity* collector);
    // MA 0x000ceee0 (unnamed; OpenMA: ApplyCloak): with EnableCloaking, a
    // mover collector gets defense type 2 (the cloak) and its defense on
    // (slot 43 (1, 0)).
    void applyCloak(engine::MoeEntity* collector);
    // MA 0x000cf320 (unnamed; OpenMA: StartHudTimer): a collector under an
    // MAPlayer starts the player's power-up timer with the HUD icon's index,
    // when there is an icon.
    void startHudTimer(engine::MoeEntity* collector);
    // MA 0x000cef60 (unnamed; OpenMA: StartExpiry): timed, 60 s left.
    void startExpiry();
    // MA 0x000cf430 (unnamed; OpenMA: UpdateFade): the node's alpha the time
    // left / 1 s, in [0, 1].
    void updateFade();
    // MA 0x000cfd90 (unnamed; OpenMA: PushActive): the UID appended to the
    // active power-ups.
    void pushActive();
    // MA 0x000cf360 (unnamed; OpenMA: FindHudIcon(texture)): whether the
    // texture is in the table; its index becomes this power-up's.
    bool findHudIcon(engine::mgTexture* texture);
    // MA 0x000cfd10 (unnamed; OpenMA: RegisterHudIcon(texture)): a texture
    // not in the table is appended (a reference added, slot 9) and its index
    // becomes this power-up's. False for none.
    bool registerHudIcon(engine::mgTexture* texture);

    // MA 0x000cf780 MAPowerUp::EnforceActiveLimit: while more than 50 UIDs are
    // queued, the oldest that is still a power-up starts its fade; see the
    // definition for the exact loop.
    static void enforceActiveLimit();
    // MA 0x000cf000 (unnamed; OpenMA: HudIconTexture(index)): the table's
    // texture with a reference added (slot 9); null outside the table.
    static engine::mgTexture* hudIconTexture(std::int32_t index);
    // MA 0x000cf630 (unnamed; OpenMA: ReleaseHudIcons): every texture
    // released (slot 10) and the table emptied (App::Shutdown).
    static void releaseHudIcons();
    // The HUD icon table (0x00387c40, constructed by MA 0x002352c0
    // StaticInit_Object_387c40, slot 143) and the active power-ups' UIDs (the
    // deque 0x00387c4c, MA 0x002352e0 StaticInit_Object_387c4c, slot 144,
    // with the deque constructor MA 0x000cfc10), oldest first.
    static std::vector<engine::mgTexture*>& hudIcons();
    static std::deque<std::uint32_t>& active();
    // The slot-143 and slot-144 static initialisers: both constructed empty
    // again.
    static void constructHudIcons();
    static void constructActive();

    const std::string& sound() const { return m_sound; }
    std::int32_t armor() const { return m_armor; }
    std::int32_t weaponUpgrade(int i) const { return m_weaponUpgrades[static_cast<std::size_t>(i)]; }
    bool refillAmmo() const { return m_refillAmmo; }
    bool cloaking() const { return m_cloaking; }
    float cloakingDuration() const { return m_cloakingDuration; }
    bool collected() const { return m_collected; }
    bool timed() const { return m_timed; }
    float timer() const { return m_timer; }
    bool expiring() const { return m_expiring; }
    const std::string& hudIcon() const { return m_hudIcon; }
    std::int32_t hudIconIndex() const { return m_hudIconIndex; }

protected:
    std::string m_sound;                                         // +0x188 PowerupSound
    std::int32_t m_armor = 0;                                    // +0x194 PowerupArmor (negative: all)
    std::array<std::int32_t, kWeaponClasses> m_weaponUpgrades{}; // +0x198 PowerupWeaponFireClass0..5
    bool m_refillAmmo = false;                                   // +0x1b0 RefillAllAmmo
    bool m_cloaking = false;                                     // +0x1b1 EnableCloaking
    float m_cloakingDuration = 0.0f;                             // +0x1b4 CloakingDuration (no reader found)
    bool m_collected = false;                                    // +0x1b8
    bool m_timed = false;                                        // +0x1b9 the network expiry runs
    float m_timer = 0.0f;                                        // +0x1bc time left (expiry, then fade)
    bool m_expiring = false;                                     // +0x1c0 fading out
    std::string m_hudIcon;                                       // +0x1c4 HUDIconImage
    std::int32_t m_hudIconIndex = -1;                            // +0x1d0 its index in the table
};

// The entity as an MAPowerUp: null when it is none.
MAPowerUp* asPowerUp(engine::MoeEntity* entity);

} // namespace ma::game
