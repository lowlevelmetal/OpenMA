// matool text: list a string table (.mgText) or look up ids in it.
#include "Command.h"
#include "core/File.h"
#include "core/StringUtil.h"
#include "fmt/TextTable.h"

#include <charconv>
#include <cstdint>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace ma::tool {
namespace {

std::string printable(std::u16string_view text) {
    // One line per string: line breaks and tabs are shown escaped.
    std::string out;
    for (char c : fmt::utf16ToUtf8(text)) {
        if (c == '\n')
            out += "\\n";
        else if (c == '\r')
            out += "\\r";
        else if (c == '\t')
            out += "\\t";
        else
            out += c;
    }
    return out;
}

int cmdText(std::span<char* const> args) {
    if (args.empty()) {
        std::println(stderr, "usage: matool text <file.mgText> [id...]");
        return 2;
    }
    const auto file = OsFile::open(str::toPath(args[0]));
    if (!file) {
        std::println(stderr, "{}: cannot open", args[0]);
        return 1;
    }
    fmt::TextTable table;
    std::string error;
    if (!table.load(file->readAll(), &error)) {
        std::println(stderr, "{}: {}", args[0], error);
        return 1;
    }
    if (args.size() == 1) {
        std::println("{}: {} strings, ids {}..{}", args[0], table.count(), table.firstId(), table.lastId());
        for (const auto& e : table.entries())
            std::println("{:6} {}", e.id, printable(e.text));
        return 0;
    }
    // Looked up as the text manager does: L"NULL" for an id the table lacks.
    fmt::TextManager manager;
    manager.addTable(std::move(table));
    int status = 0;
    for (const char* arg : args.subspan(1)) {
        const std::string_view s = arg;
        std::uint32_t id = 0;
        const bool hex = s.starts_with("0x") || s.starts_with("0X");
        const auto digits = hex ? s.substr(2) : s;
        const auto [end, ec] =
            std::from_chars(digits.data(), digits.data() + digits.size(), id, hex ? 16 : 10);
        if (ec != std::errc{} || end != digits.data() + digits.size()) {
            std::println(stderr, "{}: not an id", arg);
            status = 2;
            continue;
        }
        std::println("{:6} {}", id, printable(manager.getString(id)));
    }
    return status;
}

const Registrar reg({"text", "<file.mgText> [id...]", "list a string table, or look up ids in it", &cmdText});

} // namespace
} // namespace ma::tool
