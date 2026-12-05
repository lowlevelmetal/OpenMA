#pragma once

// Builds entity and DBNode streams byte by byte for the moe tests.

#include "core/Crc32.h"
#include "moe/DBNodeStream.h"
#include "moe/EntityStream.h"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace ma::moe::test {

class Bytes {
public:
    Bytes& u32(std::uint32_t v) {
        for (int i = 0; i < 4; ++i)
            m_data.push_back(static_cast<std::byte>((v >> (8 * i)) & 0xFFu));
        return *this;
    }
    Bytes& u8(std::uint8_t v) {
        m_data.push_back(static_cast<std::byte>(v));
        return *this;
    }
    Bytes& f32(float v) { return u32(std::bit_cast<std::uint32_t>(v)); }
    Bytes& raw(std::string_view s) {
        for (char c : s)
            m_data.push_back(static_cast<std::byte>(c));
        return *this;
    }
    Bytes& bytes(const std::vector<std::byte>& b) {
        m_data.insert(m_data.end(), b.begin(), b.end());
        return *this;
    }
    const std::vector<std::byte>& data() const { return m_data; }
    std::size_t size() const { return m_data.size(); }

private:
    std::vector<std::byte> m_data;
};

inline std::uint32_t key(std::string_view name) {
    return crc32::hashString(name);
}

// Entity stream pieces.
inline Bytes& entityHeader(Bytes& b, std::uint32_t count, std::uint32_t rootUid, std::uint32_t version = 1) {
    return b.u32(kEntityStreamMagic).u32(version).u32(count).u32(1).u32(rootUid);
}
inline Bytes& entity(Bytes& b, std::uint32_t classId, std::uint32_t propertyCount) {
    return b.u32(kEntityRecordMagic).u32(propertyCount).u32(classId);
}
inline Bytes& prop(Bytes& b, std::uint32_t type, std::uint32_t keyHash, std::uint32_t size) {
    return b.u32(kEntityPropertyMagic).u32(type).u32(keyHash).u32(size);
}
inline Bytes& propU32(Bytes& b, std::string_view name, std::uint32_t v, std::uint32_t type = 6) {
    return prop(b, type, key(name), 4).u32(v);
}
inline Bytes& propString(Bytes& b, std::string_view name, std::string_view s) {
    // Moe streams store the terminating NUL.
    return prop(b, 9, key(name), static_cast<std::uint32_t>(s.size() + 1)).raw(s).u8(0);
}

// DBNode stream pieces.
inline Bytes& dbHeader(Bytes& b, std::uint32_t count, std::uint32_t streamType) {
    return b.u32(kDBNodeStreamMagic).u32(count).u32(streamType).u32(0);
}
inline Bytes& dbObject(Bytes& b, std::uint32_t classId, std::uint32_t propertyCount) {
    return b.u32(kDBNodeRecordMagic).u32(propertyCount).u32(classId);
}
inline Bytes& dbProp(Bytes& b, std::uint32_t keyHash, std::uint32_t size, std::uint32_t type) {
    return b.u32(kDBNodePropertyMagic).u32(keyHash).u32(size).u32(type);
}

} // namespace ma::moe::test
