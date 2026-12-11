#pragma once

// MAComponentDebugText (RuntimeClass, parent MAComponent; vtable 0x2f1cf8, 24
// slots, 0x118 bytes, descriptor 0x34aef4; frontend map 8.2: the editor's
// "Text Component"): a text in a font, from the text table (by id), from a
// narrow or from a wide string. It can type itself out one character at a
// time (SecondsPerChar, -1 for at once) on game time, playing a sound event
// when the first character appears. Each component state (+0x48, 0-5) has a
// colour and an alpha. Slots 22 and 23 (SetText, GetText) start here;
// MAComponentCheck, Wep, StatText and CycleSelectionText derive from it.
//
// Frame rate (PLAN 4.11): the typing runs in Update (game frames, game
// time). The original's Render also decides when the typing is done (the
// typed prefix as long as the text), which Update then reads; OpenMA makes
// that decision at the end of update, for a component the form draws
// (MAComponent::isDrawnByForm), so drawing never feeds a game frame.

#include "game/gui/MAComponent.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

namespace ma::engine {
class TextWriter;
}

namespace ma::game {

class MAComponentDebugText : public MAComponent {
public:
    // The number of colour and alpha entries, indexed by state.
    static constexpr std::size_t kStateColours = 6;
    // The bit pattern of SecondsPerChar's "at once" value, -1.0f (the
    // original compares the float's bits with 0xbf800000).
    static constexpr std::uint32_t kInstantBits = 0xbf800000u;

    // MA 0x0008d3d0 MAComponentDebugText::ctor: MAComponent's; no font, no
    // texts, text id 0xffffffff, SecondsPerChar -1, typing reset, no
    // sound, justification 0, 0, the text from its id, every colour 0x80
    // 0x80 0x80 0x80 with alpha 1, not additive, with a shadow, no writer;
    // DBNode flags |= 0x11.
    MAComponentDebugText();
    // MA 0x0008d520 MAComponentDebugText::dtor, MA 0x0008d620 (deleting).
    ~MAComponentDebugText() override;

    // MA 0x0008d5c0 MAComponentDebugText::Create (0x118 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00383a80).
    static std::uint32_t staticClassId();
    // OpenMA: the component as this class (IsKindOf), null otherwise; the
    // front end (unit G32) makes its texts by class id and writes their
    // fields.
    static MAComponentDebugText* from(engine::GoGuiComponent* component);

    // slot 0 MA 0x0008c7e0 MAComponentDebugText::GetRuntimeClass (descriptor 0x34aef4)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x0008e0a0 MAComponentDebugText::LoadProperties:
    // "FontPath", "FontShadow", "AdditiveBlend", "FontTextID" (given to
    // SetText, slot 22), "FontColor0-5" / "FontAlpha0-5",
    // "HorizontalJustification", "VerticalJustification", "SecondsPerChar",
    // "TimeToTypeNextChar", "NumCharsDisplayed", "TypingSoundEvent", each
    // defaulting to the current value; then MAComponent's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x0008e770 MAComponentDebugText::WriteAttributes.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x0008c960 MAComponentDebugText::Initialize: the
    // base's; the next-character time 0 and typing not skipped; with a font
    // path, a text writer in the World's font manager's font, set up with
    // the justification, the shadow, {1, 0, 0, 0}, (1, 2) and the blending
    // (3 additive, else 2). False when the font does not load (the writer
    // is freed).
    bool initialize() override;
    // slot 7 (+0x1c) MA 0x0008cb10 MAComponentDebugText::Release: the typing
    // sound stopped, the writer freed, then GoGuiComponent's.
    void release() override;
    // slot 8 (+0x20) MA 0x0008c7f0 MAComponentDebugText::GetTypeName.
    const char* typeDescription() const override { return "Text Component"; }
    // slot 13 (+0x34) MA 0x0008cf50 MAComponentDebugText::Render (drawn
    // frames): the editor outline in white; nothing more without a writer
    // (false); the state's colour and alpha into the writer; the whole text
    // once typed (or typed at once), else its first NumCharsDisplayed
    // characters, in the viewport clipped to its own size.
    bool render() override;
    // slot 14 (+0x38) MA 0x0008d2f0 MAComponentDebugText::Update (game
    // frames): while visible, typing done at once when SecondsPerChar is -1
    // or the typing is skipped; else one more character when the game time
    // has passed the next-character time (which moves SecondsPerChar on),
    // the sound started on the first. The typing sound is stopped unless
    // the component is visible and still typing.
    bool update() override;
    // slot 15 (+0x3c) MA 0x0008c800 MAComponentDebugText::GetHelpText.
    const char* helpText() const override { return "Resource text."; }
    // slot 22 (+0x58) MA 0x0008d2b0 MAComponentDebugText::SetText: the text
    // id, the typing restarted (the text source is left as it is).
    virtual void setText(std::uint32_t textId);
    // slot 23 (+0x5c) MA 0x0008d4f0 MAComponentDebugText::GetText: the
    // empty string 0x0052ab14 (whatever the text).
    virtual const char16_t* getText() const;

    // MA 0x0008ced0 MAComponentDebugText::SetTextW: a wide text, the source
    // becomes the wide text, the typing restarted.
    void setTextW(std::u16string_view text);
    // MA 0x0008d640 MAComponentDebugText::SetTextA: a narrow text, the text
    // no longer from its id (the wide flag is left as it is), the typing
    // restarted.
    void setTextA(std::string_view text);

