#include "model/Gr2File.h"

#include "core/Crc32.h"
#include "core/File.h"

#include <algorithm>
#include <format>
#include <map>
#include <set>
#include <utility>

namespace ma::model {
namespace {

// MA 0x72660 Granny::CheckFileMagic compares the first 16 bytes with these
// (0x2ee30c, and the byte-swapped form at 0x2ee32c, after which the runtime
// swaps the file's words).
constexpr std::array<std::uint8_t, 16> kMagic = {0xB8, 0x67, 0xB0, 0xCA, 0xF8, 0x6D, 0xB1, 0x0F,
                                                 0x84, 0x72, 0x8C, 0x7E, 0x5E, 0x19, 0x00, 0x1E};
constexpr std::array<std::uint8_t, 16> kSwappedMagic = {0xCA, 0xB0, 0x67, 0xB8, 0x0F, 0xB1, 0x6D, 0xF8,
                                                        0x7E, 0x8C, 0x72, 0x84, 0x1E, 0x00, 0x19, 0x5E};

constexpr std::size_t kMagicBlockSize = 0x20;
constexpr std::size_t kHeaderSize = 0x38; // revision 6
constexpr std::size_t kSectionHeaderSize = 44;
constexpr std::size_t kRelocationSize = 12;
constexpr std::size_t kMemberRecordSize = 32;
constexpr std::size_t kMaxMembers = 4096;
constexpr std::uint32_t kMaxSections = 1024;
// Types nested inline deeper than this have no size. The runtime recurses
// without a limit (MA 0x72870); the retail files nest two deep, and a
// limit keeps a malformed chain of inline types from exhausting the stack.
constexpr std::size_t kMaxInlineDepth = 256;

struct MemberTypeInfo {
    std::string_view name;
    std::uint32_t size;
};

// The runtime's table at 0x348700: per member type, its name and the bytes
// one element takes.
constexpr std::array<MemberTypeInfo, kMemberTypeCount> kMemberTypes = {{
    {"EndMember", 0},
    {"InlineMember", 0},
    {"ReferenceMember", 4},
    {"ReferenceToArrayMember", 8},
    {"ArrayOfReferencesMember", 8},
    {"VariantReferenceMember", 8},
    {"SwitchableTypeMember", 8},
    {"ReferenceToVariantArrayMember", 12},
    {"StringMember", 4},
    {"TransformMember", 0x44},
    {"Real32Member", 4},
    {"Int8Member", 1},
    {"UInt8Member", 1},
    {"BinormalInt8Member", 1},
    {"NormalUInt8Member", 1},
    {"Int16Member", 2},
    {"UInt16Member", 2},
    {"BinormalInt16Member", 2},
    {"NormalUInt16Member", 2},
    {"Int32Member", 4},
    {"UInt32Member", 4},
}};

void fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
}

bool rangeOk(std::uint64_t offset, std::uint64_t size, std::uint64_t total) {
    return offset <= total && size <= total - offset;
}

std::uint32_t le32(std::span<const std::byte> bytes, std::size_t offset) {
    return loadLE<std::uint32_t>(bytes.data() + offset);
}

bool magicIs(std::span<const std::byte> bytes, const std::array<std::uint8_t, 16>& magic) {
    for (std::size_t i = 0; i < magic.size(); ++i)
        if (static_cast<std::uint8_t>(bytes[i]) != magic[i])
            return false;
    return true;
}

} // namespace

std::string_view memberTypeName(MemberType type) {
    const auto index = static_cast<std::uint32_t>(type);
    return index < kMemberTypeCount ? kMemberTypes[index].name : std::string_view("?");
}

std::uint32_t memberUnitSize(MemberType type) {
    const auto index = static_cast<std::uint32_t>(type);
    return index < kMemberTypeCount ? kMemberTypes[index].size : 0;
}

