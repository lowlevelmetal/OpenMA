#pragma once

// MAComponentCycle (RuntimeClass, parent MAComponent; vtable 0x2f8240, 22
// slots, 0x1d8 bytes, descriptor 0x34bb78; frontend map 5 and 8.2: the
// editor's "Barrel (Generic)"): the selector every menu uses for a choice,
// a list of items of which one is selected. Each item has a wide text, an
// id (what the screens read back), a value (the frame of the item sprites
// and the index the linked selection components show) and an active flag.
// The selected item is drawn in the viewport; a vertical barrel also draws
// its neighbours above and below and scrolls between them (ScrollTime
// seconds per item); a horizontal one shows the selected item only.
//
// Each item draws one of five sprites ("SpriteItemTypePath0-4": inactive,
// inactive highlighted, active, active highlighted, and the one under the
// press sprite) and its text in one of five colours. The barrel takes the
// D-pad and the left stick while its parent screen gives it the focus (or
// while a screen binds it to a port, +0x1bc), plays "CycleSound" when the
// selection moves and "ActivateSound" when it is pressed, and tells its
// listener (a screen's sub-object, +0x94) when either happens.
//
// MAComponentCycleMechs and MAComponentCycleMission derive from it; the
// selection text, movie and sprite components and the cycle arrow follow
// a barrel through its tab id ("LinkedID").
//
// Frame rate (PLAN 4.11): Update (slot 14) runs in game frames, Render
// (slot 13) in drawn frames. The original's Render also lays the items out
// (+0x1b0, +0x1b4, +0x1b8, which the next Update's scrolling reads) and
// sets each item sprite's frame (which the next Update's sprite update
// advances from). OpenMA does those writes at the end of update, for a
// barrel the form draws (MAComponent::isDrawnByForm), with the same
// computations Render then repeats: drawing leaves the game state as the
// game frame left it.

#include "game/gui/MAComponent.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ma::engine {
class Movie;
class TextWriter;
} // namespace ma::engine

namespace ma::game {

class MAComponentCycle : public MAComponent {
public:
    // The listener a screen sets (+0x94): a sub-object of the screen whose
    // base vtable is 0x2f2438 (slot 0 the destructor MA 0x00090f10, slots 1
    // and 2 _purecall; MAMenuNetNewGame's is 0x2f2444).
    class Listener {
    public:
        virtual ~Listener() = default; // slot 0
        // slot 1 (+0x04): the selection moved (or was set with notify).
        virtual void onCycleSelectionChanged() = 0;
        // slot 2 (+0x08): the barrel's state changed.
        virtual void onCycleStateChanged() = 0;
    };

    // An item (0x18 bytes; the vector at +0x98).
    struct Item {
        std::u16string text;     // +0x00 (an STLport wstring)
        std::uint32_t id = 0;    // +0x0c
        std::int32_t value = -1; // +0x10, the sprites' frame and the selection components' index
        bool active = false;     // +0x14, draws the active sprites (2, 3) instead of 0, 1
    };

    // The five item sprite types and text colours ("SpriteItemTypePath0-4",
    // "FontColor0-4"): 0 inactive, 1 inactive highlighted, 2 active, 3
    // active highlighted, 4 pressed (colour only; the sprite of type 2 is
    // drawn under the press sprite).
    static constexpr int kTypes = 5;
    // The held time after which a held direction repeats (the float 0.25 at
    // 0x0034bb90; the horizontal repeat compares with 0x002eba2c, 0.25 too).
    static const float kRepeatSeconds;

    // MA 0x000b9b70 MAComponentCycle::ctor: MAComponent's; no listener, no
    // items, empty strings, no sprites, every frame multiplier 1 and offset
    // 0, nothing selected (-1), colours 0x80 0x80 0x80 0x80 with alpha 1, no
    // shadow, no writer, justification 0, 0, not additive, both percent
    // alphas 1, no limits, MaxItems 0, text drawn, not scrolling, not
    // looping, vertical, item height 0, three items shown, gap 0, no port
    // (-1), offset 0, ScrollTime 0.125, the scroll and held times 0; DBNode
    // flags |= 0x11.
    MAComponentCycle();
    // MA 0x000b9da0 MAComponentCycle::dtor, MA 0x000ba020 (deleting). The
    // sprites are freed by Release, not here (as the original).
    ~MAComponentCycle() override;

