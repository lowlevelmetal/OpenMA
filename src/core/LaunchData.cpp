#include "core/LaunchData.h"

#include "core/Crc32.h"

#include <algorithm>

namespace ma {

namespace {

constexpr std::string_view kCmdKey = "cmd";

std::uint32_t keyOf(std::string_view name) {
    return crc32::hashName(name, true);
}

std::uint32_t readU32(std::span<const std::byte> b, std::size_t at) {
    return static_cast<std::uint32_t>(b[at]) | (static_cast<std::uint32_t>(b[at + 1]) << 8) |
           (static_cast<std::uint32_t>(b[at + 2]) << 16) | (static_cast<std::uint32_t>(b[at + 3]) << 24);
}

void writeU32(std::vector<std::byte>& out, std::uint32_t v) {
    for (int i = 0; i < 4; ++i)
        out.push_back(static_cast<std::byte>((v >> (8 * i)) & 0xffu));
}

bool fail(std::string* error, const char* message) {
    if (error)
        *error = message;
    return false;
}

} // namespace

// MA 0x00022420 LaunchStore::Set
void LaunchData::set(std::string_view name, std::span<const std::byte> data) {
    setByHash(keyOf(name), data);
}

// MA 0x00022360 LaunchStore::SetByHash
void LaunchData::setByHash(std::uint32_t key, std::span<const std::byte> data) {
    for (Entry& e : m_entries) {
        if (e.key == key) {
            e.data.assign(data.begin(), data.end());
            return;
        }
    }
    m_entries.push_back({key, std::vector<std::byte>(data.begin(), data.end())});
}

void LaunchData::setString(std::string_view name, std::string_view value) {
    std::vector<std::byte> bytes;
    bytes.reserve(value.size() + 1);
    for (char c : value)
        bytes.push_back(static_cast<std::byte>(c));
    bytes.push_back(std::byte{0});
    set(name, bytes);
}

// MA 0x00022020 LaunchStore::GetData
const std::vector<std::byte>* LaunchData::get(std::string_view name) const {
    return getByHash(keyOf(name));
}

const std::vector<std::byte>* LaunchData::getByHash(std::uint32_t key) const {
    for (const Entry& e : m_entries)
        if (e.key == key)
            return &e.data;
    return nullptr;
}

// MA 0x00022060 LaunchStore::Has
bool LaunchData::has(std::string_view name) const {
    return get(name) != nullptr;
}

// MA 0x000220a0 LaunchStore::GetCmdString
std::string_view LaunchData::cmdString() const {
    const std::vector<std::byte>* data = get(kCmdKey);
    if (!data || data->empty())
        return {};
    const char* text = reinterpret_cast<const char*>(data->data());
    const auto end = std::find(data->begin(), data->end(), std::byte{0});
    return std::string_view(text, static_cast<std::size_t>(end - data->begin()));
}

// MA 0x00022140 LaunchStore::Remove
void LaunchData::remove(std::string_view name) {
    removeByHash(keyOf(name));
}

// MA 0x000220f0 LaunchStore::RemoveByHash
void LaunchData::removeByHash(std::uint32_t key) {
    const auto it = std::find_if(m_entries.begin(), m_entries.end(), [&](const Entry& e) { return e.key == key; });
    if (it != m_entries.end())
        m_entries.erase(it);
}

// MA 0x00021f60 LaunchStore::Serialize
std::optional<std::vector<std::byte>> LaunchData::serialize() const {
    std::size_t total = 0;
    for (const Entry& e : m_entries)
        total += e.data.size();
    if (total == 0)
        return std::nullopt;
    std::vector<std::byte> out;
    out.reserve(total + 8 + m_entries.size() * 8);
    writeU32(out, kMagic);
    writeU32(out, static_cast<std::uint32_t>(m_entries.size()));
    for (const Entry& e : m_entries) {
        writeU32(out, e.key);
        writeU32(out, static_cast<std::uint32_t>(e.data.size()));
        out.insert(out.end(), e.data.begin(), e.data.end());
    }
    return out;
}

// MA 0x00022450 LaunchStore::Deserialize
bool LaunchData::deserialize(std::span<const std::byte> blob, std::string* error) {
    if (blob.size() < 4 || readU32(blob, 0) != kMagic) {
        // A command line string: its text up to the first NUL, stored with
        // the NUL (OpenMA adds it when the blob has none).
        const auto end = std::find(blob.begin(), blob.end(), std::byte{0});
        std::vector<std::byte> text(blob.begin(), end);
        text.push_back(std::byte{0});
        setByHash(keyOf(kCmdKey), text);
        return true;
    }
    if (blob.size() < 8)
        return fail(error, "launch data: truncated header");
    const std::uint32_t count = readU32(blob, 4);
    std::vector<std::pair<std::uint32_t, std::span<const std::byte>>> parsed;
    std::size_t at = 8;
    for (std::uint32_t i = 0; i < count; ++i) {
        if (blob.size() - at < 8)
            return fail(error, "launch data: truncated entry header");
        const std::uint32_t key = readU32(blob, at);
        const std::uint32_t size = readU32(blob, at + 4);
        at += 8;
        if (blob.size() - at < size)
            return fail(error, "launch data: entry runs past the end");
        parsed.emplace_back(key, blob.subspan(at, size));
        at += size;
    }
    for (const auto& [key, data] : parsed)
        setByHash(key, data);
    return true;
}

} // namespace ma