// MA 0x76e30 Granny::granny_file::fn_76e30 (via 0x76bf0, 0x76ac0
// ReadFileHeader, 0x76760 and 0x76940): read the header, then every section,
// then every section's relocations.
std::optional<Gr2File> Gr2File::parse(std::span<const std::byte> bytes, std::string* error) {
    if (bytes.size() < kMagicBlockSize + kHeaderSize) {
        fail(error, std::format("gr2: file of {} bytes is too short for a header", bytes.size()));
        return std::nullopt;
    }
    if (magicIs(bytes, kSwappedMagic)) {
        fail(error, "gr2: byte-swapped (big-endian) files are not supported");
        return std::nullopt;
    }
    if (!magicIs(bytes, kMagic)) {
        fail(error, "gr2: not a Granny file (bad magic)");
        return std::nullopt;
    }

    Gr2File file;
    Gr2Header& h = file.m_header;
    std::copy_n(bytes.begin(), 16, h.magic.begin());
    h.headerSize = le32(bytes, 0x10);
    h.headerFormat = le32(bytes, 0x14);
    if (h.headerFormat != 0) {
        // MA 0x76ac0 Granny::ReadFileHeader: "File has an unrecognized header
        // format".
        fail(error, std::format("gr2: unrecognized header format {}", h.headerFormat));
        return std::nullopt;
    }
    const std::size_t hb = kMagicBlockSize;
    h.version = le32(bytes, hb + 0x00);
    h.totalSize = le32(bytes, hb + 0x04);
    h.crc = le32(bytes, hb + 0x08);
    h.sectionArrayOffset = le32(bytes, hb + 0x0C);
    h.sectionCount = le32(bytes, hb + 0x10);
    h.rootType = {le32(bytes, hb + 0x14), le32(bytes, hb + 0x18)};
    h.rootObject = {le32(bytes, hb + 0x1C), le32(bytes, hb + 0x20)};
    h.typeTag = le32(bytes, hb + 0x24);
    for (std::size_t i = 0; i < 4; ++i)
        h.extraTags[i] = le32(bytes, hb + 0x28 + 4 * i);

    // The runtime only warns about another revision (MA 0x76bf0
    // Granny::granny_file::fn_76bf0) and reads it with the revision-6
    // layout; OpenMA reads revision 6 only.
    if (h.version != kGr2Version) {
        fail(error, std::format("gr2: file format revision {} (OpenMA reads {})", h.version, kGr2Version));
        return std::nullopt;
    }
    if (h.totalSize > bytes.size() || h.totalSize < kGr2CrcStart) {
        fail(error,
             std::format("gr2: total size {} does not fit the file of {} bytes", h.totalSize, bytes.size()));
        return std::nullopt;
    }
    const std::span<const std::byte> data = bytes.first(h.totalSize);
    file.m_computedCrc = crc32::zlibCrc32(data.subspan(kGr2CrcStart));

    if (h.sectionCount > kMaxSections ||
        !rangeOk(hb + std::uint64_t{h.sectionArrayOffset}, std::uint64_t{h.sectionCount} * kSectionHeaderSize,
                 data.size())) {
        fail(error, std::format("gr2: section table ({} sections at {:#x}) outside the file", h.sectionCount,
                                hb + h.sectionArrayOffset));
        return std::nullopt;
    }
    file.m_sections.resize(h.sectionCount);
    file.m_data.resize(h.sectionCount);
    file.m_relocations.resize(h.sectionCount);
    for (std::uint32_t s = 0; s < h.sectionCount; ++s) {
        const std::size_t at = hb + h.sectionArrayOffset + s * kSectionHeaderSize;
        Gr2Section& sec = file.m_sections[s];
        sec.compression = le32(data, at + 0x00);
        sec.dataOffset = le32(data, at + 0x04);
        sec.dataSize = le32(data, at + 0x08);
        sec.expandedSize = le32(data, at + 0x0C);
        sec.alignment = le32(data, at + 0x10);
        sec.first16Bit = le32(data, at + 0x14);
        sec.first8Bit = le32(data, at + 0x18);
        sec.relocationsOffset = le32(data, at + 0x1C);
        sec.relocationCount = le32(data, at + 0x20);
        sec.mixedMarshallingOffset = le32(data, at + 0x24);
        sec.mixedMarshallingCount = le32(data, at + 0x28);
    }

    // MA 0x76760 Granny::granny_file::fn_76760: an empty section (expanded
    // size 0) gets no memory; an uncompressed one is read into a buffer of
    // its expanded size. The runtime links an Oodle0 decoder; no retail file
    // uses compression. The buffers together may not be larger than the
    // file: uncompressed sections' data are in it (OpenMA's bound on what a
    // file can make it allocate; the retail sections fill at most 94% of
    // their files).
    std::uint64_t expandedTotal = 0;
    for (std::uint32_t s = 0; s < h.sectionCount; ++s) {
        const Gr2Section& sec = file.m_sections[s];
        if (sec.expandedSize == 0)
            continue;
        if (sec.compression != 0) {
            fail(error, std::format("gr2: section {} is compressed (type {}), which is not supported", s,
                                    sec.compression));
            return std::nullopt;
        }
        const std::uint32_t copied = std::min(sec.dataSize, sec.expandedSize);
        expandedTotal += sec.expandedSize;
        if (!rangeOk(sec.dataOffset, copied, data.size()) || expandedTotal > data.size()) {
            fail(error, std::format("gr2: section {} data ({} bytes at {:#x}) outside the file", s,
                                    sec.expandedSize, sec.dataOffset));
            return std::nullopt;
        }
        auto& buffer = file.m_data[s];
        buffer.assign(sec.expandedSize, std::byte{0});
        std::copy_n(data.begin() + sec.dataOffset, copied, buffer.begin());
    }

    // MA 0x76940 Granny::granny_file::fn_76940 and 0x72730: each relocation
    // stores, at its offset in the section, the address of its target
    // section plus the target offset, or null when the target section has no
    // memory. Mixed marshalling (0x72780) only matters for byte-swapped files.
    for (std::uint32_t s = 0; s < h.sectionCount; ++s) {
        const Gr2Section& sec = file.m_sections[s];
        if (sec.relocationCount == 0)
            continue;
        if (sec.relocationCount > data.size() / kRelocationSize ||
            !rangeOk(sec.relocationsOffset, std::uint64_t{sec.relocationCount} * kRelocationSize,
                     data.size())) {
            fail(error, std::format("gr2: section {} relocation table ({} entries at {:#x}) outside the file",
                                    s, sec.relocationCount, sec.relocationsOffset));
            return std::nullopt;
        }
        auto& relocs = file.m_relocations[s];
        relocs.reserve(sec.relocationCount);
        for (std::uint32_t r = 0; r < sec.relocationCount; ++r) {
            const std::size_t at = sec.relocationsOffset + r * kRelocationSize;
            const std::uint32_t offset = le32(data, at);
            const std::uint32_t targetSection = le32(data, at + 4);
            const std::uint32_t targetOffset = le32(data, at + 8);
            if (!rangeOk(offset, 4, file.m_data[s].size())) {
                fail(error, std::format("gr2: relocation {} of section {} patches offset {:#x} outside it", r,
                                        s, offset));
                return std::nullopt;
            }
            if (targetSection >= h.sectionCount) {
                fail(error, std::format("gr2: relocation {} of section {} targets section {} of {}", r, s,
                                        targetSection, h.sectionCount));
                return std::nullopt;
            }
            const bool null = file.m_data[targetSection].empty();
            if (!null && targetOffset > file.m_data[targetSection].size()) {
                fail(error,
                     std::format("gr2: relocation {} of section {} targets {:#x} past the end of section {}",
                                 r, s, targetOffset, targetSection));
                return std::nullopt;
            }
            relocs.push_back({offset, {targetSection, targetOffset}, null});
        }
        std::ranges::stable_sort(relocs, {}, &Relocation::offset);
        // The runtime applies relocations in order, so a later one patching
        // the same place wins.
        std::size_t kept = 0;
        for (std::size_t i = 0; i < relocs.size(); ++i)
            if (i + 1 == relocs.size() || relocs[i + 1].offset != relocs[i].offset)
                relocs[kept++] = relocs[i];
        relocs.resize(kept);
    }

    if (!file.contains(h.rootObject, 1) || !file.contains(h.rootType, kMemberRecordSize)) {
        fail(error, "gr2: root object or root type outside the loaded sections");
        return std::nullopt;
    }
    return file;
}

