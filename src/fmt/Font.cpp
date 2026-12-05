#include "fmt/Font.h"

#include "core/File.h"
#include "fmt/ChunkIO.h"
#include "fmt/IniFile.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <format>
#include <optional>
#include <tuple>

namespace ma::fmt {
namespace {

constexpr std::size_t kHeaderBytes = 0x5c; // what the binary form copies into the header
constexpr std::size_t kRangeBytes = 8;
constexpr std::size_t kGlyphBytes = 40;

bool fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
    return false;
}

// The first kHeaderBytes of the binary form's 'data' chunk.
FontHeader headerFromBytes(const std::byte* p) {
    static_assert(0x1c + std::tuple_size_v<decltype(FontHeader::name)> == kHeaderBytes);
    FontHeader h;
    h.flags = loadLE<std::uint32_t>(p);
    h.width = loadLE<std::uint16_t>(p + 0x04);
    h.height = loadLE<std::uint16_t>(p + 0x06);
    h.ascent = loadLE<std::uint16_t>(p + 0x08);
    h.numCodes = loadLE<std::uint16_t>(p + 0x0a);
    h.breakChar = loadLE<std::uint16_t>(p + 0x0c);
    h.defaultChar = loadLE<std::uint16_t>(p + 0x0e);
    h.firstChar = loadLE<std::uint16_t>(p + 0x10);
    h.lastChar = loadLE<std::uint16_t>(p + 0x12);
    h.numPages = loadLE<std::uint16_t>(p + 0x14);
    h.pointSize = loadLE<std::uint16_t>(p + 0x16);
    h.numRanges = loadLE<std::uint16_t>(p + 0x18);
    h.globalSpacing = loadLE<std::int16_t>(p + 0x1a);
    std::memcpy(h.name.data(), p + 0x1c, h.name.size());
    h.name.back() = '\0';
    return h;
}

} // namespace

// MA 0x7b620: sizes the header's arrays.
void Font::allocate(std::uint16_t numCodes, std::uint16_t numPages, std::uint16_t numRanges) {
    m_header.numCodes = numCodes;
    m_header.numRanges = numRanges;
    m_header.numPages = numPages;
    m_ranges.assign(numRanges, FontRange{});
    m_glyphs.assign(numCodes, FontGlyph{});
    m_pages.assign(numPages, std::string{});
}

// MA 0x7c260 mgFont::Load
bool Font::load(std::span<const std::byte> file, std::string* error) {
    if (m_loaded)
        return fail(error, "font: already loaded");
    bool ok = false;
    {
        ChunkReader reader;
        if (reader.open(file) && reader.openChunk(fourcc("FONT")))
            ok = loadBinary(file, error);
    }
    if (!ok)
        ok = loadIni(file, error);
    if (!ok)
        return false;
    // The default glyph is looked up before there is one to fall back to.
    m_defaultGlyph = nullptr;
    m_defaultGlyph = findGlyph(m_header.defaultChar);
    m_breakGlyph = findGlyph(m_header.breakChar);
    m_loaded = true;
    return true;
}

