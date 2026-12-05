#pragma once

// Reader of RAD Granny 2 files (.gr2), file format revision 6: the files the
// Granny 2.1 exporters wrote and the runtime linked into MechAssault reads
// (MA 0x71b90 GrannyReadEntireFile -> 0x76e90 Granny::granny_file::fn_76e90).
// Layout, from the runtime and the 325 distinct retail files
// (docs/formats/granny.md):
//
//   0x00  16-byte magic, u32 header size (0x160: where the relocation tables
//         start), u32 header format (0), 8 reserved bytes
//   0x20  header: version, total size, CRC, section array offset (relative
//         to 0x20), section count, root type {section, offset}, root object
//         {section, offset}, type tag, 4 extra tags
//   ...   section headers (44 bytes each), relocation tables, section data
//
// The data are self-describing: the root object's type is a list of 32-byte
// member records (type, name, referenced type, array width), and every
// pointer in the data is 0 on disc and comes from the relocation tables
// ({offset in section, target section, target offset}). OpenMA keeps the
// sections as bytes and resolves a pointer through the relocation table when
// it is read, so the 32-bit layout is never reinterpreted as host pointers.
//
// The parser never throws and never trusts an offset: every read is bounds
// checked and a failed read yields nothing.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ma::model {

// The runtime's type tag. MA 0x725f0 Granny::granny_file_info::fn_725f0
// (GrannyGetFileInfo) compares the header's tag with it and converts the data
// through the type tree when they differ; every retail file carries it.
// OpenMA reads every object through the type tree, so a file with another
// tag reads the same way.
inline constexpr std::uint32_t kGr2TypeTag = 0x8000000Fu;
inline constexpr std::uint32_t kGr2Version = 6;
// Where the CRC starts: the end of the revision-6 header (0x20 + 0x38).
inline constexpr std::uint32_t kGr2CrcStart = 0x58;

// granny_member_type. The names and element sizes are the runtime's table at
// 0x348700 (16 bytes per type: C type name, ?, member type name, size).
enum class MemberType : std::uint32_t {
    End = 0,
    Inline = 1,
    Reference = 2,
    ReferenceToArray = 3,
    ArrayOfReferences = 4,
    VariantReference = 5,
    SwitchableType = 6,
    ReferenceToVariantArray = 7,
    String = 8,
    Transform = 9,
    Real32 = 10,
    Int8 = 11,
    UInt8 = 12,
    BinormalInt8 = 13,
    NormalUInt8 = 14,
    Int16 = 15,
    UInt16 = 16,
    BinormalInt16 = 17,
    NormalUInt16 = 18,
    Int32 = 19,
    UInt32 = 20,
};
inline constexpr std::uint32_t kMemberTypeCount = 21;

// "InlineMember", ...; "?" for a value outside the enumeration.
std::string_view memberTypeName(MemberType type);

// Bytes one element of the member type occupies in the 32-bit layout (the
// table at 0x348700): 0 for End and Inline (an inline member's size is its
// type's) and for values outside the enumeration.
std::uint32_t memberUnitSize(MemberType type);

// A place in a loaded file: a section and a byte offset in its data.
struct Gr2Ref {
    std::uint32_t section = 0;
    std::uint32_t offset = 0;

    constexpr Gr2Ref operator+(std::uint32_t bytes) const { return {section, offset + bytes}; }
    friend constexpr bool operator==(Gr2Ref, Gr2Ref) = default;
    friend constexpr auto operator<=>(Gr2Ref, Gr2Ref) = default;
};

struct Gr2Header {
    std::array<std::byte, 16> magic{};
    std::uint32_t headerSize = 0;   // magic block +0x10: where the relocation tables start
    std::uint32_t headerFormat = 0; // magic block +0x14: 0 (anything else is rejected)
    std::uint32_t version = 0;
    std::uint32_t totalSize = 0;
    std::uint32_t crc = 0;                // zlib CRC-32 of [kGr2CrcStart, totalSize)
    std::uint32_t sectionArrayOffset = 0; // relative to 0x20
    std::uint32_t sectionCount = 0;
    Gr2Ref rootType;
    Gr2Ref rootObject;
    std::uint32_t typeTag = 0;
    std::array<std::uint32_t, 4> extraTags{};
};

struct Gr2Section {
    std::uint32_t compression = 0; // 0 none, 1 Oodle0, 2 Oodle1
    std::uint32_t dataOffset = 0;
    std::uint32_t dataSize = 0;
    std::uint32_t expandedSize = 0;
    std::uint32_t alignment = 0;
    std::uint32_t first16Bit = 0;
    std::uint32_t first8Bit = 0;
    std::uint32_t relocationsOffset = 0;
    std::uint32_t relocationCount = 0;
    std::uint32_t mixedMarshallingOffset = 0;
    std::uint32_t mixedMarshallingCount = 0;
};

// One 32-byte member record of a type definition.
struct Gr2Member {
    MemberType type = MemberType::End;
    std::string_view name; // empty when the record has no name
    std::optional<Gr2Ref> referenceType;
    std::int32_t arrayWidth = 0; // 0 means a single element
    std::array<std::uint32_t, 3> extra{};
    Gr2Ref record; // where the record is
};

class Gr2File {
public:
    // Parses the header, the section table and the relocation tables, and
    // copies the section data. Fails on a bad magic, a byte-swapped (big
    // endian) file, a header format other than 0, a revision other than 6, a
    // compressed section, sections larger together than the file, or any
    // table or relocation outside the file. A CRC mismatch is not an error
    // (the runtime never checks it): see crcMatches().
    static std::optional<Gr2File> parse(std::span<const std::byte> bytes, std::string* error = nullptr);

