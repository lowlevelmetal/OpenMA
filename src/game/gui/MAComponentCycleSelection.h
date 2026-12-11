#pragma once

// The components that show what a barrel (MAComponentCycle) has selected;
// each finds its barrel in its form by the barrel's tab id ("LinkedID",
// MAComponentLink's search, unit G37) when it initialises, and shows
// nothing while the barrel scrolls:
//
// * MAComponentCycleSelectionText (parent MAComponentDebugText; vtable
//   0x2f50c8, 24 slots, 0x124 bytes, descriptor 0x34b950: "Barrel Selected
//   Item Text"): the text whose id is its own FontTextID plus the selected
//   item's value;
// * MAComponentCycleSelectionMovie (parent MAComponentMovie; vtable
//   0x2f5218, 0xcc bytes, descriptor 0x34b968: "Barrel Selected Item
//   Movie"): the movie of its Movie path with the last two characters of the
//   name replaced by the selected value ("Mech00.mgv" -> "Mech07.mgv");
// * MAComponentCycleSelectionSprite (parent MAComponentSprite; vtable
//   0x2f5388, 0xe0 bytes, descriptor 0x34b980: "Barrel Selected Item
//   Sprite"): one sub-sequence of its sprite per item.
//
// Their Release slots are their bases' through shared copies: the text's MA
// 0x000a6d00 (also MAComponentWep's and MAComponentStatText's) is
// MAComponentDebugText's code, the sprite's MA 0x000a7980 (also the arrows',
// the stat sprites' and the 'Mech profile's) MAComponentSprite's; the
// sprite's Render MA 0x000a7990 calls MAComponentSprite's. The port inherits
// them.
//
// Frame rate (PLAN 4.11): Update runs in game frames, Render in drawn frames.
// The text's Render, which decides when the typing is done
// (MAComponentDebugText), runs only while the barrel does not scroll; its
// Update has the same condition, so the decision made at the end of the
// text's update (MAComponentDebugText::update) matches unless the barrel
// starts or stops scrolling between the two in the same frame.

#include "game/gui/MAComponentDebugText.h"
#include "game/gui/MAComponentMovie.h"
#include "game/gui/MAComponentSprite.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::game {

class MAComponentCycle;

class MAComponentCycleSelectionText : public MAComponentDebugText {
public:
    // MA 0x000a6e20 MAComponentCycleSelectionText::ctor: the text's; no link,
    // base text id 0; DBNode flags |= 0x11.
    MAComponentCycleSelectionText();
    // MA 0x000a6ca0 MAComponentCycleSelectionText::dtor, MA 0x000a6e60 (deleting).
    ~MAComponentCycleSelectionText() override;

    // MA 0x000a6e80 MAComponentCycleSelectionText::Create (0x124 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00384218).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000a6c90 MAComponentCycleSelectionText::GetRuntimeClass (descriptor 0x34b950)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000a7140 MAComponentCycleSelectionText::LoadProperties:
    // "LinkedID" (uint32), then the text's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000a7030 MAComponentCycleSelectionText::WriteAttributes:
    // SetText (slot 22) with the base id first, so that FontTextID is saved
    // as loaded; "LinkedID", then the text's.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000a6cc0 MAComponentCycleSelectionText::Initialize:
    // the text's (false ends it); the barrel of the form with tab id
    // LinkedID. True.
    bool initialize() override;
    // slot 8 (+0x20) MA 0x000a6dc0 MAComponentCycleSelectionText::GetTypeName.
    const char* typeDescription() const override { return "Barrel Selected Item Text"; }
    // slot 13 (+0x34) MA 0x000a6d10 MAComponentCycleSelectionText::Render
    // (drawn frames): the text's, with a barrel that does not scroll.
    bool render() override;
    // slot 14 (+0x38) MA 0x000a6d60 MAComponentCycleSelectionText::Update
    // (game frames): with a barrel that does not scroll, the text id becomes
    // the base id plus the selected value (the typing left as it is), then
    // the text's Update.
    bool update() override;
    // slot 15 (+0x3c) MA 0x000a6dd0 MAComponentCycleSelectionText::GetHelpText.
    const char* helpText() const override {
        return "Displays appropriate text determined by the linked barrel component.";
    }
    // slot 22 (+0x58) MA 0x000a6de0 (named MAComponentCycleSelectionText::Slot22):
    // the text's SetText, and the id kept as the base id.
    void setText(std::uint32_t textId) override;

    std::uint32_t linkedId() const { return m_linkedId; }
    std::uint32_t baseTextId() const { return m_baseTextId; }
    engine::GoGuiComponent* linked() const { return m_linked; }

private:
    // The linked barrel when it is one and does not scroll, else null.
    MAComponentCycle* steadyBarrel() const;

    std::uint32_t m_linkedId = 0;               // +0x118 "LinkedID"
    engine::GoGuiComponent* m_linked = nullptr; // +0x11c
    std::uint32_t m_baseTextId = 0;             // +0x120
};

class MAComponentCycleSelectionMovie : public MAComponentMovie {
public:
    // MA 0x000a7370 MAComponentCycleSelectionMovie::ctor: the movie's; no
    // link, no value shown (-1); DBNode flags |= 0x11.
    MAComponentCycleSelectionMovie();
    // MA 0x000a7210 MAComponentCycleSelectionMovie::dtor, MA 0x000a73b0 (deleting).
    ~MAComponentCycleSelectionMovie() override;