// MA 0x7b760 mgFont::LoadBinary
bool Font::loadBinary(std::span<const std::byte> file, std::string* error) {
    ChunkReader reader;
    if (!reader.open(file, error) || !reader.openChunk(fourcc("FONT")) ||
        !reader.findChunk(fourcc("ver "), true))
        return fail(error, "font: no 'FONT' chunk");
    float version = 0.0f;
    if (!reader.readValue(version) || version != 1.0f)
        return fail(error, "font: binary version is not 1.0");
    if (!reader.findChunk(fourcc("data"), true))
        return fail(error, "font: no 'data' chunk");
    std::array<std::byte, 0x68> data{};
    const auto dataBytes = reader.chunkData();
    if (!dataBytes)
        return fail(error, "font: unreadable 'data' chunk");
    std::memcpy(data.data(), dataBytes->data(), std::min(data.size(), dataBytes->size()));
    const FontHeader header = headerFromBytes(data.data());

    std::array<char, 0x104> textureName{};
    if (!reader.findChunk(fourcc("tnam"), true))
        return fail(error, "font: no 'tnam' chunk");
    const auto name = reader.chunkData();
    if (!name)
        return fail(error, "font: unreadable 'tnam' chunk");
    std::memcpy(textureName.data(), name->data(), std::min(textureName.size() - 1, name->size()));

    // OpenMA: the original reads each chunk whole into arrays sized from the
    // header; a chunk shorter than its array is rejected (a longer one is
    // read only as far as the array goes).
    if (!reader.findChunk(fourcc("rngs"), true))
        return fail(error, "font: no 'rngs' chunk");
    const auto ranges = reader.chunkData();
    if (!ranges || ranges->size() < header.numRanges * kRangeBytes)
        return fail(error, "font: short 'rngs' chunk");
    const std::vector<std::byte> rangeBytes(ranges->begin(),
                                            ranges->begin() + header.numRanges * kRangeBytes);
    if (!reader.findChunk(fourcc("glph"), true))
        return fail(error, "font: no 'glph' chunk");
    const auto glyphs = reader.chunkData();
    if (!glyphs || glyphs->size() < header.numCodes * kGlyphBytes)
        return fail(error, "font: short 'glph' chunk");

    allocate(header.numCodes, header.numPages, header.numRanges);
    m_header = header;
    for (std::size_t i = 0; i < m_ranges.size(); ++i) {
        const std::byte* p = rangeBytes.data() + i * kRangeBytes;
        m_ranges[i] =
            FontRange{loadLE<std::uint16_t>(p), loadLE<std::uint16_t>(p + 2), loadLE<std::uint16_t>(p + 4)};
    }
    for (std::size_t i = 0; i < m_glyphs.size(); ++i) {
        const std::byte* p = glyphs->data() + i * kGlyphBytes;
        FontGlyph& g = m_glyphs[i];
        g.flags = loadLE<std::uint16_t>(p);
        g.code = loadLE<std::uint16_t>(p + 2);
        g.a = loadLE<std::int16_t>(p + 4);
        g.b = loadLE<std::int16_t>(p + 6);
        g.c = loadLE<std::int16_t>(p + 8);
        g.abc = loadLE<std::int16_t>(p + 10);
        g.xOffset = loadLE<std::int16_t>(p + 12);
        g.yOffset = loadLE<std::int16_t>(p + 14);
        g.width = loadLE<std::int16_t>(p + 16);
        g.height = loadLE<std::int16_t>(p + 18);
        g.u1 = loadLE<float>(p + 20);
        g.v1 = loadLE<float>(p + 24);
        g.u2 = loadLE<float>(p + 28);
        g.v2 = loadLE<float>(p + 32);
        g.page = loadLE<std::int32_t>(p + 36);
    }
    // The pages are "<tnam>_NN.tif", counted from 1.
    for (std::size_t i = 0; i < m_pages.size(); ++i)
        m_pages[i] = std::format("{}_{:02}.tif", textureName.data(), i + 1);
    m_binary = true;
    m_fileVersion = version;
    return true;
}

