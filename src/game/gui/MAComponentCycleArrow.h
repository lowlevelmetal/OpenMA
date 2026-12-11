#pragma once

// MAComponentCycleArrow (RuntimeClass, parent MAComponentSprite; vtable
// 0x2f60b0, 22 slots, 0xd8 bytes, descriptor 0x34b9f8; frontend map 8.2:
// "Barrel Direction Arrow Sprite") and MAComponentMechSelectionProfile
// (parent MAComponentSprite; vtable 0x2f7590, 0xdc bytes, descriptor
// 0x34bb30: "Sprite ('Mech Selection Profile)"): sprites that follow a
// barrel.
//
// The arrow finds its barrel by tab id ("LinkedID", MAComponentLink's
// search, unit G37) and shows while the barrel takes the input and can move
// its way ("UpArrow": up/previous or down/next); the first half of its
// sprite's frames is the normal arrow, the second half the pressed one,
// shown while the barrel scrolls its way. The 'Mech profile finds its
// 'Mech barrel by run-time id (DBNodeDB::findNode) and shows the selected
// 'Mech's part of its sprite (frames / 23 per 'Mech).
//
// Their Release and Render slots are MAComponentSprite's through the shared
// copies MA 0x000a7980 and MA 0x000a7990 (see MAComponentCycleSelection.h).
//
// Frame rate (PLAN 4.11): the frames and the visible flag change in Update
// (game frames); Render (drawn frames) only draws.

#include "game/gui/MAComponentSprite.h"

#include <cstdint>
#include <memory>

namespace ma::engine {
class DBNode;
}

namespace ma::game {

class MAComponentCycle;

class MAComponentCycleArrow : public MAComponentSprite {
public:
    // MA 0x000ad680 MAComponentCycleArrow::ctor: the sprite's; no link, an up
    // arrow, frame 0; DBNode flags |= 0x11.
    MAComponentCycleArrow();
    // MA 0x000ad5a0 MAComponentCycleArrow::dtor, MA 0x000ad6c0 (deleting).
    ~MAComponentCycleArrow() override;

    // MA 0x000ad7e0 MAComponentCycleArrow::Create (0xd8 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x0038456c).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000ad590 MAComponentCycleArrow::GetRuntimeClass (descriptor 0x34b9f8)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000ada80 MAComponentCycleArrow::LoadProperties:
    // "UpArrow", "LinkedID", then the sprite's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000ad950 MAComponentCycleArrow::WriteAttributes.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000ad5c0 MAComponentCycleArrow::Initialize: the
    // sprite's (false ends it); the barrel with tab id LinkedID. True.
    bool initialize() override;
    // slot 8 (+0x20) MA 0x000ad640 MAComponentCycleArrow::GetTypeName.
    const char* typeDescription() const override { return "Barrel Direction Arrow Sprite"; }
    // slot 14 (+0x38) MA 0x000ad6e0 MAComponentCycleArrow::Update (game
    // frames): the sprite's; visible (flag 2) while the barrel takes the
    // input and can move this arrow's way; with a sprite, the frame within
    // the half moves on by the frames the sprite advanced, in the second
    // half while the barrel scrolls this arrow's way.
    bool update() override;
    // slot 15 (+0x3c) MA 0x000ad650 MAComponentCycleArrow::GetHelpText.
    const char* helpText() const override {
        return "A 'Barrel' list-box arrow sprite (1st half of sprite is 'normal' state; 2nd half is "
               "'pressed' state.";
    }

    // MA 0x000ad600: the barrel scrolls this arrow's way (back for an up
    // arrow, forward for a down arrow).
    bool pressedBy(const MAComponentCycle& barrel) const;

    std::uint32_t linkedId() const { return m_linkedId; }
    engine::GoGuiComponent* linked() const { return m_linked; }
    bool upArrow() const { return m_upArrow; }
    std::int32_t frameInHalf() const { return m_frameInHalf; }

private:
    std::uint32_t m_linkedId = 0;               // +0xc8 "LinkedID"
    engine::GoGuiComponent* m_linked = nullptr; // +0xcc
    bool m_upArrow = true;                      // +0xd0 "UpArrow"
    std::int32_t m_frameInHalf = 0;             // +0xd4
};

class MAComponentMechSelectionProfile : public MAComponentSprite {
public:
    // MA 0x000b7230 MAComponentMechSelectionProfile::ctor: the sprite's; no
    // link, one frame per 'Mech, frames 0; DBNode flags |= 0x11.
    MAComponentMechSelectionProfile();
    // MA 0x000b7090 MAComponentMechSelectionProfile::dtor, MA 0x000b7280 (deleting).
    ~MAComponentMechSelectionProfile() override;

    // MA 0x000b72a0 MAComponentMechSelectionProfile::Create (0xdc bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x003845d4).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000b7080 MAComponentMechSelectionProfile::GetRuntimeClass (descriptor 0x34bb30)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000b7500 MAComponentMechSelectionProfile::LoadProperties:
    // "LinkedID", then the sprite's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000b7450 MAComponentMechSelectionProfile::WriteAttributes.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000b70b0 MAComponentMechSelectionProfile::Initialize:
    // the sprite's (false ends it); the node of the form with run-time id
    // LinkedID (DBNodeDB::findNode, in the tree); the frames per 'Mech: the
    // sprite's frames / 23 when that is more than 1, else 1. True.
    bool initialize() override;
    // slot 8 (+0x20) MA 0x000b71f0 MAComponentMechSelectionProfile::GetTypeName.
    const char* typeDescription() const override { return "Sprite ('Mech Selection Profile)"; }
    // slot 14 (+0x38) MA 0x000b7150 MAComponentMechSelectionProfile::Update
    // (game frames): the sprite's; without a sprite the frame 0; with a 'Mech
    // barrel the first frame is its selected value times the frames per
    // 'Mech; the frame within moves on by the frames the sprite advanced and
    // the sprite shows the sum.
    bool update() override;
    // slot 15 (+0x3c) MA 0x000b7200 MAComponentMechSelectionProfile::GetHelpText.
    const char* helpText() const override {
        return "'Mech Selection Menu 'Mech Profile sprite.  This component may eventually be removed and a "
               "more generic barrel selection sprite component used instead.";
    }

    std::uint32_t linkedId() const { return m_linkedId; }
    engine::DBNode* linked() const { return m_linked; }
    std::int32_t framesPerMech() const { return m_framesPerMech; }
    std::int32_t firstFrame() const { return m_firstFrame; }
    std::int32_t frameInMech() const { return m_frameInMech; }

private:
    std::uint32_t m_linkedId = 0;       // +0xc8 "LinkedID"
    engine::DBNode* m_linked = nullptr; // +0xcc
    std::int32_t m_framesPerMech = 1;   // +0xd0
    std::int32_t m_firstFrame = 0;      // +0xd4
    std::int32_t m_frameInMech = 0;     // +0xd8
};

} // namespace ma::game
