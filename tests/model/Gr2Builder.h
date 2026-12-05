#pragma once

// Builds small Granny 2 files in memory for the model tests: one data
// section (and optionally empty ones after it), its relocation table, the
// revision-6 header and the CRC, laid out as the retail files are.

#include "core/Crc32.h"
#include "model/Gr2File.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace ma::test {

class Gr2Builder {
public:
    struct Member {
        model::MemberType type;
        std::string_view name;
        std::optional<std::uint32_t> referenceType; // offset of a type in the section
        std::int32_t arrayWidth = 0;
    };

    // Bytes at the end of the section, zeroed, 4-aligned.
    std::uint32_t alloc(std::size_t size) {
        while (m_data.size() % 4)
            m_data.push_back(std::byte{0});
        const auto at = static_cast<std::uint32_t>(m_data.size());
        m_data.resize(m_data.size() + size);
        return at;
    }

    void u32(std::uint32_t at, std::uint32_t v) { std::memcpy(m_data.data() + at, &v, 4); }
    void i32(std::uint32_t at, std::int32_t v) { std::memcpy(m_data.data() + at, &v, 4); }
    void f32(std::uint32_t at, float v) { std::memcpy(m_data.data() + at, &v, 4); }
    void floats(std::uint32_t at, std::initializer_list<float> v) {
        for (float f : v) {
            f32(at, f);
            at += 4;
        }
    }

    // A pointer at `at` to `target` in section `section`.
    void pointer(std::uint32_t at, std::uint32_t target, std::uint32_t section = 0) {
        m_relocations.push_back({at, section, target});
    }

    std::uint32_t string(std::string_view s) {
        const std::uint32_t at = alloc(s.size() + 1);
        std::memcpy(m_data.data() + at, s.data(), s.size());
        return at;
    }

    // A String member's pointer.
    void stringMember(std::uint32_t at, std::string_view s) { pointer(at, string(s)); }

    // A type definition: the member records and the End record.
    std::uint32_t type(std::initializer_list<Member> members) {
        const std::uint32_t at = alloc(32 * (members.size() + 1));
        std::uint32_t rec = at;
        for (const Member& m : members) {
            u32(rec, static_cast<std::uint32_t>(m.type));
            if (!m.name.empty())
                stringMember(rec + 4, m.name);
            if (m.referenceType)
                pointer(rec + 8, *m.referenceType);
            i32(rec + 12, m.arrayWidth);
            rec += 32;
        }
        return at;
    }

    // An array of floats for a ReferenceToArray member at `at`.
    void floatArray(std::uint32_t at, const std::vector<float>& values) {
        i32(at, static_cast<std::int32_t>(values.size()));
        if (values.empty())
            return;
        const std::uint32_t data = alloc(4 * values.size());
        for (std::size_t i = 0; i < values.size(); ++i)
            f32(data + static_cast<std::uint32_t>(4 * i), values[i]);
        pointer(at + 4, data);
    }

    std::vector<std::byte>& data() { return m_data; }

    // The whole file. `emptySections` empty sections follow the data one.
    std::vector<std::byte> build(std::uint32_t rootType, std::uint32_t rootObject,
                                 std::uint32_t typeTag = model::kGr2TypeTag, int emptySections = 5) const {
        const std::uint32_t sectionCount = 1 + static_cast<std::uint32_t>(emptySections);
        const std::uint32_t headerSize = 0x58 + 44 * sectionCount;
        const std::uint32_t relocBytes = 12 * static_cast<std::uint32_t>(m_relocations.size());
        const std::uint32_t dataOffset = headerSize + relocBytes;
        const std::uint32_t total = dataOffset + static_cast<std::uint32_t>(m_data.size());
        std::vector<std::byte> f(total);
        auto put = [&f](std::size_t at, std::uint32_t v) { std::memcpy(f.data() + at, &v, 4); };
        static constexpr std::uint8_t kMagic[16] = {0xB8, 0x67, 0xB0, 0xCA, 0xF8, 0x6D, 0xB1, 0x0F,
                                                    0x84, 0x72, 0x8C, 0x7E, 0x5E, 0x19, 0x00, 0x1E};
        std::memcpy(f.data(), kMagic, 16);
        put(0x10, headerSize);
        put(0x14, 0);
        put(0x20, model::kGr2Version);
        put(0x24, total);
        put(0x2C, 0x38);
        put(0x30, sectionCount);
        put(0x34, 0);
        put(0x38, rootType);
        put(0x3C, 0);
        put(0x40, rootObject);
        put(0x44, typeTag);
        for (std::uint32_t s = 0; s < sectionCount; ++s) {
            const std::size_t h = 0x58 + 44 * s;
            const bool full = s == 0;
            put(h + 0x04, full ? dataOffset : total);
            put(h + 0x08, full ? static_cast<std::uint32_t>(m_data.size()) : 0);
            put(h + 0x0C, full ? static_cast<std::uint32_t>(m_data.size()) : 0);
            put(h + 0x10, 4);
            put(h + 0x1C, full ? headerSize : total);
            put(h + 0x20, full ? static_cast<std::uint32_t>(m_relocations.size()) : 0);
            put(h + 0x24, total);
        }
        for (std::size_t r = 0; r < m_relocations.size(); ++r)
            for (std::size_t k = 0; k < 3; ++k)
                put(headerSize + 12 * r + 4 * k, m_relocations[r][k]);
        std::memcpy(f.data() + dataOffset, m_data.data(), m_data.size());
        put(0x28, crc32::zlibCrc32(std::span<const std::byte>(f).subspan(model::kGr2CrcStart)));
        return f;
    }

private:
    std::vector<std::byte> m_data;
    std::vector<std::array<std::uint32_t, 3>> m_relocations;
};

} // namespace ma::test
