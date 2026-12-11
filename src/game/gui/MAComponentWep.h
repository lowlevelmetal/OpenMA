#pragma once

// MAComponentWep (RuntimeClass, parent MAComponentDebugText; vtable
// 0x2f6e60, 24 slots, 0x120 bytes, descriptor 0x34bae8; frontend map 8.2):
// the editor's "HUD: Weapon Ammo Count", which its own help text calls
// obsolete. A text that shows the ammunition of the local player's 'Mech's
// selected weapon group, "0" without one. No retail form holds one.
//
// Slot 7 is MA 0x000a6d00, a copy of MAComponentDebugText::Release (filed
// as MAComponentCycleSelectionText's, which shares it): inherited. Slots 13,
// 22 and 23 are the text's.
//
// Frame rate (PLAN 4.11): the text is set in Update (game frames); the
// text's own Render draws it.
//
// The secondary interfaces' thunks (+0xc the editor's attributes, MA 0x000b4030;
// +0x10 destructor only, MA 0x000b4040) are not ported (PLAN 4.6).

#include "game/gui/MAComponentDebugText.h"

#include <cstdint>
#include <memory>

namespace ma::engine {
class MoeEntity;
}

namespace ma::game {

class MAComponentWep : public MAComponentDebugText {
public:
    // MA 0x000b4050 MAComponentWep::ctor: MAComponentDebugText's; player 0,
    // no vehicle, the text not from its id; DBNode flags |= 0x11.
    MAComponentWep();
    // MA 0x000b3f90 MAComponentWep::dtor, MA 0x000b4090 (deleting).
    ~MAComponentWep() override;

    // MA 0x000b41d0 MAComponentWep::Create (0x120 bytes; the constructor
    // inlined).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x003845bc).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000b3f80 MAComponentWep::GetRuntimeClass (descriptor 0x34bae8)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000b4410 MAComponentWep::LoadProperties:
    // "PlayerID" (uint32), then MAComponentDebugText's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000b42d0 MAComponentWep::WriteAttributes.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000b4260 MAComponentWep::Initialize: the text's;
    // false when it fails; then the vehicle refreshed.
    bool initialize() override;
    // slot 8 (+0x20) MA 0x000b3fb0 MAComponentWep::GetTypeName.
    const char* typeDescription() const override { return "HUD: Weapon Ammo Count"; }
    // slot 14 (+0x38) MA 0x000b4110 MAComponentWep::Update (game frames):
    // the text's; the vehicle refreshed; without one or without its weapon
    // loadout the text "0", else the loadout's current ammunition of the
    // vehicle's selected weapon group formatted "%d". Returns the text's
    // answer.
    bool update() override;
    // slot 15 (+0x3c) MA 0x000b3fc0 MAComponentWep::GetHelpText.
    const char* helpText() const override { return "OBSOLETE!  Do not use this component."; }

    // MA 0x000b40b0 (named MAComponentWep::Helper_b40b0; OpenMA:
    // RefreshVehicle): in a game, the local player's vehicle when it is an
    // MAMech, else none.
    void refreshVehicle();

    std::uint32_t playerId() const { return m_playerId; }
    engine::MoeEntity* vehicle() const { return m_vehicle; }

private:
    std::uint32_t m_playerId = 0;           // +0x118 "PlayerID"
    engine::MoeEntity* m_vehicle = nullptr; // +0x11c
};

} // namespace ma::game
