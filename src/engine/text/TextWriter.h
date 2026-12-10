#pragma once

// Text drawing (Text\mgFont, MA 0x0007abd0-0x0007b540 and 0x0007c450): a
// TextWriter (0x40 bytes, no vtable) holds how text is drawn (the font, the
// colour, a drop shadow, the blend mode, the alignment in its box) and the
// free functions lay a UTF-16 string out in lines and draw each glyph as a
// textured rectangle through the sprite layer (Sprite2DMgr::drawTexturedRect,
// in the 640x480 screen space).
//
// Layout rules (MA 0x0007ae90 drawText): lines break at '\n' and, when a
// glyph would cross the clip width, at the last break glyph (the space) of
// the line; the glyph run before it is drawn, the rest starts the next line.
// Only lines whose top lies in the clip's vertical band are drawn. Each line
// is placed in the box by the writer's alignment (left/top 0, centre 1,
// right/bottom 2), the vertical one against the box height less the measured
// text height. The original keeps the line's glyphs in a static array of
// 4096 entries and its formatted text in a static buffer of 4096 characters:
// so does OpenMA, guarding the array's ends.
//
// Colours are four floats: the first is not used, then red, green and blue in
// [0, 1] (each scaled by 255 and truncated); the alpha byte is the writer's
// alpha times 128.

#include <array>
#include <cstdint>
#include <string_view>

namespace ma::fmt {
struct FontGlyph;
}

namespace ma::engine {

class mgFont;

class TextWriter {
public:
    // The default colours (0x0034fff0 and 0x0034ffe0).
    static constexpr std::array<float, 4> kDefaultColor = {1.0f, 1.0f, 1.0f, 1.0f};
    static constexpr std::array<float, 4> kDefaultShadowColor = {1.0f, 0.5f, 0.5f, 0.5f};

    // MA 0x0007b4d0: no font, white, the grey shadow colour, no shadow at
    // offset (0, 0), blend mode 1, alpha 1, left and top aligned.
    TextWriter();
    // MA 0x0007b380: the font released.
    ~TextWriter();
    TextWriter(const TextWriter&) = delete;
    TextWriter& operator=(const TextWriter&) = delete;

    // MA 0x0007b390: the font with a new reference (null without one).
    mgFont* acquireFont() const;
    // MA 0x0007b540: replaces the font (the old one released, the new one
    // referenced); false for null, which changes nothing.
    bool setFont(mgFont* font);
    mgFont* font() const { return m_font; }

