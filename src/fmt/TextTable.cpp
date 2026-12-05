#include "fmt/TextTable.h"

#include "core/File.h"
#include "fmt/ChunkIO.h"

#include <format>

namespace ma::fmt {
namespace {

bool fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
    return false;
}

} // namespace

// MA 0x21cf80 TextTable::Load
bool TextTable::load(std::span<const std::byte> file, std::string* error) {
    if (m_loaded)
        return fail(error, "text: table already loaded");
    ChunkReader reader;
    if (!reader.open(file, error))
        return false;
    if (!reader.openChunk(fourcc("TEXT")))
        return fail(error, "text: no 'TEXT' chunk");
    float version = 0.0f;
    if (!reader.findChunk(fourcc("ver "), true) || !reader.readValue(version))
        return fail(error, "text: no 'ver ' chunk");
    if (version != 1.0f)
        return fail(error, std::format("text: version {}, expected 1.0", version));
    if (!reader.findChunk(fourcc("data"), true) || !reader.chunkDataSize())
        return fail(error, "text: no 'data' chunk");
    const auto payload = reader.chunkData();
    if (!payload)
        return fail(error, "text: unreadable 'data' chunk");
    const std::span<const std::byte> data = *payload;

    // OpenMA: the original trusts every count and offset; anything outside
    // the payload is rejected here.
    if (data.size() < 16)
        return fail(error, std::format("text: 'data' of {} bytes", data.size()));
    const auto count = loadLE<std::uint32_t>(data.data());
    const auto firstId = loadLE<std::uint32_t>(data.data() + 4);
    const auto lastId = loadLE<std::uint32_t>(data.data() + 8);
    const auto table = loadLE<std::uint32_t>(data.data() + 12);
    if (table > data.size() || count > (data.size() - table) / 8)
        return fail(error, std::format("text: {} entries at {:#x} do not fit in {} bytes", count, table,
                                       data.size()));

    std::vector<std::uint32_t> order;
    std::vector<std::u16string> strings;
    std::unordered_map<std::uint32_t, std::size_t> byId;
    order.reserve(count);
    strings.reserve(count);
    byId.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::byte* entry = data.data() + table + std::size_t{i} * 8;
        const auto id = loadLE<std::uint32_t>(entry);
        const auto offset = loadLE<std::uint32_t>(entry + 4);
        std::u16string text;
        std::size_t at = offset;
        for (;;) {
            if (at + 2 > data.size())
                return fail(error, std::format("text: string {} at {:#x} runs past the data", id, offset));
            const auto c = loadLE<std::uint16_t>(data.data() + at);
            if (c == 0)
                break;
            text += static_cast<char16_t>(c);
            at += 2;
        }
        order.push_back(id);
        strings.push_back(std::move(text));
        byId[id] = strings.size() - 1; // a repeated id keeps the last string
    }
    m_count = count;
    m_firstId = firstId;
    m_lastId = lastId;
    m_order = std::move(order);
    m_strings = std::move(strings);
    m_byId = std::move(byId);
    m_loaded = true;
    return true;
}

// MA 0x21ccf0 TextTable::Find
std::optional<std::u16string_view> TextTable::find(std::uint32_t id) const {
    if (!m_loaded || id < m_firstId || id > m_lastId)
        return std::nullopt;
    const auto it = m_byId.find(id);
    if (it == m_byId.end())
        return std::nullopt;
    return std::u16string_view(m_strings[it->second]);
}

std::vector<TextTable::Entry> TextTable::entries() const {
    std::vector<Entry> out;
    out.reserve(m_order.size());
    for (std::size_t i = 0; i < m_order.size(); ++i)
        out.push_back(Entry{m_order[i], m_strings[i]});
    return out;
}

// MA 0x21c700 TextManager::GetString
std::u16string_view TextManager::getString(std::uint32_t id) const {
    for (const auto& table : m_tables)
        if (const auto text = table.find(id))
            return *text;
    return u"NULL";
}

std::string utf16ToUtf8(std::u16string_view text) {
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        std::uint32_t cp = text[i];
        if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < text.size() && text[i + 1] >= 0xDC00 &&
            text[i + 1] <= 0xDFFF) {
            cp = 0x10000 + ((cp - 0xD800) << 10) + (text[i + 1] - 0xDC00u);
            ++i;
        } else if (cp >= 0xD800 && cp <= 0xDFFF) {
            cp = 0xFFFD;
        }
        if (cp < 0x80) {
            out += static_cast<char>(cp);
        } else if (cp < 0x800) {
            out += static_cast<char>(0xC0 | (cp >> 6));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            out += static_cast<char>(0xE0 | (cp >> 12));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (cp >> 18));
            out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }
    return out;
}

} // namespace ma::fmt
