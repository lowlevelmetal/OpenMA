#pragma once

// String tables (.mgText, Text\<Language>\*.mgText in text.mgf). A ChunkIO
// file with a 'TEXT' chunk: 'ver ' (f32 1.0), 'data' and 'tuse' (editor
// bookkeeping the game never reads). 'data' holds {u32 count, u32 firstId,
// u32 lastId, u32 tableOffset}, `count` {u32 id, u32 offset} pairs at
// tableOffset, and NUL-terminated UTF-16LE strings, every offset relative to
// the payload. Format notes: docs/formats/mgtext.md.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace ma::fmt {

class TextTable {
public:
    // MA 0x21cf80 TextTable::Load.
    bool load(std::span<const std::byte> file, std::string* error = nullptr);

    // MA 0x21ccf0 TextTable::Find: the string for `id` when firstId <= id <=
    // lastId and the table has it.
    std::optional<std::u16string_view> find(std::uint32_t id) const;

    std::uint32_t count() const { return m_count; }
    std::uint32_t firstId() const { return m_firstId; }
    std::uint32_t lastId() const { return m_lastId; }
    bool loaded() const { return m_loaded; }

    // The entries in file order (an id listed twice keeps the last string,
    // as the original's map insertion does).
    struct Entry {
        std::uint32_t id;
        std::u16string_view text;
    };
    std::vector<Entry> entries() const;

private:
    bool m_loaded = false;
    std::uint32_t m_count = 0;
    std::uint32_t m_firstId = 0;
    std::uint32_t m_lastId = 0;
    std::vector<std::uint32_t> m_order;                    // ids in file order
    std::vector<std::u16string> m_strings;                 // one per entry
    std::unordered_map<std::uint32_t, std::size_t> m_byId; // id -> index into m_strings
};

// The text manager's lookup over the loaded tables (MA 0x21c700
// TextManager::GetString): the first table, in load order, that has the id;
// u"NULL" when none has.
class TextManager {
public:
    // MA 0x21c900 TextManager::LoadTable appends the table it loaded
    // (Text\<Language>\<file>; the path is the caller's).
    void addTable(TextTable table) { m_tables.push_back(std::move(table)); }
    void clear() { m_tables.clear(); }

    std::u16string_view getString(std::uint32_t id) const;
    const std::vector<TextTable>& tables() const { return m_tables; }

private:
    std::vector<TextTable> m_tables;
};

// UTF-16 (as the tables store it; unpaired surrogates become U+FFFD) to UTF-8.
std::string utf16ToUtf8(std::u16string_view text);

} // namespace ma::fmt
