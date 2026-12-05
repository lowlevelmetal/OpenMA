#pragma once

// Bitmap fonts (.mgFont, Fonts\<Language>\*.mgFont in text.mgf; class mgFont,
// MA 0x7b570-0x7c6d0). Every retail font is the INI form (file_version 1.20):
// [fileinfo], [mgFont] with the metrics and one "material" line per texture
// page (<name>_NN.tif), [GlyphRangeData] and [GlyphData]. The loader first
// tries a binary ChunkIO form ('FONT'), which no retail file uses. Format
// notes: docs/formats/mgfont.md.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace ma::fmt {

// The 0x5c-byte font header (mgFont+0x18 points at it; the binary form's
// 'data' chunk is a copy of it).
struct FontHeader {
    std::uint32_t flags = 0;        // +0x00 Flags
    std::uint16_t width = 0;        // +0x04 Width (maximum cell width)
    std::uint16_t height = 0;       // +0x06 Height (maximum cell height)
    std::uint16_t ascent = 0;       // +0x08 Ascent
    std::uint16_t numCodes = 0;     // +0x0a NumCodes (glyphs)
    std::uint16_t breakChar = 0;    // +0x0c BreakChar (the space)
    std::uint16_t defaultChar = 0;  // +0x0e DefaultChar (0x1f when absent)
    std::uint16_t firstChar = 0;    // +0x10 FirstChar
    std::uint16_t lastChar = 0;     // +0x12 LastChar
    std::uint16_t numPages = 0;     // +0x14 NumPages (texture pages)
    std::uint16_t pointSize = 0;    // +0x16 PointSize
    std::uint16_t numRanges = 0;    // +0x18 Ranges
    std::int16_t globalSpacing = 0; // +0x1a GlobalSpacing (0 when outside +-Width)
    std::array<char, 64> name = {}; // +0x1c FontName: its first word only (scanned with %s)
};

// [GlyphRangeData] "range = start, end, length": codes start..end-1 map to the
// next `length` glyphs.
struct FontRange {
    std::uint16_t start = 0;
    std::uint16_t end = 0;
    std::uint16_t length = 0;
};

// [GlyphData] "glyph = code, flags, a, b, c, a+b+c, xOffset, yOffset, width,
// height, u1, v1, u2, v2, page" (40 bytes in the original, flags first).
struct FontGlyph {
    std::uint16_t flags = 0;
    std::uint16_t code = 0;
    std::int16_t a = 0;
    std::int16_t b = 0;
    std::int16_t c = 0;
    std::int16_t abc = 0;
    std::int16_t xOffset = 0;
    std::int16_t yOffset = 0;
    std::int16_t width = 0;
    std::int16_t height = 0;
    float u1 = 0.0f;
    float v1 = 0.0f;
    float u2 = 0.0f;
    float v2 = 0.0f;
    std::int32_t page = 0;
};

class Font {
public:
    // MA 0x7c260 mgFont::Load: the binary form when the file is a ChunkIO
    // file with a 'FONT' chunk that loads, otherwise the INI form. The page
    // textures are not loaded here: pages() names them, relative to the
    // font's folder (the original pushes it as the current directory, MA
    // 0x7c370).
    bool load(std::span<const std::byte> file, std::string* error = nullptr);

    // MA 0x7ab70: the glyph for a character code, through the ranges; the
    // default glyph (or null) for a code in no range.
    const FontGlyph* findGlyph(std::uint16_t code) const;

    bool loaded() const { return m_loaded; }
    const FontHeader& header() const { return m_header; }
    const std::vector<FontRange>& ranges() const { return m_ranges; }
    const std::vector<FontGlyph>& glyphs() const { return m_glyphs; }
    const std::vector<std::string>& pages() const { return m_pages; }
    float fileVersion() const { return m_fileVersion; }
    bool isBinary() const { return m_binary; }
    const FontGlyph* defaultGlyph() const { return m_defaultGlyph; } // mgFont+0x20
    const FontGlyph* breakGlyph() const { return m_breakGlyph; }     // mgFont+0x1c

private:
    bool loadBinary(std::span<const std::byte> file, std::string* error);
    bool loadIni(std::span<const std::byte> file, std::string* error);
    void allocate(std::uint16_t numCodes, std::uint16_t numPages, std::uint16_t numRanges);

    bool m_loaded = false;
    bool m_binary = false;
    float m_fileVersion = 0.0f;
    FontHeader m_header;
    std::vector<FontRange> m_ranges;
    std::vector<FontGlyph> m_glyphs;
    std::vector<std::string> m_pages;
    const FontGlyph* m_defaultGlyph = nullptr;
    const FontGlyph* m_breakGlyph = nullptr;
};

} // namespace ma::fmt