    // MA 0x0007b3f0, 0x0007b410
    void setColor(const std::array<float, 4>& color) { m_color = color; }
    const std::array<float, 4>& color() const { return m_color; }
    // MA 0x0007b420, 0x0007b440
    void setShadowColor(const std::array<float, 4>& color) { m_shadowColor = color; }
    const std::array<float, 4>& shadowColor() const { return m_shadowColor; }
    // MA 0x0007b490, 0x0007b4a0
    void setShadow(bool on) { m_shadow = on; }
    bool shadow() const { return m_shadow; }
    // MA 0x0007b450, 0x0007b470 (which also returns true)
    void setShadowOffset(std::int32_t x, std::int32_t y) {
        m_shadowX = x;
        m_shadowY = y;
    }
    bool shadowOffset(std::int32_t* x, std::int32_t* y) const {
        *x = m_shadowX;
        *y = m_shadowY;
        return true;
    }
    // MA 0x0007b3d0, 0x0007b3e0: the blend mode the glyphs are drawn with
    // (Sprite2DMgr::drawTexturedRect's).
    void setBlend(std::int32_t mode) { m_blend = mode; }
    std::int32_t blend() const { return m_blend; }
    // MA 0x0007b3b0, 0x0007b3c0
    void setAlpha(float alpha) { m_alpha = alpha; }
    float alpha() const { return m_alpha; }
    // MA 0x0007b4b0; the getter is MA 0x0007b4c0 (an /OPT:ICF getter of +0x38
    // the plan gives to unit E04).
    void setHAlign(std::int32_t align) { m_hAlign = align; }
    std::int32_t hAlign() const { return m_hAlign; }
    // The getter is MA 0x0006d9a0 (an /OPT:ICF getter of +0x3c, unit E04's);
    // no setter of the original is known (OpenMA).
    void setVAlign(std::int32_t align) { m_vAlign = align; }
    std::int32_t vAlign() const { return m_vAlign; }

private:
    mgFont* m_font = nullptr;                                 // +0x00
    std::array<float, 4> m_color = kDefaultColor;             // +0x04
    std::array<float, 4> m_shadowColor = kDefaultShadowColor; // +0x14
    bool m_shadow = false;                                    // +0x24
    std::int32_t m_shadowX = 0;                               // +0x28
    std::int32_t m_shadowY = 0;                               // +0x2c
    std::int32_t m_blend = 1;                                 // +0x30
    float m_alpha = 1.0f;                                     // +0x34
    std::int32_t m_hAlign = 0;                                // +0x38
    std::int32_t m_vAlign = 0;                                // +0x3c
};

// A rectangle in screen pixels: x, y, width, height.
struct TextRect {
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t w = 0;
    std::int32_t h = 0;
};

// MA 0x0007abd0: where the last drawText ended (0x0038084c, 0x00380848): the
// x after its last line's glyphs (unaligned) and the top of its last line.
// Returns true.
bool lastTextPosition(std::int32_t* x, std::int32_t* y);

// MA 0x0007abf0: `x` placed in a box `boxWidth` wide by the writer's
// horizontal alignment, for content `width` wide (integer halves truncate
// towards zero).
std::int32_t alignX(std::int32_t x, std::int32_t width, std::int32_t boxWidth, const TextWriter& writer);
// MA 0x0007ac30: likewise vertically.
std::int32_t alignY(std::int32_t y, std::int32_t height, std::int32_t boxHeight, const TextWriter& writer);

// MA 0x0007ac70: the size of `text` laid out `maxWidth` wide (wrapping after
// the last break glyph or '-'); false without a font.
bool measureText(std::int32_t* width, std::int32_t* height, std::int32_t maxWidth, const TextWriter& writer,
                 std::u16string_view text);
// MA 0x0007ad70: the width of the widest line of `text`, unwrapped (0
// without a font).
std::int32_t measureTextWidth(const TextWriter& writer, std::u16string_view text);

// MA 0x0007ae00: `text` widened character by character (each char
// sign-extended) into the static buffer 0x00380850 (4096 characters; the
// original stops copying after 4096 without a terminator, OpenMA keeps the
// last one). Null for null.
const char16_t* widenAscii(const char* text);
// MA 0x0007ae40: `text` narrowed into the static buffer 0x00382850 (4096
// characters), characters above 0xff as 0x7f. Null for null.
const char* narrowToAscii(const char16_t* text);

// MA 0x0007ae90 (named mgFont::DrawString): `text` laid out and drawn in
// `box` (rect x, y, w, h), clipped by `clip` (its x is not used; its y and h
// select the lines drawn by their top, its w is the wrap width). Returns the
// measured width (0 without a font). `text` ends at its first NUL.
std::int32_t drawText(const TextRect& box, const TextRect& clip, const TextWriter& writer,
                      std::u16string_view text);
// MA 0x0007b2f0: drawText at (x, y) in a 4096x4096 box with a clip from 0
// 4096 wide and high.
std::int32_t drawTextAt(std::int32_t x, std::int32_t y, const TextWriter& writer, std::u16string_view text);
// MA 0x0007b340: drawText in `box` with that clip.
std::int32_t drawTextInBox(const TextRect& box, const TextWriter& writer, std::u16string_view text);
// MA 0x0007b280: drawTextAt of a string formatted into the static buffer
// 0x0037e840 (_vsnwprintf, 4096 characters). OpenMA: the caller formats;
// the text is copied to that buffer's size.
std::int32_t drawTextFormatted(std::int32_t x, std::int32_t y, const TextWriter& writer,
                               std::u16string_view formatted);

// MA 0x0007c450: `count` glyphs drawn from (x, y) through the sprite batch
// (a drop shadow first when the writer has one), each advanced by its width
// and the font's spacing; glyphs with flag 8 take their space but are not
// drawn. Returns `count`, 0 without a sprite batch.
std::int32_t drawGlyphs(std::int32_t x, std::int32_t y, const TextWriter& writer,
                        const fmt::FontGlyph* const* glyphs, std::int32_t count);

// OpenMA, for tests: called by drawGlyphs with its position and glyphs
// before it draws (null to stop).
using GlyphRunObserver = void (*)(std::int32_t x, std::int32_t y, const fmt::FontGlyph* const* glyphs,
                                  std::int32_t count, void* context);
void setGlyphRunObserver(GlyphRunObserver observer, void* context);

// The colour bytes drawGlyphs computes (OpenMA: exposed for tests): the
// glyph colour and the shadow colour as D3DCOLORs.
struct GlyphColors {
    std::uint32_t color = 0;
    std::uint32_t shadow = 0;
};
GlyphColors glyphColors(const TextWriter& writer);

} // namespace ma::engine