    // MA 0x000b9fc0 MAComponentCycle::Create (0x1d8 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x003845f8).
    static std::uint32_t staticClassId();
    // OpenMA: the component as this class (IsKindOf), null otherwise.
    static MAComponentCycle* from(engine::GoGuiComponent* component);

    // slot 0 MA 0x000b7e20 MAComponentCycle::GetRuntimeClass (descriptor 0x34bb78)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000baf40 MAComponentCycle::LoadProperties:
    // "FontPath", "FontShadow", "AdditiveBlend", "CycleSound",
    // "ActivateSound", "LoopComponents", "ListVertically", "ScrollTime",
    // "HorizontalJustification", "VerticalJustification", "FocusedAlpha"
    // and "UnFocusedAlpha" (0-128, each min(v / 128, 1) into the percent
    // alphas), "FocusedPercentAlpha", "UnFocusedPercentAlpha", "MaxItems",
    // "PressSpritePath", then "FontColor%d", "FontAlpha%d" and
    // "SpriteItemTypePath%d" for 0-4, each defaulting to the current value;
    // then MAComponent's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000bbb40 MAComponentCycle::WriteAttributes (no
    // "FocusedAlpha" or "UnFocusedAlpha").
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000bc550 MAComponentCycle::Initialize: the base's;
    // with a font path, a text writer in the font (false when the font does
    // not load); the press sprite and the five item sprites from their .mgv
    // files (the answer false when one does not load, the rest skipped); in
    // the editor's form mode (+0x3c) placeholder items.
    bool initialize() override;
    // slot 7 (+0x1c) MA 0x000b84e0 MAComponentCycle::Release: the writer,
    // the press sprite and the item sprites freed, then GoGuiComponent's.
    void release() override;
    // slot 8 (+0x20) MA 0x000b7eb0 MAComponentCycle::GetTypeName.
    const char* typeDescription() const override { return "Barrel (Generic)"; }
    // slot 13 (+0x34) MA 0x000b9430 MAComponentCycle::Render (drawn
    // frames): the editor outline in white; false with no item selected or
    // no layout; the selected item (raised one row when three show), and on
    // a vertical barrel the next item below it (when there is one or it
    // loops) and the previous above it (likewise), each where the scroll
    // offset puts it.
    bool render() override;
    // slot 14 (+0x38) MA 0x000b93d0 MAComponentCycle::Update (game frames):
    // the scroll advanced; GoGuiComponent's; the input while not scrolling
    // and focused, pressed or bound to a port; the sprites advanced. OpenMA
    // then does Render's layout and sprite frames (see above).
    bool update() override;
    // slot 15 (+0x3c) MA 0x000b7ec0 MAComponentCycle::GetHelpText.
    const char* helpText() const override { return "A 'Barrel' list-box of sprite and text items."; }
    // slot 21 (+0x54) MA 0x000b8aa0 (named MAComponentCycle::OnParentStateChanged):
    // on a change the listener's slot 2; becoming pressed plays the
    // ActivateSound (not in the editor's form mode); then GoGuiComponent's.
    void onStateChanged(std::int32_t oldState, std::int32_t newState) override;