std::size_t Gr2File::relocationCount() const {
    std::size_t n = 0;
    for (const auto& r : m_relocations)
        n += r.size();
    return n;
}

bool Gr2File::contains(Gr2Ref at, std::uint64_t size) const {
    return at.section < m_data.size() && rangeOk(at.offset, size, m_data[at.section].size());
}

std::span<const std::byte> Gr2File::bytes(Gr2Ref at, std::size_t size) const {
    if (!contains(at, size))
        return {};
    return std::span<const std::byte>(m_data[at.section]).subspan(at.offset, size);
}

namespace {
template <class T>
std::optional<T> readValue(const Gr2File& f, Gr2Ref at) {
    const auto b = f.bytes(at, sizeof(T));
    if (b.size() != sizeof(T))
        return std::nullopt;
    return loadLE<T>(b.data());
}
} // namespace

std::optional<std::uint8_t> Gr2File::u8(Gr2Ref at) const {
    return readValue<std::uint8_t>(*this, at);
}
std::optional<std::int8_t> Gr2File::i8(Gr2Ref at) const {
    return readValue<std::int8_t>(*this, at);
}
std::optional<std::uint16_t> Gr2File::u16(Gr2Ref at) const {
    return readValue<std::uint16_t>(*this, at);
}
std::optional<std::int16_t> Gr2File::i16(Gr2Ref at) const {
    return readValue<std::int16_t>(*this, at);
}
std::optional<std::uint32_t> Gr2File::u32(Gr2Ref at) const {
    return readValue<std::uint32_t>(*this, at);
}
std::optional<std::int32_t> Gr2File::i32(Gr2Ref at) const {
    return readValue<std::int32_t>(*this, at);
}
std::optional<float> Gr2File::f32(Gr2Ref at) const {
    return readValue<float>(*this, at);
}

