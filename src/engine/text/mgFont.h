#pragma once

// A bitmap font (Text\mgFont; vtable 0x2ef5ec, 8 slots, 0x24 bytes; render
// map 12, frontend map 9.3): the resource the font manager makes for each
// .mgFont file. The file's format, its glyph ranges and glyphs are fmt's
// (fmt/Font.h, docs/formats/mgfont.md); this class is the resource around
// them and the page textures, which it finds through the renderer.

#include "engine/core/ResourceCache.h"
#include "fmt/Font.h"

#include <cstdint>
#include <string_view>
#include <vector>

namespace ma::engine {

class mgTexture;

class mgFont : public CachedResource {
public:
    // MA 0x0007b570 mgFont::mgFont: no header, no glyphs, the pages
    // released rather than deleted, the "Text\mgFont" heap made if missing.
    explicit mgFont(ResourceCache* owner);
    // slot 0: MA 0x0007bc80 (deleting), MA 0x0007b710 mgFont::~mgFont: slot 5.
    ~mgFont() override;

    // slot 4 (+0x10) MA 0x0007c370: false when a font is loaded already. The
    // font's folder becomes the current directory while its file is read
    // (MA 0x0007c260 mgFont::Load, fmt::Font::load) and its pages are found
    // as textures by name through the renderer (the tail of MA 0x0007c060
    // mgFont::LoadIni and MA 0x0007b760 mgFont::LoadBinary: the last page's
    // result decides, and a failure unloads the font).
    bool loadResource(const char* name) override;
    // slot 5 (+0x14) MA 0x0007b6a0: each page released (deleted when the
    // font owns them, never in retail), the font data freed. Returns true.
    bool unload() override;
    // slot 6 (+0x18) MA 0x0021cca0 (an /OPT:ICF `return false` shared by 24
    // slots): no copy.
    bool cloneResource(CachedResource** /*out*/) override { return false; }

    // MA 0x0007ab70 (fmt::Font::findGlyph): the glyph of a character, the
    // default glyph for a character no range holds (null without one).
    const fmt::FontGlyph* findGlyph(std::uint16_t code) const { return m_font.findGlyph(code); }
    // MA 0x0007b5f0: the line height (header +0x06), 0 without a header.
    std::int32_t lineHeight() const;
    // MA 0x0007b600: the header; null when no font is loaded.
    const fmt::FontHeader* header() const { return m_font.loaded() ? &m_font.header() : nullptr; }
    // +0x1c: the break glyph (the space), as fmt::Font found it.
    const fmt::FontGlyph* breakGlyph() const { return m_font.breakGlyph(); }
    const fmt::FontGlyph* defaultGlyph() const { return m_font.defaultGlyph(); }
    // The texture of a page (header +0x64), null when it was not found.
    mgTexture* page(std::int32_t index) const;
    std::size_t pageCount() const { return m_pages.size(); }

    const fmt::Font& font() const { return m_font; }

    // OpenMA, for tests: a font from a parsed file, without textures.
    void setFont(fmt::Font font);

private:
    bool m_ownsPages = false;        // +0x14 (from the global 0x00383854, never set)
    fmt::Font m_font;                // +0x18 the header and glyphs, +0x1c, +0x20
    std::vector<mgTexture*> m_pages; // header +0x64
};

} // namespace ma::engine
