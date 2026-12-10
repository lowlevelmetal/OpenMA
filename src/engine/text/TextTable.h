#pragma once

// A loaded string table (Text\TextTable; vtable 0x32077c, 8 slots, 0x12c
// bytes): the resource the text manager makes for each .mgText file. The
// format is fmt's (fmt/TextTable.h, docs/formats/mgtext.md); this class is
// the resource around it: the file is opened through the engine's file layer
// and the table keeps the path it was loaded from.

#include "engine/core/ResourceCache.h"
#include "fmt/TextTable.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace ma::engine {

class TextTable : public CachedResource {
public:
    // The callback of forEach: an id and its string; false stops.
    using Visitor = bool (*)(std::uint32_t id, std::u16string_view text, void* context);

    // MA 0x0021d290: no data, an empty map of 100 buckets, the
    // "Text\TextResource" heap made if missing, an empty name.
    explicit TextTable(ResourceCache* owner);
    // slot 0: MA 0x0021d270 (deleting), MA 0x0021d170: the data freed.
    ~TextTable() override;

    // slot 4 (+0x10) MA 0x0021cf80 TextTable::Load: false when a table is
    // loaded already; the file is read through ChunkIO (fmt::TextTable::load);
    // on success the path is kept (strncpy, 256 characters).
    bool loadResource(const char* name) override;
    // slot 5 (+0x14) MA 0x0021d150: the data freed and the map emptied.
    // Returns true.
    bool unload() override;
    // slot 6 (+0x18) MA 0x0021cca0 (an /OPT:ICF `return false` shared by 24
    // slots): no copy.
    bool cloneResource(CachedResource** /*out*/) override { return false; }

    // MA 0x0021ccf0 TextTable::Find: the string of `id`, null when the table
    // is not loaded, the id is outside its range or it has no such id.
    const char16_t* find(std::uint32_t id) const;
    // MA 0x0021cc50: `visit` for every entry in the file's order until it
    // answers false; false (and nothing visited) for a null callback.
    bool forEach(Visitor visit, void* context) const;

    bool loaded() const { return m_table.loaded(); }
    const std::string& name() const { return m_name; }
    const fmt::TextTable& table() const { return m_table; }

private:
    fmt::TextTable m_table; // +0x14 the 'data' payload, +0x18 the id map
    std::string m_name;     // +0x2c (char[256])
};

} // namespace ma::engine
