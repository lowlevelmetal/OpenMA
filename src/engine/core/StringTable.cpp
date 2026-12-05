#include "engine/core/StringTable.h"

#include "core/Crc32.h"
#include "engine/core/Memory.h"

#include <cstring>
#include <string>

namespace ma::engine {

// MA 0x000282b0
StringTable::StringTable() {
    init(0x40000, nullptr);
}

// MA 0x00028310
StringTable::StringTable(std::uint32_t capacity, mem::Heap* heap) {
    init(capacity, heap);
}

StringTable::~StringTable() {
    mem::free(m_buffer);
    mem::free(m_crcTable);
}

// MA 0x00027d50
void StringTable::init(std::uint32_t capacity, mem::Heap* heap) {
    if (!heap) {
        if (!mem::findHeap("mgCore\\StringResource", &m_heap))
            mem::createHeap(0x7fffffff, "mgCore\\StringResource", &m_heap);
    } else {
        m_heap = heap;
    }
    m_crcTable = mem::alloc(0x408, m_heap);
    m_buffer = static_cast<char*>(mem::alloc(capacity, m_heap));
    if (m_buffer && capacity >= 4)
        std::memcpy(m_buffer, "MGI", 4);
    m_capacity = capacity;
    m_used = 4;
}

// MA 0x00027e10
const char* StringTable::at(std::int32_t offset) const {
    if (offset > 0 && offset < static_cast<std::int32_t>(m_used))
        return m_buffer + offset;
    return nullptr;
}

// MA 0x00027e30
std::int32_t StringTable::find(std::uint32_t crc) const {
    const auto it = m_offsets.find(crc);
    return it != m_offsets.end() ? it->second : 0;
}

// MA 0x00028160
std::int32_t StringTable::add(const char* text) {
    if (!text)
        return 0;
    const std::size_t length = std::strlen(text);
    const std::uint32_t crc = crc32::hashString(std::string_view(text, length));
    if (const std::int32_t found = find(crc))
        return found;
    const auto needed = static_cast<std::uint32_t>(m_used + length + 1);
    // OpenMA: the text may be in this pool (addFrom itself), which growing
    // moves; the original copies from the freed pool then.
    std::string moved;
    bool copied = false;
    // OpenMA: the original grows once, by 0x10000, and would overrun the pool
    // with a longer string.
    while (static_cast<std::int32_t>(m_capacity) < static_cast<std::int32_t>(needed)) {
        if (!copied) {
            moved.assign(text, length);
            copied = true;
        }
        m_capacity += 0x10000;
        m_buffer = static_cast<char*>(m_buffer ? mem::reallocate(m_capacity, m_buffer)
                                               : mem::alloc(m_capacity, m_heap));
    }
    if (!m_buffer)
        return 0;
    if (copied)
        text = moved.c_str();
    const auto offset = static_cast<std::int32_t>(m_used);
    std::memcpy(m_buffer + offset, text, length + 1);
    m_offsets[crc] = offset;
    m_used = (needed + 3) & ~3u;
    return offset;
}

// MA 0x00028210 (named StringTable::GetAt)
std::int32_t StringTable::addFrom(std::int32_t offset, const StringTable& other) {
    return add(other.at(offset));
}

} // namespace ma::engine