std::optional<Gr2Ref> Gr2File::pointer(Gr2Ref at) const {
    if (!contains(at, 4))
        return std::nullopt;
    const auto& relocs = m_relocations[at.section];
    const auto it = std::ranges::lower_bound(relocs, at.offset, {}, &Relocation::offset);
    if (it == relocs.end() || it->offset != at.offset || it->null)
        return std::nullopt;
    return it->target;
}

std::optional<std::string_view> Gr2File::cString(Gr2Ref at) const {
    if (at.section >= m_data.size() || at.offset >= m_data[at.section].size())
        return std::nullopt;
    const auto& sec = m_data[at.section];
    const auto begin = sec.begin() + at.offset;
    const auto end = std::find(begin, sec.end(), std::byte{0});
    if (end == sec.end())
        return std::nullopt;
    return std::string_view(reinterpret_cast<const char*>(sec.data()) + at.offset,
                            static_cast<std::size_t>(end - begin));
}

std::optional<std::string_view> Gr2File::string(Gr2Ref at) const {
    const auto target = pointer(at);
    if (!target)
        return std::nullopt;
    return cString(*target);
}

bool Gr2File::members(Gr2Ref type, std::vector<Gr2Member>& out, std::string* error) const {
    out.clear();
    for (std::size_t i = 0;; ++i) {
        if (i >= kMaxMembers) {
            fail(error, std::format("gr2: type at {}:{:#x} has more than {} members", type.section,
                                    type.offset, kMaxMembers));
            return false;
        }
        const Gr2Ref rec = type + static_cast<std::uint32_t>(i * kMemberRecordSize);
        if (rec.offset < type.offset || !contains(rec, kMemberRecordSize)) {
            fail(error,
                 std::format("gr2: member record at {}:{:#x} outside its section", rec.section, rec.offset));
            return false;
        }
        Gr2Member m;
        m.type = static_cast<MemberType>(*u32(rec));
        if (m.type == MemberType::End)
            return true;
        if (static_cast<std::uint32_t>(m.type) >= kMemberTypeCount) {
            fail(error, std::format("gr2: member record at {}:{:#x} has unknown member type {}", rec.section,
                                    rec.offset, static_cast<std::uint32_t>(m.type)));
            return false;
        }
        if (pointer(rec + 4))
            m.name = string(rec + 4).value_or(std::string_view{});
        m.referenceType = pointer(rec + 8);
        m.arrayWidth = *i32(rec + 12);
        for (std::uint32_t k = 0; k < 3; ++k)
            m.extra[k] = *u32(rec + 16 + 4 * k);
        m.record = rec;
        out.push_back(m);
    }
}

// Type sizes computed so far in one top-level query, and the types whose
// size is being computed (a type that contains itself inline has no size).
struct Gr2File::SizeMemo {
    std::map<Gr2Ref, std::optional<std::uint32_t>> done;
    std::set<Gr2Ref> open;
};

std::optional<std::uint32_t> Gr2File::typeSize(Gr2Ref type) const {
    SizeMemo memo;
    return typeSize(type, memo);
}

std::optional<std::uint32_t> Gr2File::memberSize(const Gr2Member& member) const {
    SizeMemo memo;
    return memberSize(member, memo);
}