    const Gr2Header& header() const { return m_header; }
    const std::vector<Gr2Section>& sections() const { return m_sections; }
    std::uint32_t computedCrc() const { return m_computedCrc; }
    bool crcMatches() const { return m_computedCrc == m_header.crc; }
    std::size_t relocationCount() const;
    Gr2Ref rootType() const { return m_header.rootType; }
    Gr2Ref rootObject() const { return m_header.rootObject; }

    // Raw access. Anything outside a loaded section reads as nothing.
    bool contains(Gr2Ref at, std::uint64_t size) const;
    std::span<const std::byte> bytes(Gr2Ref at, std::size_t size) const;
    std::optional<std::uint8_t> u8(Gr2Ref at) const;
    std::optional<std::int8_t> i8(Gr2Ref at) const;
    std::optional<std::uint16_t> u16(Gr2Ref at) const;
    std::optional<std::int16_t> i16(Gr2Ref at) const;
    std::optional<std::uint32_t> u32(Gr2Ref at) const;
    std::optional<std::int32_t> i32(Gr2Ref at) const;
    std::optional<float> f32(Gr2Ref at) const;

    // The pointer stored at `at`: nothing when it is null, i.e. when no
    // relocation covers it or when its target section is empty (MA 0x72730
    // Granny::granny_file_info::fn_72730 leaves such a pointer null).
    std::optional<Gr2Ref> pointer(Gr2Ref at) const;
    // The NUL-terminated string starting at `at` (nothing if it runs off the
    // end of its section).
    std::optional<std::string_view> cString(Gr2Ref at) const;
    // The string a String member at `at` points to; nothing when null.
    std::optional<std::string_view> string(Gr2Ref at) const;

    // The member records of the type definition at `type`, up to (not
    // including) the End record. False when a record cannot be read, has an
    // unknown member type, or there are more than 4096 of them.
    bool members(Gr2Ref type, std::vector<Gr2Member>& out, std::string* error = nullptr) const;
    // Size of an object of the type, as the runtime computes it (MA 0x72870
    // and 0x72a70: an inline member counts its type's size once, whatever its
    // array width; others count unit size times max(array width, 1)).
    // Nothing for an unreadable or self-containing type.
    // Nothing, too, for types nested inline more than 256 deep.
    std::optional<std::uint32_t> typeSize(Gr2Ref type) const;
    std::optional<std::uint32_t> memberSize(const Gr2Member& member) const;
    // The sizes of one type's members, computed together so that a type
    // several of them share is sized once. False when one has no size.
    bool memberSizes(std::span<const Gr2Member> members, std::vector<std::uint32_t>& out) const;

private:
    struct SizeMemo;
    std::optional<std::uint32_t> typeSize(Gr2Ref type, SizeMemo& memo) const;
    std::optional<std::uint32_t> memberSize(const Gr2Member& member, SizeMemo& memo) const;

    struct Relocation {
        std::uint32_t offset;
        Gr2Ref target;
        bool null; // target section empty
    };

    Gr2Header m_header;
    std::vector<Gr2Section> m_sections;
    std::vector<std::vector<std::byte>> m_data;         // per section
    std::vector<std::vector<Relocation>> m_relocations; // per section, sorted by offset
    std::uint32_t m_computedCrc = 0;
};

// ---------------------------------------------------------------------------
// The generic object walker.

// An object in a file: where it is and its type definition.
struct Gr2Object {
    Gr2Ref at;
    Gr2Ref type;
};

// A member of an object, located.
struct Gr2Field {
    Gr2Member member;
    Gr2Ref at;
};

// The members of an object with their addresses (empty on failure).
std::vector<Gr2Field> fields(const Gr2File& file, const Gr2Object& object, std::string* error = nullptr);
// The member of that name (the runtime's type conversion matches names
// exactly), if the type has one.
std::optional<Gr2Field> findField(const Gr2File& file, const Gr2Object& object, std::string_view name);

// The objects a reference-like field refers to, in order: one for
// Reference/VariantReference, `count` for ReferenceToArray,
// ArrayOfReferences and ReferenceToVariantArray, the field itself (with its
// type) for Inline, none for a null reference or a plain value. Null
// entries of an ArrayOfReferences are skipped unless `keepNulls`, which
// reports them as std::nullopt so indices are kept. False when a count or
// pointer is unreadable or an array runs outside its section.
bool referencedObjects(const Gr2File& file, const Gr2Field& field, std::vector<Gr2Object>& out);
bool referencedObjects(const Gr2File& file, const Gr2Field& field, std::vector<std::optional<Gr2Object>>& out,
                       bool keepNulls);

class Gr2Visitor {
public:
    virtual ~Gr2Visitor() = default;
    // A member of an object at nesting depth `depth` (the root's members are
    // at 1). Return false to skip what it refers to.
    virtual bool member(int depth, const Gr2Field& field) {
        (void)depth;
        (void)field;
        return true;
    }
    // An object reached from the member just reported: element `index` of
    // it. `seen` when the same object (address and type) was walked before;
    // it is not walked again.
    virtual void object(int depth, const Gr2Object& object, std::size_t index, bool seen) {
        (void)depth;
        (void)object;
        (void)index;
        (void)seen;
    }
};

// Walks every member of `root` and, depth first, everything reachable from
// it, visiting each object once. False (with the first reason) when a type
// or a reference could not be read; the walk goes on with the rest.
bool walk(const Gr2File& file, const Gr2Object& root, Gr2Visitor& visitor, std::string* error = nullptr,
          int maxDepth = 64);

} // namespace ma::model