    // --- the items -------------------------------------------------------------------------------
    // MA 0x000bc360 MAComponentCycle::AddItem(text, id, value, active): the
    // item appended; a negative selection becomes 0.
    void addItem(std::u16string_view text, std::uint32_t id, std::int32_t value, bool active);
    // MA 0x000bc420: addItem of a narrow text widened (MA 0x0007ae00).
    void addItemA(std::string_view text, std::uint32_t id, std::int32_t value, bool active);
    // MA 0x000bc4a0 MAComponentCycle::Clear: no items, nothing selected.
    void clear();
    // MA 0x000b8600: the number of items.
    std::int32_t itemCount() const { return static_cast<std::int32_t>(m_items.size()); }
    const std::vector<Item>& items() const { return m_items; }
    // MA 0x000b8410: the index of the first item with the id, -1 for none.
    std::int32_t indexOfId(std::uint32_t id) const;
    // MA 0x000b86f0: the id of item `index` (as unsigned), 0 outside.
    std::uint32_t itemId(std::uint32_t index) const;
    // MA 0x000b8730: the value of item `index`, -1 outside (or with none).
    std::int32_t itemValue(std::int32_t index) const;

    // --- the selection ---------------------------------------------------------------------------
    std::int32_t selectedIndex() const { return m_selected; }
    // MA 0x000b90f0 (named MAComponentCycle::GetSelectedIndex; OpenMA:
    // GetSelectedId): the selected item's id, 0 when the selection (as
    // unsigned) is not an item.
    std::uint32_t selectedId() const;
    // MA 0x000b9130: the selected item's value, -1 without one.
    std::int32_t selectedValue() const;
    // MA 0x000b86a0 MAComponentCycle::GetSelectedText: the selected item's
    // text (the original copies it into the wide buffer 0x00384708); empty
    // without one.
    std::u16string selectedText() const;
    // MA 0x000b8630: the selected item's text narrowed character by
    // character (the original's buffer 0x00384600 holds at most 0x104), empty
    // without one.
    std::string selectedTextA() const;
    // MA 0x000b8440 MAComponentCycle::SetSelected(id, notify): the first item
    // with the id selected, the listener told when `notify`; false when no
    // item has it.
    bool setSelected(std::uint32_t id, bool notify);
    // MA 0x000b8b60: item `index` selected (0 <= index < count), the listener
    // told when `notify`; false otherwise.
    bool setSelectedIndex(std::int32_t index, bool notify);
    // MA 0x000b8340: the first item selected and the listener told.
    void selectFirst();
    // MA 0x000b8c40: the previous item (wrapping when looping, not with
    // fewer than three on a vertical barrel), the listener told, a vertical
    // barrel scrolls back a row; at or below the lower limit no sound, else
    // the CycleSound (visible, not the editor's form mode). False when it
    // cannot move.
    bool selectPrevious();
    // MA 0x000b8d90: likewise the next item, never while scrolling.
    bool selectNext();
    // MA 0x000b8830: whether the selection can move up (previous) or down
    // (next): the arrows show by it.
    bool canMove(bool up) const;
    // MA 0x000b85e0: takes the input: bound to a port, or its state is
    // pressed, focused or 4.
    bool takesInput() const;
    // MA 0x000b8a70: drawn highlighted: bound to a port, or focused or
    // pressed.
    bool isHighlighted() const;

    bool scrollingBack() const { return m_scrollingBack; }       // +0x1a9
    bool scrollingForward() const { return m_scrollingForward; } // +0x1aa
    std::int32_t scrollOffset() const { return m_scrollOffset; } // +0x1c0

    // --- what the screens write --------------------------------------------------------------------
    void setListener(Listener* listener) { m_listener = listener; } // +0x94
    Listener* listener() const { return m_listener; }
    // +0x1bc: the port (0-3) whose pad drives the barrel even without the
    // focus; -1 for the menu device (the multiplayer screens set it).
    void setPort(std::int32_t port) { m_port = port; }
    std::int32_t port() const { return m_port; }
    // +0x198, +0x19c, +0x1a0: the ids of the lowest and highest items the
    // selection may reach (MAMenuNetNewGame).
    void setLimits(std::uint32_t lowId, std::uint32_t highId, bool on) {
        m_lowLimitId = lowId;
        m_highLimitId = highId;
        m_limitsOn = on;
    }
    // +0x1a8: whether the items' texts are drawn.
    void setDrawText(bool on) { m_drawText = on; }

