#include "engine/text/TextWriter.h"

#include "core/X87.h"
#include "engine/sprite/E06Pending.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "engine/text/mgFont.h"

#include <algorithm>

namespace ma::engine {

namespace {

constexpr std::size_t kStaticChars = 0x1000;

// The glyphs of the line being laid out (0x0037a840, 4096 entries). The
// layout can store one entry before the array (see drawText), so OpenMA
// keeps a spare slot in front.
std::array<const fmt::FontGlyph*, kStaticChars + 1> g_lineStore{};
const fmt::FontGlyph** const g_line = g_lineStore.data() + 1;

GlyphRunObserver g_observer = nullptr; // OpenMA, for tests
void* g_observerContext = nullptr;

std::int32_t g_lastX = 0; // 0x0038084c
std::int32_t g_lastY = 0; // 0x00380848

std::array<char16_t, kStaticChars + 1> g_wideBuffer{};   // 0x00380850
std::array<char, kStaticChars + 1> g_narrowBuffer{};     // 0x00382850
std::array<char16_t, kStaticChars + 1> g_formatBuffer{}; // 0x0037e840

// A glyph's advance (+0x0a, a+b+c) and the header's spacing (+0x1a) as the
// original reads them (MOVSX of words). OpenMA: a character no range holds,
// in a font without a default glyph, advances by the spacing alone (the
// original reads through a null pointer).
std::int32_t advanceOf(const fmt::FontGlyph* glyph) {
    return glyph != nullptr ? glyph->abc : 0;
}
std::int32_t heightOf(const fmt::FontHeader& header) {
    return static_cast<std::int16_t>(header.height);
}

// The text up to its first NUL.
std::u16string_view untilNul(std::u16string_view text) {
    const std::size_t end = text.find(u'\0');
    return end == std::u16string_view::npos ? text : text.substr(0, end);
}

std::uint8_t colorByte(float component) {
    // FLD 255.0f, FMUL component, _ftol2; the low byte kept.
    return static_cast<std::uint8_t>(ftol(static_cast<X87>(255.0f) * static_cast<X87>(component)));
}

} // namespace

// MA 0x0007b4d0
TextWriter::TextWriter() = default;

// MA 0x0007b380
TextWriter::~TextWriter() {
    if (m_font != nullptr)
        m_font->release();
}

// MA 0x0007b390
mgFont* TextWriter::acquireFont() const {
    if (m_font != nullptr)
        m_font->addRef();
    return m_font;
}

// MA 0x0007b540
bool TextWriter::setFont(mgFont* font) {
    if (font == nullptr)
        return false;
    if (m_font != nullptr) {
        m_font->release();
        m_font = nullptr;
    }
    m_font = font;
    font->addRef();
    return true;
}

// MA 0x0007abd0
bool lastTextPosition(std::int32_t* x, std::int32_t* y) {
    *x = g_lastX;
    *y = g_lastY;
    return true;
}

// MA 0x0007abf0
std::int32_t alignX(std::int32_t x, std::int32_t width, std::int32_t boxWidth, const TextWriter& writer) {
    switch (writer.hAlign()) {
    case 1:
        return (boxWidth - width) / 2 + x;
    case 2:
        return x - width + boxWidth;
    default:
        return x;
    }
}

// MA 0x0007ac30
std::int32_t alignY(std::int32_t y, std::int32_t height, std::int32_t boxHeight, const TextWriter& writer) {
    switch (writer.vAlign()) {
    case 1:
        return (boxHeight - height) / 2 + y;
    case 2:
        return y - height + boxHeight;
    default:
        return y;
    }
}

// MA 0x0007ac70
bool measureText(std::int32_t* width, std::int32_t* height, std::int32_t maxWidth, const TextWriter& writer,
                 std::u16string_view text) {
    mgFont* font = writer.acquireFont();
    if (font == nullptr)
        return false;
    const fmt::FontHeader& header = *font->header();
    std::int32_t lines = 0;
    std::int32_t widest = 0;
    std::int32_t breakX = 0;
    std::int32_t x = 0;
    for (const char16_t c : untilNul(text)) {
        if (c == u'\n') {
            if (widest <= x)
                widest = x;
            lines += heightOf(header);
            breakX = 0;
            x = 0;
            continue;
        }
        const fmt::FontGlyph* glyph = font->findGlyph(c);
        if (glyph == font->breakGlyph() || (glyph != nullptr && glyph->code == 0x2d))
            breakX = x;
        const std::int32_t advance = header.globalSpacing + advanceOf(glyph);
        if (advance + x > maxWidth) {
            if (widest <= x)
                widest = x;
            lines += heightOf(header);
            x -= breakX;
            breakX = 0;
        }
        x += advance;
    }
    if (widest <= x)
        widest = x;
    *width = widest;
    *height = heightOf(header) + lines;
    font->release();
    return true;
}

// MA 0x0007ad70
std::int32_t measureTextWidth(const TextWriter& writer, std::u16string_view text) {
    mgFont* font = writer.acquireFont();
    if (font == nullptr)
        return 0;
    const fmt::FontHeader& header = *font->header();
    std::int32_t widest = 0;
    std::int32_t x = 0;
    for (const char16_t c : untilNul(text)) {
        if (c == u'\n') {
            if (widest <= x)
                widest = x;
            x = 0;
            continue;
        }
        const fmt::FontGlyph* glyph = font->findGlyph(c);
        x = header.globalSpacing + x + advanceOf(glyph);
        if (widest <= x)
            widest = x;
    }
    font->release();
    return widest;
}

// MA 0x0007ae00
const char16_t* widenAscii(const char* text) {
    if (text == nullptr)
        return nullptr;
    for (std::size_t i = 0; i < kStaticChars; ++i) {
        g_wideBuffer[i] = static_cast<char16_t>(static_cast<std::int16_t>(static_cast<signed char>(text[i])));
        if (text[i] == '\0')
            return g_wideBuffer.data();
    }
    g_wideBuffer[kStaticChars] = u'\0';
    return g_wideBuffer.data();
}

// MA 0x0007ae40
const char* narrowToAscii(const char16_t* text) {
    if (text == nullptr)
        return nullptr;
    for (std::size_t i = 0; i < kStaticChars; ++i) {
        g_narrowBuffer[i] = text[i] < 0x100 ? static_cast<char>(text[i]) : '\x7f';
        if (text[i] == u'\0')
            return g_narrowBuffer.data();
    }
    g_narrowBuffer[kStaticChars] = '\0';
    return g_narrowBuffer.data();
}

// MA 0x0007ae90 (mgFont::DrawString)
std::int32_t drawText(const TextRect& box, const TextRect& clip, const TextWriter& writer,
                      std::u16string_view text) {
    mgFont* font = writer.acquireFont();
    if (font == nullptr)
        return 0;
    std::int32_t measuredWidth = 0;
    std::int32_t measuredHeight = 0;
    measureText(&measuredWidth, &measuredHeight, clip.w, writer, text);

    std::int32_t penX = box.x;
    std::int32_t penY = box.y;
    std::int32_t count = 0;   // glyphs on the line
    std::int32_t lineTop = 0; // the line's top relative to the text
    std::int32_t lineWidth = 0;
    std::int32_t breakCount = -1; // glyphs before the last break glyph
    std::int32_t breakWidth = -1; // the line's width there
    const fmt::FontHeader& header = *font->header();
    const auto lineVisible = [&] { return clip.y <= lineTop && lineTop < clip.h + clip.y; };

    for (const char16_t c : untilNul(text)) {
        if (c == u'\n') {
            if (lineVisible()) {
                const std::int32_t height = heightOf(header);
                const std::int32_t y = alignY(penY, height, box.h - measuredHeight, writer);
                const std::int32_t x = alignX(penX, lineWidth, box.w, writer);
                drawGlyphs(x, y, writer, g_line, count);
                penX = box.x;
                penY += heightOf(header);
            }
            lineTop += heightOf(header);
            breakCount = 0;
            breakWidth = 0;
            lineWidth = 0;
            count = 0;
            continue;
        }
        const fmt::FontGlyph* glyph = font->findGlyph(c);
        if (glyph == font->breakGlyph()) {
            breakCount = count;
            breakWidth = lineWidth;
        }
        if (advanceOf(glyph) + lineWidth + header.globalSpacing > clip.w) {
            if (lineVisible()) {
                if (breakWidth == -1) {
                    breakCount = count;
                    breakWidth = lineWidth;
                }
                const std::int32_t y = alignY(penY, heightOf(header), box.h - measuredHeight, writer);
                const std::int32_t x = alignX(penX, breakWidth, box.w, writer);
                drawGlyphs(x, y, writer, g_line, breakCount);
                penX = box.x;
                penY += heightOf(header);
            }
            // The rest of the line, after the break glyph, moves to the
            // front. With no break glyph seen since the last line (both -1,
            // or 0 after a break) the counts are taken as they are: a glyph
            // can be dropped, or (count -1) stored before the array.
            const std::int32_t rest = count - breakCount - 1;
            for (std::int32_t i = 0; i < rest; ++i)
                g_line[i] = g_line[breakCount + 1 + i];
            lineTop += heightOf(header);
            lineWidth -= breakWidth;
            breakWidth = 0;
            count = rest;
            breakCount = 0;
        }
        lineWidth = advanceOf(glyph) + lineWidth + header.globalSpacing;
        if (count >= -1 && count < static_cast<std::int32_t>(kStaticChars)) // OpenMA: the array's ends
            g_line[count] = glyph;
        ++count;
        if (penY > box.h + box.y)
            break;
    }
    if (count != 0 && lineVisible()) {
        const std::int32_t height = heightOf(header);
        const std::int32_t y = alignY(penY, height, box.h - measuredHeight, writer);
        const std::int32_t x = alignX(penX, lineWidth, box.w, writer);
        drawGlyphs(x, y, writer, g_line, count);
    }
    g_lastX = lineWidth + penX;
    g_lastY = penY;
    font->release();
    return measuredWidth;
}

// MA 0x0007b2f0
std::int32_t drawTextAt(std::int32_t x, std::int32_t y, const TextWriter& writer, std::u16string_view text) {
    return drawText({x, y, 0x1000, 0x1000}, {0, 0, 0x1000, 0x1000}, writer, text);
}

// MA 0x0007b340
std::int32_t drawTextInBox(const TextRect& box, const TextWriter& writer, std::u16string_view text) {
    return drawText(box, {0, 0, 0x1000, 0x1000}, writer, text);
}

// MA 0x0007b280
std::int32_t drawTextFormatted(std::int32_t x, std::int32_t y, const TextWriter& writer,
                               std::u16string_view formatted) {
    const std::size_t n = std::min(formatted.size(), kStaticChars - 1);
    std::copy_n(formatted.begin(), n, g_formatBuffer.begin());
    g_formatBuffer[n] = u'\0';
    return drawText({x, y, 0x1000, 0x1000}, {0, 0, 0x1000, 0x1000}, writer,
                    std::u16string_view(g_formatBuffer.data(), n));
}

// The colour bytes of MA 0x0007c450.
GlyphColors glyphColors(const TextWriter& writer) {
    const std::array<float, 4>& c = writer.color();
    const std::uint8_t red = colorByte(c[1]);
    const std::uint8_t green = colorByte(c[2]);
    const std::uint8_t blue = colorByte(c[3]);
    // ftol(alpha * 128.0f), the low byte.
    const auto alpha =
        static_cast<std::uint8_t>(ftol(static_cast<X87>(writer.alpha()) * static_cast<X87>(128.0f)));
    const std::array<float, 4>& s = writer.shadowColor();
    const std::uint8_t shadowRed = colorByte(s[1]);
    const std::uint8_t shadowGreen = colorByte(s[2]);
    const std::uint8_t shadowBlue = colorByte(s[3]);
    GlyphColors out;
    out.color = static_cast<std::uint32_t>(blue) | static_cast<std::uint32_t>(green) << 8 |
                static_cast<std::uint32_t>(red) << 16 | static_cast<std::uint32_t>(alpha) << 24;
    out.shadow = static_cast<std::uint32_t>(shadowBlue) | static_cast<std::uint32_t>(shadowGreen) << 8 |
                 static_cast<std::uint32_t>(shadowRed) << 16 | static_cast<std::uint32_t>(alpha) << 24;
    return out;
}

void setGlyphRunObserver(GlyphRunObserver observer, void* context) {
    g_observer = observer;
    g_observerContext = context;
}

// MA 0x0007c450
std::int32_t drawGlyphs(std::int32_t x, std::int32_t y, const TextWriter& writer,
                        const fmt::FontGlyph* const* glyphs, std::int32_t count) {
    if (g_observer != nullptr)
        g_observer(x, y, glyphs, count, g_observerContext);
    Sprite2DMgr* batch = e06pending::spriteBatchGet();
    if (batch == nullptr)
        return 0;
    mgFont* font = writer.acquireFont();
    if (font == nullptr) // OpenMA: the original reads through the null font
        return 0;
    const fmt::FontHeader& header = *font->header();
    const GlyphColors colors = glyphColors(writer);
    std::int32_t shadowX = 0;
    std::int32_t shadowY = 0;
    writer.shadowOffset(&shadowX, &shadowY);
    const std::int32_t blend = writer.blend();
    for (std::int32_t i = 0; i < count; ++i) {
        const fmt::FontGlyph* glyph = glyphs[i];
        if (glyph == nullptr) // OpenMA (see advanceOf)
            continue;
        if ((glyph->flags & 8) == 0) {
            mgTexture* texture = font->page(glyph->page);
            if (writer.shadow()) {
                const std::int32_t rect[4] = {glyph->xOffset + shadowX + x, glyph->yOffset + shadowY + y,
                                              glyph->width, glyph->height};
                batch->drawTexturedRect(texture, glyph->u1, glyph->v1, glyph->u2, glyph->v2, rect,
                                        colors.shadow, blend);
            }
            const std::int32_t rect[4] = {glyph->xOffset + x, glyph->yOffset + y, glyph->width,
                                          glyph->height};
            batch->drawTexturedRect(texture, glyph->u1, glyph->v1, glyph->u2, glyph->v2, rect, colors.color,
                                    blend);
        }
        x = header.globalSpacing + x + glyph->abc;
    }
    font->release();
    return count;
}

} // namespace ma::engine