    // MA 0x000a73d0 MAComponentCycleSelectionMovie::Create (0xcc bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00384220).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000a7200 MAComponentCycleSelectionMovie::GetRuntimeClass (descriptor 0x34b968)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000a7840 MAComponentCycleSelectionMovie::LoadProperties:
    // "LinkedID", then the movie's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000a7740 MAComponentCycleSelectionMovie::WriteAttributes.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000a7230 MAComponentCycleSelectionMovie::Initialize:
    // the movie's (false ends it); the movie it loaded unloaded; the barrel
    // with tab id LinkedID; no value shown. True.
    bool initialize() override;
    // slot 7 (+0x1c) MA 0x000a72b0 MAComponentCycleSelectionMovie::Release:
    // the movie unloaded, then the movie component's.
    void release() override;
    // slot 8 (+0x20) MA 0x000a7330 MAComponentCycleSelectionMovie::GetTypeName.
    const char* typeDescription() const override { return "Barrel Selected Item Movie"; }
    // slot 13 (+0x34) MA 0x000a72e0 MAComponentCycleSelectionMovie::Render
    // (drawn frames): the movie component's, with a barrel that does not
    // scroll.
    bool render() override;
    // slot 14 (+0x38) MA 0x000a76b0 MAComponentCycleSelectionMovie::Update
    // (game frames): with a barrel that does not scroll, a selected value
    // (>= 0) other than the one shown loads its movie; then the movie
    // component's Update.
    bool update() override;
    // slot 15 (+0x3c) MA 0x000a7340 MAComponentCycleSelectionMovie::GetHelpText.
    const char* helpText() const override {
        return "Plays appropriate movie determined by the linked barrel component.";
    }

    // MA 0x000a7570: the movie of value `value`: the Movie path split
    // (_splitpath), the name's last two characters replaced by the value
    // ("%.2d"; names of two characters or fewer load nothing), joined again
    // with ".mgv" (_makepath) and loaded in place of the current movie.
    void loadValueMovie(std::int32_t value);
    // MA 0x000a7670: loadValueMovie with the barrel's selected value.
    void loadSelectedMovie();
    // OpenMA, for tests: the path loadValueMovie loads for `value` (empty
    // when it loads none).
    std::string valueMoviePath(std::int32_t value) const;

    std::uint32_t linkedId() const { return m_linkedId; }
    engine::GoGuiComponent* linked() const { return m_linked; }
    std::int32_t shownValue() const { return m_shownValue; }

private:
    MAComponentCycle* barrel() const;
    MAComponentCycle* steadyBarrel() const;

    std::uint32_t m_linkedId = 0;               // +0xc0 "LinkedID"
    engine::GoGuiComponent* m_linked = nullptr; // +0xc4
    std::int32_t m_shownValue = -1;             // +0xc8
};

class MAComponentCycleSelectionSprite : public MAComponentSprite {
public:
    // MA 0x000a79e0 MAComponentCycleSelectionSprite::ctor: the sprite's; no
    // link, one item, one frame per item, frame 0; DBNode flags |= 0x11.
    MAComponentCycleSelectionSprite();
    // MA 0x000a7910 MAComponentCycleSelectionSprite::dtor, MA 0x000a7a40 (deleting).
    ~MAComponentCycleSelectionSprite() override;

    // MA 0x000a7b90 MAComponentCycleSelectionSprite::Create (0xe0 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00384544).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000a7900 MAComponentCycleSelectionSprite::GetRuntimeClass (descriptor 0x34b980)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000a7da0 MAComponentCycleSelectionSprite::LoadProperties:
    // "LinkedID", then the sprite's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000a7ca0 MAComponentCycleSelectionSprite::WriteAttributes.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000a7930 MAComponentCycleSelectionSprite::Initialize:
    // the sprite's (false ends it); the barrel with tab id LinkedID; one
    // frame per item. True.
    bool initialize() override;
    // slot 8 (+0x20) MA 0x000a79a0 MAComponentCycleSelectionSprite::GetTypeName.
    const char* typeDescription() const override { return "Barrel Selected Item Sprite"; }
    // slot 14 (+0x38) MA 0x000a7a60 MAComponentCycleSelectionSprite::Update
    // (game frames): the sprite's; without a sprite the frame 0. The frames
    // per item are the sprite's frames / the item count (+0xd0, 1 unless the
    // editor's form mode sets it to the barrel's count), at least 1; with a
    // barrel the first frame is the selected value times that; the frame
    // within the item moves on by the frames the sprite advanced, and the
    // sprite shows the sum.
    bool update() override;
    // slot 15 (+0x3c) MA 0x000a79b0 MAComponentCycleSelectionSprite::GetHelpText.
    const char* helpText() const override {
        return "A sprite containing 'subsprites'; which subsprite is played is determined by the linked "
               "barrel component.";
    }

    std::uint32_t linkedId() const { return m_linkedId; }
    engine::GoGuiComponent* linked() const { return m_linked; }
    std::int32_t itemCount() const { return m_itemCount; }
    std::int32_t framesPerItem() const { return m_framesPerItem; }
    std::int32_t firstFrame() const { return m_firstFrame; }
    std::int32_t frameInItem() const { return m_frameInItem; }

private:
    std::uint32_t m_linkedId = 0;               // +0xc8 "LinkedID"
    engine::GoGuiComponent* m_linked = nullptr; // +0xcc
    std::int32_t m_itemCount = 1;               // +0xd0
    std::int32_t m_framesPerItem = 1;           // +0xd4
    std::int32_t m_firstFrame = 0;              // +0xd8
    std::int32_t m_frameInItem = 0;             // +0xdc
};

} // namespace ma::game