    // --- the attributes -----------------------------------------------------------------------------
    const std::string& fontPath() const { return m_fontPath; }
    const std::string& cycleSound() const { return m_cycleSound; }
    const std::string& activateSound() const { return m_activateSound; }
    const std::string& spritePath(int type) const { return m_spritePaths[static_cast<std::size_t>(type)]; }
    const std::string& pressSpritePath() const { return m_pressSpritePath; }
    bool loops() const { return m_loop; }
    bool vertical() const { return m_vertical; }
    float scrollTime() const { return m_scrollTime; }
    float focusedAlpha() const { return m_focusedAlpha; }
    float unfocusedAlpha() const { return m_unfocusedAlpha; }
    std::int32_t maxItems() const { return m_maxItems; }
    const Rgba8& colour(int type) const { return m_colours[static_cast<std::size_t>(type)]; }
    float alpha(int type) const { return m_alphas[static_cast<std::size_t>(type)]; }
    bool shadow() const { return m_shadow; }
    bool additive() const { return m_additive; }
    std::int32_t horizontalJustification() const { return m_hJustify; }
    std::int32_t verticalJustification() const { return m_vJustify; }
    engine::Movie* sprite(int type) const { return m_sprites[static_cast<std::size_t>(type)]; }
    engine::Movie* pressSprite() const { return m_pressSprite; }
    engine::TextWriter* writer() const { return m_writer.get(); }
    std::int32_t framesPerItem(int type) const { return m_framesPerItem[static_cast<std::size_t>(type)]; }
    std::int32_t frameOffset(int type) const { return m_frameOffset[static_cast<std::size_t>(type)]; }
    std::int32_t itemHeightLaidOut() const { return m_itemHeight; } // +0x1b0
    std::int32_t itemsShown() const { return m_itemsShown; }        // +0x1b4
    std::int32_t itemGap() const { return m_gap; }                  // +0x1b8
    std::uint32_t word1cc() const { return m_unknown1cc; }          // +0x1cc

protected:
    // The sprites' frame multipliers (+0x128), which CycleMechs sets.
    void setFramesPerItem(int type, std::int32_t frames) {
        m_framesPerItem[static_cast<std::size_t>(type)] = frames;
    }

private:
    // MA 0x000b84a0: a sprite from a .mgv path when the path is set (false
    // when it does not load).
    static bool loadSprite(engine::Movie** sprite, const std::string& path);
    // MA 0x000bc4d0: in the editor's form mode, MaxItems placeholder items
    // ("Item %d", 4 without MaxItems) when there are none.
    bool fillPlaceholderItems();
    // MA 0x000b7e30: the item height: the font's line height, at least each
    // of sprites 3 and 2's height plus one; -1 without a writer.
    std::int32_t computeItemHeight() const;
    // MA 0x000b8570: the layout (+0x1b0 item height, +0x1b4 items shown, at
    // most three, +0x1b8 the gap between them); false without an item height.
    bool layout();
    // MA 0x000b8360: the scroll offset of a step forward (+) or back (-).
    void startScroll(bool forward);
    // MA 0x000b8960: the whole pixels the scroll moves this frame
    // ((item height + gap) / ScrollTime per second, the fraction kept in
    // +0x1c8); 0 when ScrollTime is 0.
    std::int32_t scrollStep();
    // MA 0x000b89e0: the scroll advanced and stopped at 0.
    void advanceScroll();
    // MA 0x000b8ee0: the D-pad and stick of the port or the menu device.
    void handleInput();
    // MA 0x000b8390: the press sprite and the item sprites updated, each
    // item sprite's frame offset moved on by the frames it advanced.
    void updateSprites();
    // MA 0x000b8bc0: the frame of item `index` in sprite `type`, -1 without
    // the sprite.
    std::int32_t spriteFrame(std::int32_t index, int type) const;
    // MA 0x000b9180: item `index` drawn in `rect` with sprite `type` and
    // text colour `colourState` (4: the press sprite over sprite 2).
    void drawItem(std::int32_t index, const engine::GoGuiRect& rect, int type, int colourState);
    // MA 0x000b8780: a sprite drawn in `rect` with the blending; the editor
    // outline without a sprite.
    bool drawSprite(engine::Movie* sprite, const engine::GoGuiRect& rect);
    // OpenMA: the part of Render that the game frames read (see the class
    // comment): the layout, then each drawn item's sprite frame.
    void prepareDraw();
    // OpenMA: Render's walk over the items it draws, calling `item(index,
    // rect, type, colourState)` for each; false where Render returns false.
    template <class F>
    bool forEachDrawnItem(F&& item);