    // MA 0x0008ce60: unless the typing is skipped, done cleared, no
    // character shown and the next-character time the game time (rounded to
    // float). SetText, SetTextW and SetTextA inline the same code; the
    // mission briefing (unit G32) calls it.
    void restartTyping();
    // MA 0x0008c840: done typing (or typing at once).
    bool isTypingDone() const;
    // MA 0x0008c860: typing skipped and done.
    bool isTypingSkippedAndDone() const;
    // MA 0x0008d250: the text's length in characters (the narrow text's in
    // bytes).
    std::size_t textLength() const;

    const std::string& fontPath() const { return m_fontPath; }
    std::uint32_t textId() const { return m_textId; }
    float secondsPerChar() const { return m_secondsPerChar; }
    float nextCharTime() const { return m_nextCharTime; }
    std::int32_t charsShown() const { return m_charsShown; }
    bool typingDone() const { return m_typingDone; }
    bool typingSkipped() const { return m_skipTyping; }
    // +0xc1: the mission briefing (unit G33) skips the typing with it.
    void setTypingSkipped(bool on) { m_skipTyping = on; }
    const std::string& typingSoundEvent() const { return m_typingSoundEvent; }
    // The typing sound's ChatterBox handle (0: none).
    std::uint32_t typingSound() const { return m_typingSound; }
    std::int32_t horizontalJustification() const { return m_hJustify; }
    std::int32_t verticalJustification() const { return m_vJustify; }
    bool textFromId() const { return m_textFromId; }
    bool textIsWide() const { return m_textIsWide; }
    const std::string& narrowText() const { return m_text; }
    const std::u16string& wideText() const { return m_wideText; }
    const Rgba8& stateColour(std::size_t state) const { return m_colours[state]; }
    float stateAlpha(std::size_t state) const { return m_alphas[state]; }
    bool additive() const { return m_additive; }
    bool shadow() const { return m_shadow; }
    engine::TextWriter* writer() const { return m_writer.get(); }

    // The front end's direct writes of the fields (unit G32: MA 0x000851a0
    // MAFrontEnd::CreateTextForm, MA 0x00084e60, the briefing and the HUD
    // screen): "FontPath" (+0x94); a state's colour (+0xde + 4 * state) and
    // alpha (+0xf8 + 4 * state), nothing for a state outside 0-5; the
    // justification (+0xd4, +0xd8); every state's alpha; the typing done
    // byte (+0xc0).
    void setFontPath(std::string_view path) { m_fontPath = path; }
    void setStateColour(std::size_t state, const Rgba8& colour, float alpha) {
        if (state >= kStateColours)
            return;
        m_colours[state] = colour;
        m_alphas[state] = alpha;
    }
    void setJustification(std::int32_t horizontal, std::int32_t vertical) {
        m_hJustify = horizontal;
        m_vJustify = vertical;
    }
    void setAllAlphas(float alpha) { m_alphas.fill(alpha); }
    // "FontTextID" (+0xb0) written alone, the typing left as it is (MA
    // 0x000a6d60 MAComponentCycleSelectionText::Update, unit G35).
    void setTextIdOnly(std::uint32_t id) { m_textId = id; }
    void setTypingDone(bool on) { m_typingDone = on; }

protected:
    // (Protected: the subclasses of units G35 and G37, MAComponentWep,
    // MAComponentStatText and others, write the text fields from their own
    // code, as the original's members are.)
    // MA 0x0008c890: the typing sound stopped.
    void stopTypingSound();
    // MA 0x0008ce90: the typing sound event played, when it is set and the
    // form's flag +0x3c is clear.
    void playTypingSound();
    // The text the typing types: the text table's (by id), the wide text,
    // or the narrow one widened; `exists` false for an empty narrow text
    // (the original's null source).
    std::u16string typingSource(bool* exists) const;
    // OpenMA: the part of MA 0x0008cf50 Render that decides the typing is
    // done (see the frame-rate note above). A subclass that sets the text in
    // its own update runs it again after that, where the original's Render
    // would decide.
    void decideTypingDone();

    std::string m_fontPath;                     // +0x94 "FontPath"
    std::string m_text;                         // +0xa0, the narrow text (SetTextA)
    std::u16string m_wideText;                  // +0xac, the wide text (SetTextW)
    std::uint32_t m_textId = 0xffffffffu;       // +0xb0 "FontTextID"
    float m_secondsPerChar = -1.0f;             // +0xb4 "SecondsPerChar"
    float m_nextCharTime = 0.0f;                // +0xb8 "TimeToTypeNextChar" (game seconds)
    std::int32_t m_charsShown = 0;              // +0xbc "NumCharsDisplayed"
    bool m_typingDone = false;                  // +0xc0
    bool m_skipTyping = false;                  // +0xc1
    std::uint32_t m_typingSound = 0;            // +0xc4 the ChatterBox handle
    std::string m_typingSoundEvent;             // +0xc8 "TypingSoundEvent"
    std::int32_t m_hJustify = 0;                // +0xd4 "HorizontalJustification" (0 left, 1 centre, 2 right)
    std::int32_t m_vJustify = 0;                // +0xd8 "VerticalJustification" (0 top, 1 centre, 2 bottom)
    bool m_textFromId = true;                   // +0xdc
    bool m_textIsWide = false;                  // +0xdd
    std::array<Rgba8, kStateColours> m_colours; // +0xde "FontColor0-5"
    std::array<float, kStateColours> m_alphas;  // +0xf8 "FontAlpha0-5"
    bool m_additive = false;                    // +0x110 "AdditiveBlend"
    bool m_shadow = true;                       // +0x111 "FontShadow"
    std::unique_ptr<engine::TextWriter> m_writer; // +0x114 (0x40 bytes)
};

} // namespace ma::game
