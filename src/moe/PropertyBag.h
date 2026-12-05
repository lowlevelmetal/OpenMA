#pragma once

// Property bags: a map from the CRC-32 of a key to a Variant. Every entity
// stream record is one PropertyBag; every DBNode stream record is one
// DBPropertyBag. Classes read their fields with get(key, default), where the
// default holds the field's current value, so missing keys keep it.

#include "moe/Variant.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace ma::moe {

// The Moe bag (entity streams).
class PropertyBag {
public:
    struct Entry {
        std::uint32_t hash;
        Variant value;
    };

    // MA 0x0006f450 MoeHash::HashName: the engine CRC-32 over the key's bytes
    // (case-sensitive; an empty key hashes to the seed 0xFFFFFFFF).
    static std::uint32_t hashKey(std::string_view key);

    // MA 0x00071760 PropertyBag::Get: the stored value or `fallback`. The
    // reference is to the bag's value or to `fallback`.
    const Variant& get(std::string_view key, const Variant& fallback) const;
    // MA 0x000717c0 PropertyBag::GetByHash.
    const Variant& getByHash(std::uint32_t hash, const Variant& fallback) const;
    const Variant* find(std::uint32_t hash) const;

    // MA 0x000718f0 PropertyBag::Set and MA 0x0006fc50 PropertyBag::SetByHash.
    // Both insert through MA 0x0006fb70 PropertyBag::Insert, which keeps an
    // existing entry: a key already present is NOT replaced. Returns whether
    // the value was inserted.
    bool set(std::string_view key, Variant value);
    bool setByHash(std::uint32_t hash, Variant value);

    std::size_t size() const { return m_entries.size(); }
    bool empty() const { return m_entries.empty(); }
    // Entries in insertion order (the original's hash map iterates by bucket;
    // nothing the port reads depends on the order).
    const std::vector<Entry>& entries() const { return m_entries; }

private:
    std::vector<Entry> m_entries;
    std::unordered_map<std::uint32_t, std::size_t> m_index;
};

// The DBNode bag (DBNode streams: .ggf, .cbx). An ordered map, as the
// original's.
class DBPropertyBag {
public:
    // MA 0x0001d110 HashName(name, case-sensitive): 0 for an empty name, else
    // the engine CRC-32.
    static std::uint32_t hashKey(std::string_view name);

    // MA 0x0002d3d0 DBPropertyBag::Get.
    const Variant& get(std::string_view name, const Variant& fallback) const;
    const Variant& getByHash(std::uint32_t hash, const Variant& fallback) const;
    const Variant* find(std::uint32_t hash) const;

    // MA 0x0002d6b0 DBPropertyBag::Set and MA 0x0002d5f0 DBPropertyBag::SetByHash:
    // replaces an existing entry (unlike the Moe bag), else inserts.
    void set(std::string_view name, Variant value);
    void setByHash(std::uint32_t hash, Variant value);

    std::size_t size() const { return m_entries.size(); }
    bool empty() const { return m_entries.empty(); }
    // Entries in ascending hash order.
    const std::map<std::uint32_t, Variant>& entries() const { return m_entries; }

private:
    std::map<std::uint32_t, Variant> m_entries;
};

} // namespace ma::moe