bool Gr2File::memberSizes(std::span<const Gr2Member> members, std::vector<std::uint32_t>& out) const {
    SizeMemo memo;
    out.clear();
    for (const Gr2Member& m : members) {
        const auto size = memberSize(m, memo);
        if (!size)
            return false;
        out.push_back(*size);
    }
    return true;
}

// MA 0x72870 Granny::granny_file_info::fn_72870: the sum of the member sizes.
std::optional<std::uint32_t> Gr2File::typeSize(Gr2Ref type, SizeMemo& memo) const {
    if (const auto it = memo.done.find(type); it != memo.done.end())
        return it->second;
    if (memo.open.size() >= kMaxInlineDepth || !memo.open.insert(type).second)
        return std::nullopt;
    std::optional<std::uint32_t> result;
    std::vector<Gr2Member> ms;
    if (members(type, ms)) {
        std::uint64_t size = 0;
        bool ok = true;
        for (const auto& m : ms) {
            const auto s = memberSize(m, memo);
            if (!s || (size += *s) > 0xFFFFFFFFu) {
                ok = false;
                break;
            }
        }
        if (ok)
            result = static_cast<std::uint32_t>(size);
    }
    memo.open.erase(type);
    memo.done.emplace(type, result);
    return result;
}

// MA 0x72a70 Granny::granny_file_info::fn_72a70: an inline member is its
// type's size (the array width is not applied); any other member is its unit
// size times max(width, 1) (0x72940).
std::optional<std::uint32_t> Gr2File::memberSize(const Gr2Member& member, SizeMemo& memo) const {
    if (member.type == MemberType::Inline) {
        if (!member.referenceType)
            return 0u;
        return typeSize(*member.referenceType, memo);
    }
    if (member.arrayWidth < 0)
        return std::nullopt;
    const std::uint64_t width = member.arrayWidth == 0 ? 1 : static_cast<std::uint32_t>(member.arrayWidth);
    const std::uint64_t size = width * memberUnitSize(member.type);
    if (size > 0xFFFFFFFFu)
        return std::nullopt;
    return static_cast<std::uint32_t>(size);
}

// ---------------------------------------------------------------------------

std::vector<Gr2Field> fields(const Gr2File& file, const Gr2Object& object, std::string* error) {
    std::vector<Gr2Member> ms;
    std::vector<std::uint32_t> sizes;
    std::vector<Gr2Field> out;
    if (!file.members(object.type, ms, error))
        return out;
    if (!file.memberSizes(ms, sizes)) {
        if (error)
            *error = std::format("gr2: size of a member of the type at {}:{:#x} unknown", object.type.section,
                                 object.type.offset);
        return out;
    }
    std::uint64_t offset = 0;
    for (std::size_t i = 0; i < ms.size(); ++i) {
        out.push_back({ms[i], object.at + static_cast<std::uint32_t>(offset)});
        if ((offset += sizes[i]) > 0xFFFFFFFFu) {
            if (error)
                *error = std::format("gr2: object of the type at {}:{:#x} larger than 4 GiB",
                                     object.type.section, object.type.offset);
            out.clear();
            return out;
        }
    }
    return out;
}

std::optional<Gr2Field> findField(const Gr2File& file, const Gr2Object& object, std::string_view name) {
    for (const auto& f : fields(file, object))
        if (f.member.name == name)
            return f;
    return std::nullopt;
}

bool referencedObjects(const Gr2File& file, const Gr2Field& field, std::vector<Gr2Object>& out) {
    std::vector<std::optional<Gr2Object>> all;
    const bool ok = referencedObjects(file, field, all, false);
    out.clear();
    for (const auto& o : all)
        if (o)
            out.push_back(*o);
    return ok;
}

