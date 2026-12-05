// matool font: describe a bitmap font (.mgFont): its metrics, ranges, pages
// and, with --glyphs, every glyph.
#include "Command.h"
#include "core/File.h"
#include "core/StringUtil.h"
#include "fmt/Font.h"

#include <print>
#include <span>
#include <string>
#include <string_view>

namespace ma::tool {
namespace {

int cmdFont(std::span<char* const> args) {
    bool glyphs = false;
    const char* path = nullptr;
    int positional = 0;
    for (const char* arg : args) {
        if (std::string_view(arg) == "--glyphs") {
            glyphs = true;
        } else {
            path = arg;
            ++positional;
        }
    }
    if (positional != 1) {
        std::println(stderr, "usage: matool font <file.mgFont> [--glyphs]");
        return 2;
    }
    const auto file = OsFile::open(str::toPath(path));
    if (!file) {
        std::println(stderr, "{}: cannot open", path);
        return 1;
    }
    fmt::Font font;
    std::string error;
    if (!font.load(file->readAll(), &error)) {
        std::println(stderr, "{}: {}", path, error);
        return 1;
    }
    const fmt::FontHeader& h = font.header();
    std::println("{}: {} form, file_version {:.2f}", path, font.isBinary() ? "binary" : "INI",
                 font.fileVersion());
    std::println("  name         {}", h.name.data());
    std::println("  point size   {}", h.pointSize);
    std::println("  flags        {:#x}", h.flags);
    std::println("  cell         {}x{}, ascent {}, global spacing {}", h.width, h.height, h.ascent,
                 h.globalSpacing);
    std::println("  chars        {:#06x}..{:#06x}, break {:#06x}, default {:#06x}", h.firstChar, h.lastChar,
                 h.breakChar, h.defaultChar);
    std::println("  glyphs       {}", h.numCodes);
    std::println("  ranges       {}", h.numRanges);
    std::size_t first = 0;
    for (const auto& r : font.ranges()) {
        std::println("    [{:#06x}, {:#06x}) -> glyphs [{}, {})", r.start, r.end, first, first + r.length);
        first += r.length;
    }
    std::println("  pages        {}", h.numPages);
    for (const auto& page : font.pages())
        std::println("    {}", page);
    if (glyphs) {
        std::println("  code   flags   a    b    c  abc  xoff yoff    w    h   u1       v1       u2       v2 "
                     "     page");
        for (const auto& g : font.glyphs())
            std::println(
                "  {:#06x} {:#06x} {:4} {:4} {:4} {:4} {:4} {:4} {:4} {:4}   {:.6f} {:.6f} {:.6f} {:.6f} {}",
                g.code, g.flags, g.a, g.b, g.c, g.abc, g.xOffset, g.yOffset, g.width, g.height, g.u1, g.v1,
                g.u2, g.v2, g.page);
    }
    return 0;
}

const Registrar reg({"font", "<file.mgFont> [--glyphs]", "describe a bitmap font and its glyphs", &cmdFont});

} // namespace
} // namespace ma::tool
