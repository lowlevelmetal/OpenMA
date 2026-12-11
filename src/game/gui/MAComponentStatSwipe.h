#pragma once

// MAComponentStatSwipe (RuntimeClass, parent MAComponentSprite; vtable
// 0x2f6648, 22 slots, 0xd4 bytes, descriptor 0x34ba58; frontend map 8.2:
// "Sprite Swipe (Stat linked)"): a sprite of which only the part a player
// statistic fills is shown, the source rectangle growing to the right, to
// the left, to the bottom or to the top. The sprite is paused on its first
// frame. No retail form holds it.
//
// Frame rate (PLAN 4.11): the statistic is read and the source rectangle set
// in Update (game frames); Render is the sprite's (drawn frames).

#include "game/gui/MAComponentSprite.h"

#include <cstdint>
#include <memory>

namespace ma::engine {
class MoeEntity;
}

namespace ma::game {

class MAComponentStatSwipe : public MAComponentSprite {
public:
    // "StatType" (the editor's choices).
    static constexpr std::int32_t kArmor = 0;
    static constexpr std::int32_t kJumpJetRecharge = 1;
    static constexpr std::int32_t kHeat = 2;
    static constexpr std::int32_t kChargedWeapon = 3;
    // "SwipeType".
    static constexpr std::int32_t kToTheRight = 0;
    static constexpr std::int32_t kToTheLeft = 1;
    static constexpr std::int32_t kToTheBottom = 2;
    static constexpr std::int32_t kToTheTop = 3;

    // MA 0x000aebf0 MAComponentStatSwipe::ctor (inlined in Create):
    // MAComponentSprite's; player 0, armour, to the right; DBNode flags |=
    // 0x11.
    MAComponentStatSwipe();
    // MA 0x000aea60 MAComponentStatSwipe::dtor, MA 0x000aec30 (deleting).
    ~MAComponentStatSwipe() override;

    // MA 0x000aef00 MAComponentStatSwipe::Create (0xd4 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x0038458c).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000aea50 MAComponentStatSwipe::GetRuntimeClass (descriptor 0x34ba58)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000af2b0 MAComponentStatSwipe::LoadProperties:
    // "StatType" (int32), "SwipeType" (int32), "PlayerID" (uint32); then
    // MAComponentSprite's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000af040 MAComponentStatSwipe::WriteAttributes: the
    // same keys and types.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000aea80 MAComponentStatSwipe::Initialize (shared
    // with MAComponentSpriteStat): MAComponentSprite's, then the sprite paused
    // (its slot 4).
    bool initialize() override;
    // slot 7: MA 0x000a7980 (an /OPT:ICF jump to MAComponentMovie::Release),
    // MAComponentSprite's. slot 13: MA 0x000a7990 (an /OPT:ICF copy of
    // MAComponentSprite's Render as a bool), not overridden.
    // slot 8 (+0x20) MA 0x000aeab0 MAComponentStatSwipe::GetTypeName.
    const char* typeDescription() const override { return "Sprite Swipe (Stat linked)"; }
    // slot 14 (+0x38) MA 0x000aec50 MAComponentStatSwipe::Update (game frames):
    // MAComponentSprite's; with a sprite, in a game, the local player's
    // vehicle: the statistic scaled to the sprite's width (swipes 0 and 1)
    // or height, and the sprite's source rectangle (its slot 13) the part
    // shown.
    bool update() override;
    // slot 15: MA 0x000b0d90 MAComponentSprite::GetHelpText (shared).

    // The statistic of MA 0x000aec50 scaled to `size` pixels: the armour
    // (location 0 of a 'Mech's, else the hit points) times size over the
    // maximum (32-bit IMUL / IDIV); a 'Mech's jump jets
    // ftol(fuel / duration * size), skipped when the duration is ordered
    // equal to 0; a 'Mech's heat ftol(size / max * min(max, heat)) (the
    // maximum when not ordered greater), skipped when the maximum is
    // ordered equal to 0; the player's charged weapon percent * size / 100.
    // Others: 0.
    std::int32_t statValue(engine::MoeEntity& vehicle, std::int32_t playerIndex, std::int32_t size) const;

    std::uint32_t playerId() const { return m_playerId; }
    std::int32_t statType() const { return m_statType; }
    std::int32_t swipeType() const { return m_swipeType; }

private:
    std::uint32_t m_playerId = 0; // +0xc8 "PlayerID"
    std::int32_t m_statType = 0;  // +0xcc "StatType"
    std::int32_t m_swipeType = 0; // +0xd0 "SwipeType"
};

} // namespace ma::game