    Listener* m_listener = nullptr;                   // +0x94
    std::vector<Item> m_items;                        // +0x98..+0xa0
    std::string m_fontPath;                           // +0xa4 "FontPath"
    std::string m_cycleSound;                         // +0xb0 "CycleSound"
    std::string m_activateSound;                      // +0xbc "ActivateSound"
    std::array<std::string, kTypes> m_spritePaths;    // +0xc8 "SpriteItemTypePath0-4"
    std::array<engine::Movie*, kTypes> m_sprites{};   // +0x104
    std::string m_pressSpritePath;                    // +0x118 "PressSpritePath"
    engine::Movie* m_pressSprite = nullptr;           // +0x124
    std::array<std::int32_t, kTypes> m_framesPerItem; // +0x128, each 1
    std::array<std::int32_t, kTypes> m_frameOffset{}; // +0x13c
    std::int32_t m_selected = -1;                     // +0x150
    std::array<Rgba8, kTypes> m_colours;              // +0x154 "FontColor0-4"
    std::array<float, kTypes> m_alphas;               // +0x168 "FontAlpha0-4"
    bool m_shadow = false;                            // +0x17c "FontShadow"
    std::unique_ptr<engine::TextWriter> m_writer;     // +0x180 (0x40 bytes)
    std::int32_t m_hJustify = 0;                      // +0x184 "HorizontalJustification"
    std::int32_t m_vJustify = 0;                      // +0x188 "VerticalJustification"
    bool m_additive = false;                          // +0x18c "AdditiveBlend"
    float m_focusedAlpha = 1.0f;                      // +0x190 "FocusedPercentAlpha"
    float m_unfocusedAlpha = 1.0f;                    // +0x194 "UnFocusedPercentAlpha"
    std::uint32_t m_lowLimitId = 0;                   // +0x198
    std::uint32_t m_highLimitId = 0;                  // +0x19c
    bool m_limitsOn = false;                          // +0x1a0
    std::int32_t m_maxItems = 0;                      // +0x1a4 "MaxItems"
    bool m_drawText = true;                           // +0x1a8
    bool m_scrollingBack = false;                     // +0x1a9
    bool m_scrollingForward = false;                  // +0x1aa
    bool m_loop = false;                              // +0x1ab "LoopComponents"
    bool m_vertical = true;                           // +0x1ac "ListVertically"
    std::int32_t m_itemHeight = 0;                    // +0x1b0
    std::int32_t m_itemsShown = 3;                    // +0x1b4
    std::int32_t m_gap = 0;                           // +0x1b8
    std::int32_t m_port = -1;                         // +0x1bc
    std::int32_t m_scrollOffset = 0;                  // +0x1c0, pixels
    float m_scrollTime = 0.125f;                      // +0x1c4 "ScrollTime"
    float m_scrollRemainder = 0.0f;                   // +0x1c8
    std::uint32_t m_unknown1cc = 0;                   // +0x1cc, set 0 by the constructor; nothing reads it
    float m_upHeld = 0.0f;                            // +0x1d0, seconds
    float m_downHeld = 0.0f;                          // +0x1d4, seconds
};

} // namespace ma::game
