// OpenMA's stand-in for XAPI's save games and the utility drive (class O).
#include "game/frontend/SaveGames.h"

#include "core/Crc32.h"
#include "core/Log.h"

#include <algorithm>
#include <format>
#include <fstream>
#include <map>
#include <system_error>

namespace ma::game {

namespace savegames {

namespace {

struct Save {
    std::u16string name;
    std::string folderName;                              // on disk
    std::map<std::string, std::vector<std::byte>> files; // lower-cased name -> bytes
};

std::vector<Save> g_saves;
std::optional<std::filesystem::path> g_folder;

std::string lower(std::string_view s) {
    std::string out(s);
    for (char& c : out)
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
    return out;
}

std::vector<std::byte> utf16Bytes(std::u16string_view text) {
    std::vector<std::byte> out;
    out.reserve(text.size() * 2);
    for (const char16_t c : text) {
        out.push_back(static_cast<std::byte>(c & 0xffu));
        out.push_back(static_cast<std::byte>((c >> 8) & 0xffu));
    }
    return out;
}

// The save's folder: twelve hex digits from the name (the Xbox derives its
// own from a signature of the name).
std::string folderFor(std::u16string_view name) {
    const std::vector<std::byte> bytes = utf16Bytes(name);
    const std::uint32_t crc = crc32::update(bytes);
    return std::format("{:04X}{:08X}", static_cast<unsigned>(name.size() & 0xffffu), crc);
}

Save* find(std::u16string_view name) {
    for (Save& s : g_saves)
        if (s.name == name)
            return &s;
    return nullptr;
}

bool writeHostFile(const std::filesystem::path& path, std::span<const std::byte> data) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out)
        return false;
    out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    return static_cast<bool>(out);
}

std::optional<std::vector<std::byte>> readHostFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return std::nullopt;
    std::vector<char> raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::vector<std::byte> out(raw.size());
    std::transform(raw.begin(), raw.end(), out.begin(), [](char c) { return static_cast<std::byte>(c); });
    return out;
}

// SaveMeta.xbx: "Name=<name>\r\n" in UTF-16 with a byte-order mark.
std::vector<std::byte> saveMeta(std::u16string_view name) {
    std::u16string text = u"\xfeffName=";
    text.append(name);
    text.append(u"\r\n");
    return utf16Bytes(text);
}

std::optional<std::u16string> parseSaveMeta(std::span<const std::byte> bytes) {
    std::u16string text;
    for (std::size_t i = 0; i + 1 < bytes.size(); i += 2)
        text.push_back(static_cast<char16_t>(static_cast<unsigned>(bytes[i]) |
                                             (static_cast<unsigned>(bytes[i + 1]) << 8)));
    if (!text.empty() && text[0] == u'\xfeff')
        text.erase(0, 1);
    const std::u16string key = u"Name=";
    const std::size_t at = text.find(key);
    if (at == std::u16string::npos)
        return std::nullopt;
    std::size_t end = text.find_first_of(u"\r\n", at + key.size());
    if (end == std::u16string::npos)
        end = text.size();
    return text.substr(at + key.size(), end - at - key.size());
}

void scanFolder() {
    g_saves.clear();
    if (!g_folder)
        return;
    std::error_code ec;
    std::vector<std::filesystem::path> dirs;
    for (const auto& entry : std::filesystem::directory_iterator(*g_folder, ec))
        if (entry.is_directory(ec))
            dirs.push_back(entry.path());
    std::sort(dirs.begin(), dirs.end());
    for (const auto& dir : dirs) {
        const auto meta = readHostFile(dir / "SaveMeta.xbx");
        if (!meta)
            continue;
        const auto name = parseSaveMeta(*meta);
        if (!name || name->empty() || find(*name) != nullptr)
            continue;
        Save save;
        save.name = *name;
        save.folderName = dir.filename().string();
        for (const auto& f : std::filesystem::directory_iterator(dir, ec)) {
            if (!f.is_regular_file(ec) || lower(f.path().filename().string()) == "savemeta.xbx")
                continue;
            if (auto bytes = readHostFile(f.path()))
                save.files[lower(f.path().filename().string())] = std::move(*bytes);
        }
        g_saves.push_back(std::move(save));
    }
}

} // namespace

bool create(std::u16string_view name, bool openAlways) {
    if (name.empty())
        return false;
    if (find(name) != nullptr)
        return true;
    if (!openAlways)
        return false;
    Save save;
    save.name = std::u16string(name);
    save.folderName = folderFor(name);
    if (g_folder) {
        std::error_code ec;
        const std::filesystem::path dir = *g_folder / save.folderName;
        std::filesystem::create_directories(dir, ec);
        if (ec || !writeHostFile(dir / "SaveMeta.xbx", saveMeta(name))) {
            log::warn("frontend: the save game folder {} cannot be written", dir.string());
            return false;
        }
    }
    g_saves.push_back(std::move(save));
    return true;
}

bool exists(std::u16string_view name) {
    return find(name) != nullptr;
}

bool remove(std::u16string_view name) {
    const auto it =
        std::find_if(g_saves.begin(), g_saves.end(), [&](const Save& s) { return s.name == name; });
    if (it == g_saves.end())
        return false;
    if (g_folder) {
        std::error_code ec;
        std::filesystem::remove_all(*g_folder / it->folderName, ec);
    }
    g_saves.erase(it);
    return true;
}

std::vector<std::u16string> list() {
    std::vector<std::u16string> out;
    out.reserve(g_saves.size());
    for (const Save& s : g_saves)
        out.push_back(s.name);
    return out;
}

std::optional<std::vector<std::byte>> readFile(std::u16string_view name, std::string_view file) {
    const Save* s = find(name);
    if (s == nullptr)
        return std::nullopt;
    const auto it = s->files.find(lower(file));
    if (it == s->files.end())
        return std::nullopt;
    return it->second;
}

bool writeFile(std::u16string_view name, std::string_view file, std::span<const std::byte> data) {
    Save* s = find(name);
    if (s == nullptr)
        return false;
    if (g_folder && !writeHostFile(*g_folder / s->folderName / std::string(file), data)) {
        log::warn("frontend: the save game file {} cannot be written", std::string(file));
        return false;
    }
    s->files[lower(file)] = std::vector<std::byte>(data.begin(), data.end());
    return true;
}

std::optional<std::uint64_t> freeBytes() {
    if (!g_folder)
        return std::nullopt;
    std::error_code ec;
    const std::filesystem::space_info info = std::filesystem::space(*g_folder, ec);
    if (ec)
        return std::nullopt;
    return static_cast<std::uint64_t>(info.available);
}

void setFolder(std::optional<std::filesystem::path> folder) {
    g_folder = std::move(folder);
    scanFolder();
}

void reset() {
    g_saves.clear();
    g_folder.reset();
}

} // namespace savegames

namespace utilitydrive {

namespace {

std::map<std::string, std::vector<std::byte>> g_files;

std::string key(std::string_view path) {
    std::string out;
    for (char c : path) {
        if (c == '/')
            c = '\\';
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
        out.push_back(c);
    }
    return out;
}

} // namespace

void writeFile(std::string_view path, std::span<const std::byte> data) {
    g_files[key(path)] = std::vector<std::byte>(data.begin(), data.end());
}

std::optional<std::vector<std::byte>> readFile(std::string_view path) {
    const auto it = g_files.find(key(path));
    if (it == g_files.end())
        return std::nullopt;
    return it->second;
}

void reset() {
    g_files.clear();
}

} // namespace utilitydrive

} // namespace ma::game