bool referencedObjects(const Gr2File& file, const Gr2Field& field, std::vector<std::optional<Gr2Object>>& out,
                       bool keepNulls) {
    out.clear();
    const Gr2Member& m = field.member;
    const Gr2Ref at = field.at;
    // `count` objects of `type` from `base` on. A type of no size still
    // takes a byte per element in the bounds check, so a huge count cannot
    // yield more objects than its section has bytes.
    auto arrayOf = [&](Gr2Ref type, std::optional<std::int32_t> count, std::optional<Gr2Ref> base) {
        if (!count || *count < 0)
            return false;
        if (*count == 0 || !base)
            return true;
        const auto stride = file.typeSize(type);
        if (!stride)
            return false;
        const auto n = static_cast<std::uint32_t>(*count);
        if (!file.contains(*base, std::uint64_t{std::max<std::uint32_t>(*stride, 1)} * n))
            return false;
        for (std::uint32_t i = 0; i < n; ++i)
            out.push_back(Gr2Object{*base + *stride * i, type});
        return true;
    };
    switch (m.type) {
    case MemberType::Inline:
        if (m.referenceType)
            out.push_back(Gr2Object{at, *m.referenceType});
        return true;
    case MemberType::Reference:
        if (!file.contains(at, 4))
            return false;
        if (const auto p = file.pointer(at); p && m.referenceType)
            out.push_back(Gr2Object{*p, *m.referenceType});
        return true;
    case MemberType::ReferenceToArray:
        if (!file.contains(at, 8))
            return false;
        if (!m.referenceType)
            return true;
        return arrayOf(*m.referenceType, file.i32(at), file.pointer(at + 4));
    case MemberType::ArrayOfReferences: {
        if (!file.contains(at, 8))
            return false;
        const auto count = file.i32(at);
        if (*count < 0)
            return false;
        const auto base = file.pointer(at + 4);
        if (*count == 0 || !base || !m.referenceType)
            return true;
        const auto n = static_cast<std::uint32_t>(*count);
        if (!file.contains(*base, 4ull * n))
            return false;
        for (std::uint32_t i = 0; i < n; ++i) {
            if (const auto p = file.pointer(*base + 4u * i))
                out.push_back(Gr2Object{*p, *m.referenceType});
            else if (keepNulls)
                out.push_back(std::nullopt);
        }
        return true;
    }
    case MemberType::VariantReference: {
        if (!file.contains(at, 8))
            return false;
        const auto type = file.pointer(at);
        const auto object = file.pointer(at + 4);
        if (type && object)
            out.push_back(Gr2Object{*object, *type});
        return true;
    }
    case MemberType::ReferenceToVariantArray: {
        if (!file.contains(at, 12))
            return false;
        const auto type = file.pointer(at);
        if (!type)
            return true;
        return arrayOf(*type, file.i32(at + 4), file.pointer(at + 8));
    }
    default:
        return true;
    }
}

namespace {

class Walker {
public:
    Walker(const Gr2File& file, Gr2Visitor& visitor, int maxDepth)
        : m_file(file), m_visitor(visitor), m_maxDepth(maxDepth) {}

    void object(const Gr2Object& obj, int depth) {
        if (depth > m_maxDepth) {
            note(std::format("gr2: walk deeper than {} levels at {}:{:#x}", m_maxDepth, obj.at.section,
                             obj.at.offset));
            return;
        }
        std::string err;
        const auto fs = fields(m_file, obj, &err);
        if (!err.empty()) {
            note(err);
            return;
        }
        std::vector<Gr2Object> targets;
        for (const auto& f : fs) {
            if (!m_visitor.member(depth, f))
                continue;
            if (!referencedObjects(m_file, f, targets)) {
                note(std::format("gr2: member '{}' at {}:{:#x} refers outside the file", f.member.name,
                                 f.at.section, f.at.offset));
                continue;
            }
            for (std::size_t i = 0; i < targets.size(); ++i) {
                const Gr2Object t = targets[i];
                const bool seen =
                    f.member.type != MemberType::Inline && !m_seen.insert({t.at, t.type}).second;
                m_visitor.object(depth, t, i, seen);
                if (!seen)
                    object(t, depth + 1);
            }
        }
    }

    bool ok() const { return m_error.empty(); }
    const std::string& error() const { return m_error; }

private:
    void note(std::string message) {
        if (m_error.empty())
            m_error = std::move(message);
    }

    const Gr2File& m_file;
    Gr2Visitor& m_visitor;
    int m_maxDepth;
    std::set<std::pair<Gr2Ref, Gr2Ref>> m_seen;
    std::string m_error;
};

} // namespace

bool walk(const Gr2File& file, const Gr2Object& root, Gr2Visitor& visitor, std::string* error, int maxDepth) {
    Walker w(file, visitor, maxDepth);
    w.object(root, 1);
    if (!w.ok() && error)
        *error = w.error();
    return w.ok();
}

} // namespace ma::model
