#pragma once

// mgCore's string table (MA 0x00027d50-0x00028370; 0x28 bytes): a pool of
// NUL-terminated strings, each stored once and named by its offset in the
// pool. The pool starts with "MGI\0", so offset 0 means no string; strings
// are kept 4-aligned. A hash map from the string's CRC-32 to its offset
// finds a string already stored.
//
// Its only user is the file manager's directory-tree mode (the names of the
// directory nodes), which the retail game never enables (vfs record:
// FileManager::InitPools(false) at 0x000c7710), so retail never builds one.

#include <cstdint>
#include <string_view>
#include <unordered_map>

namespace ma::engine {

namespace mem {
struct Heap;
}

class StringTable {
public:
    // MA 0x000282b0: a 256 KiB pool in "mgCore\StringResource".
    StringTable();
    // MA 0x00028310 (named StringTable::StringTable): a pool of `capacity`
    // bytes charged to `heap`, "mgCore\StringResource" when null (made if
    // missing); both go through MA 0x00027d50.
    StringTable(std::uint32_t capacity, mem::Heap* heap);
    // OpenMA: frees the pool (no destructor of the original is known).
    ~StringTable();
    StringTable(const StringTable&) = delete;
    StringTable& operator=(const StringTable&) = delete;

    // MA 0x00028160: the offset of the string, stored first if it is not
    // (found by CRC-32 of its bytes from the seed, case-sensitive). The pool
    // grows by 0x10000 bytes when the string does not fit. 0 for null.
    std::int32_t add(const char* text);
    // MA 0x00028210 (named StringTable::GetAt): add() of the string at an
    // offset of another table (null when out of its range).
    std::int32_t addFrom(std::int32_t offset, const StringTable& other);
    // MA 0x00027e10: the string at an offset; null unless 0 < offset < used.
    const char* at(std::int32_t offset) const;
    // MA 0x00027e30: the offset stored for a CRC, 0 when none.
    std::int32_t find(std::uint32_t crc) const;

    std::uint32_t used() const { return m_used; }         // +0x0c
    std::uint32_t capacity() const { return m_capacity; } // +0x10
    mem::Heap* heap() const { return m_heap; }            // +0x00

private:
    // MA 0x00027d50
    void init(std::uint32_t capacity, mem::Heap* heap);

    mem::Heap* m_heap = nullptr;  // +0x00
    void* m_crcTable = nullptr;   // +0x04, the 0x408-byte CRC table (only charged: the port hashes with core)
    char* m_buffer = nullptr;     // +0x08
    std::uint32_t m_used = 0;     // +0x0c
    std::uint32_t m_capacity = 0; // +0x10
    // +0x14: hash_map<uint32 crc, int offset>, 100 buckets (MA 0x00028050,
    // MA 0x00027fb0 insert); nothing iterates it.
    std::unordered_map<std::uint32_t, std::int32_t> m_offsets;
};

} // namespace ma::engine