// MA 0x7c060 mgFont::LoadIni with MA 0x7bca0 ParseHeader, 0x7bb40
// ParseGlyphRanges, 0x7bbc0 ParseGlyphData and 0x7ba40 ParseIni (the pages).
bool Font::loadIni(std::span<const std::byte> file, std::string* error) {
    IniFile ini;
    ini.parse(file);
    if (!ini.findSection("[fileinfo]"))
        return fail(error, "font: no [fileinfo] section");
    float version = 0.0f;
    if (ini.scan("file_version", " %f", &version) == 0 || !(1.0f <= version))
        return fail(error, std::format("font: file_version {} (needs 1.0 or later)", version));
    m_fileVersion = version;

    // MA 0x7bca0 mgFont::ParseHeader: the keys in this order, each checked
    // against its range. (Values the scan leaves unset are 0 here; the
    // original's are uninitialised.)
    if (!ini.findSection("[mgFont]"))
        return fail(error, "font: no [mgFont] section");
    std::string name;
    int pointSize = 0;
    int numCodes = 0;
    int numPages = 0;
    unsigned flags = 0;
    int width = 0;
    int height = 0;
    int ascent = 0;
    int spacing = 0;
    unsigned firstChar = 0;
    unsigned lastChar = 0;
    unsigned breakChar = 0;
    unsigned defaultChar = 0;
    int ranges = 0;
    auto key = [&](const char* k) {
        return fail(error, std::format("font: [mgFont] {} missing or out of range", k));
    };
    if (ini.scan("FontName", "%s", &name) == 0)
        return key("FontName");
    if (ini.scan("PointSize", "%d", &pointSize) == 0 || pointSize < 0 || pointSize >= 0x10000)
        return key("PointSize");
    if (ini.scan("NumCodes", "%d", &numCodes) == 0 || numCodes < 0 || numCodes >= 0x10000)
        return key("NumCodes");
    if (ini.scan("NumPages", "%d", &numPages) == 0 || numPages < 0 || numPages > 0x100)
        return key("NumPages");
    if (ini.scan("Flags", "%x", &flags) == 0)
        return key("Flags");
    if (ini.scan("Width", "%d", &width) == 0 || width < 0 || width >= 0x8000)
        return key("Width");
    if (ini.scan("Height", "%d", &height) == 0 || height < 0 || height >= 0x8000)
        return key("Height");
    if (ini.scan("Ascent", "%d", &ascent) == 0 || ascent < 0 || ascent > height + 1)
        return key("Ascent");
    if (ini.scan("GlobalSpacing", "%d", &spacing) != 0 && (spacing < -width || spacing > width))
        spacing = 0;
    const auto inCodeRange = [](unsigned v) {
        return static_cast<int>(v) >= 0 && static_cast<int>(v) < 0x10000;
    };
    if (ini.scan("FirstChar", "%x", &firstChar) == 0 || !inCodeRange(firstChar))
        return key("FirstChar");
    if (ini.scan("LastChar", "%x", &lastChar) == 0 || !inCodeRange(lastChar))
        return key("LastChar");
    const auto between = [&](unsigned v) {
        return static_cast<int>(firstChar) <= static_cast<int>(v) &&
               static_cast<int>(v) <= static_cast<int>(lastChar);
    };
    if (ini.scan("BreakChar", "%x", &breakChar) == 0 || !between(breakChar))
        return key("BreakChar");
    if (ini.scan("DefaultChar", "%x", &defaultChar) == 0)
        defaultChar = 0x1f;
    if (!between(defaultChar))
        return key("DefaultChar");
    if (ini.scan("Ranges", "%d", &ranges) == 0 || ranges <= 0 || ranges > 1000)
        return key("Ranges");
    allocate(static_cast<std::uint16_t>(numCodes), static_cast<std::uint16_t>(numPages),
             static_cast<std::uint16_t>(ranges));
    m_header.flags = flags;
    m_header.width = static_cast<std::uint16_t>(width);
    m_header.height = static_cast<std::uint16_t>(height);
    m_header.ascent = static_cast<std::uint16_t>(ascent);
    m_header.globalSpacing = static_cast<std::int16_t>(spacing);
    m_header.firstChar = static_cast<std::uint16_t>(firstChar);
    m_header.lastChar = static_cast<std::uint16_t>(lastChar);
    m_header.breakChar = static_cast<std::uint16_t>(breakChar);
    m_header.defaultChar = static_cast<std::uint16_t>(defaultChar);
    m_header.pointSize = static_cast<std::uint16_t>(pointSize);
    // The original keeps at most 64 characters (and writes the NUL of a
    // 64-character name past the field); OpenMA keeps 63.
    m_header.name = {};
    std::memcpy(m_header.name.data(), name.data(), std::min(name.size(), m_header.name.size() - 1));

    // MA 0x7bb40 mgFont::ParseGlyphRanges
    if (!ini.findSection("[GlyphRangeData]"))
        return fail(error, "font: no [GlyphRangeData] section");
    for (std::size_t i = 0; i < m_ranges.size(); ++i) {
        const auto value = ini.nextKey("range");
        short start = 0;
        short end = 0;
        short length = 0;
        if (!value || scan(*value, " %hd, %hd, %hd", &start, &end, &length) != 3)
            return fail(error, std::format("font: range {} missing or malformed", i));
        m_ranges[i] = FontRange{static_cast<std::uint16_t>(start), static_cast<std::uint16_t>(end),
                                static_cast<std::uint16_t>(length)};
    }

    // MA 0x7bbc0 mgFont::ParseGlyphData
    if (!ini.findSection("[GlyphData]"))
        return fail(error, "font: no [GlyphData] section");
    for (std::size_t i = 0; i < m_glyphs.size(); ++i) {
        const auto value = ini.nextKey("glyph");
        FontGlyph& g = m_glyphs[i];
        if (!value || scan(*value, " %hx, %hx, %hd, %hd, %hd, %hd, %hd, %hd, %hd, %hd, %f, %f, %f, %f, %d",
                           &g.code, &g.flags, &g.a, &g.b, &g.c, &g.abc, &g.xOffset, &g.yOffset, &g.width,
                           &g.height, &g.u1, &g.v1, &g.u2, &g.v2, &g.page) != 15)
            return fail(error, std::format("font: glyph {} missing or malformed", i));
    }

    // MA 0x7ba40 mgFont::ParseIni: one "material" line per page.
    if (!ini.findSection("[mgFont]"))
        return fail(error, "font: no [mgFont] section");
    for (std::size_t i = 0; i < m_pages.size(); ++i) {
        const auto value = ini.nextKey("material");
        std::string page;
        if (!value || scan(*value, " \"%[^\"]", &page) != 1)
            return fail(error, std::format("font: material {} missing or malformed", i));
        m_pages[i] = std::move(page);
    }
    m_binary = false;
    return true;
}

// MA 0x7ab70
const FontGlyph* Font::findGlyph(std::uint16_t code) const {
    std::size_t first = 0;
    for (const auto& range : m_ranges) {
        if (range.start <= code && code < range.end) {
            const std::size_t index = (code - range.start) + first;
            // OpenMA: ranges that point past the glyphs (the original reads
            // beyond its array) give the default glyph.
            return index < m_glyphs.size() ? &m_glyphs[index] : m_defaultGlyph;
        }
        first += range.length;
    }
    return m_defaultGlyph;
}

} // namespace ma::fmt
