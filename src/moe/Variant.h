#pragma once

// The engine's typed value (the original's Variant, about 0xa8 bytes): what
// every property bag stores and what the stream readers produce.
//
// The original keeps one storage slot per kind of value rather than a union:
//   +0x00 type, +0x04 vec2, +0x0c vec3, +0x20 rotation (type 14), +0x80
//   string, +0x84/+0x88 blob, +0x8c colour, +0x90 rect, +0xa0 scalar (the
//   integer, float, double and bool types share these 8 bytes).
// A conversion writes the slot of its destination type and can leave or
// touch other slots (see convertFrom), so the port keeps the same slots.
// Slots the original leaves uninitialised are 0 in the port.

#include "core/Math.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ma::moe {

// Type codes as stored in the streams (objects.md 4.1, census.md 4.7).
enum class VariantType : std::uint32_t {
    None = 0,
    Int8 = 1,
    Int16 = 2,
    Int32 = 3,
    UInt8 = 4,
    UInt16 = 5,
    UInt32 = 6, // UIDs, hashes, class ids
    Float = 7,
    Double = 8,
    String = 9,
    Vec2 = 10,
    Vec3 = 11,
    Colour = 12,   // 32-bit ARGB (0xAARRGGBB)
    Blob = 13,     // bytes; in levels whole embedded files (MGIc images, DBNode streams)
    Rotation = 14, // three 32-bit values, tagged 0x201 (RoadRotation, TranslateRotation)
    Rect = 15,     // four 32-bit values (GoGui "Source Rect"); DBNode streams only
    Bool = 16,
};

inline constexpr std::uint32_t kVariantTypeCount = 17;

constexpr bool isValidVariantType(std::uint32_t t) {
    return t < kVariantTypeCount;
}

// Short lower-case name of a type code ("int32", "vec3", ...; "type<n>" for
// an unknown code), for dumps.
std::string_view variantTypeName(std::uint32_t type);

// The type-14 value: a tag and three 32-bit words. MA 0x001f56a0 (named
// Transform::SetIdentityEuler) makes the {0x203, 0, 0, 0} the original's
// constructor leaves; MA 0x001f5580 Transform::SetEuler stores {0x201, a, b, c}.
struct VariantRotation {
    static constexpr std::uint32_t kIdentityTag = 0x203;
    static constexpr std::uint32_t kEulerTag = 0x201;

    std::uint32_t tag = kIdentityTag;
    std::array<std::uint32_t, 3> words{};

    static VariantRotation euler(std::uint32_t a, std::uint32_t b, std::uint32_t c) {
        return {kEulerTag, {a, b, c}};
    }
    float value(int i) const;
    bool operator==(const VariantRotation&) const = default;
};

class Variant {
public:
    Variant() = default;

    static Variant makeInt8(std::int8_t v);
    static Variant makeInt16(std::int16_t v);
    static Variant makeInt32(std::int32_t v);
    static Variant makeUInt8(std::uint8_t v);
    static Variant makeUInt16(std::uint16_t v);
    static Variant makeUInt32(std::uint32_t v);
    static Variant makeFloat(float v);
    static Variant makeDouble(double v);
    // MA 0x0002bb70 Variant::Variant_string: the string up to its first NUL,
    // as the original builds it from a C string.
    static Variant makeString(std::string_view v);
    static Variant makeVec2(Vec2 v);
    static Variant makeVec3(Vec3 v);
    static Variant makeColour(std::uint32_t argb);
    static Variant makeBlob(std::vector<std::byte> bytes);
    static Variant makeRotation(VariantRotation r);
    static Variant makeRect(std::array<std::uint32_t, 4> r);
    static Variant makeBool(bool v);

    // A value of `type` whose slot holds `payload` as a stream stores it, the
    // way the readers fill MA 0x0002a0e0 Variant::RawData: scalars, vectors,
    // colour and rect take the payload's bytes (the caller has checked the
    // size), a string ends at the payload's first NUL, a blob takes all of
    // it, a rotation takes three words as SetEuler does. None ignores it.
    static Variant fromPayload(VariantType type, std::span<const std::byte> payload);

    VariantType type() const { return m_type; }

    // MA 0x0002a160 Variant::SizeOfType: the payload size a stream must give
    // for this value's type (strings: the length without a NUL; blobs: the
    // blob size).
    std::uint32_t sizeOfType() const;

    // MA 0x00022d00 (unnamed; OpenMA: Variant::reset): frees the blob, empties
    // the string, sets the type to None. The scalar, vector, colour, rect and
    // rotation slots keep their bits, as in the original.
    void reset();

    // MA 0x0002a9c0 Variant::ConvertFrom: makes this a value of `target`
    // converted from `src`, with the original's conversion table (including
    // its oddities: string-to-number goes through atoi, so "2.5" becomes 2;
    // a vec2 formats as "%d, %d" of the double bits; converting to colour,
    // blob, rotation or rect gives None). A None source changes nothing.
    void convertFrom(VariantType target, const Variant& src);

    // The accessors the original's LoadProperties code calls. Each returns the
    // slot when the type matches and otherwise converts a fresh temporary.
    std::int32_t asInt32() const;   // MA 0x0006a240 Variant::AsInt32
    std::uint32_t asUInt32() const; // MA 0x0002bbe0 Variant::AsUInt32
    std::uint8_t asUInt8() const;   // MA 0x0008c1a0 Variant::AsUInt8
    float asFloat() const;          // MA 0x0006a2f0 Variant::AsFloat (an x87 return: SNaN comes back quiet)
    // MA 0x000ace10 Variant::AsBool returns the slot's byte as it is; every
    // retail bool is 0 or 1, so the port answers whether it is non-zero.
    bool asBool() const;
    Vec3 asVec3() const;            // MA 0x0006a3b0 Variant::AsVec3
    std::string asString() const;   // MA 0x0002c9c0 Variant::AsString
    std::uint32_t asColour() const; // MA 0x00088460 (named MAComponentMovie::Helper_88460)

    // Raw slots, without conversion.
    template <class T>
    T scalar() const; // the low sizeof(T) bytes of the scalar slot
    Vec2 vec2() const { return m_vec2; }
    Vec3 vec3() const { return m_vec3; }
    const std::string& string() const { return m_string; }
    std::span<const std::byte> blob() const { return m_blob; }
    std::uint32_t colour() const { return m_colour; }
    const std::array<std::uint32_t, 4>& rect() const { return m_rect; }
    const VariantRotation& rotation() const { return m_rotation; }

    bool operator==(const Variant&) const = default;

private:
    template <class T>
    void setScalar(T v);
    template <class T>
    T convertedScalar(VariantType type) const;

    VariantType m_type = VariantType::None;
    Vec2 m_vec2{};
    Vec3 m_vec3{};
    VariantRotation m_rotation{};
    std::string m_string;
    std::vector<std::byte> m_blob;
    std::uint32_t m_colour = 0;
    std::array<std::uint32_t, 4> m_rect{};
    std::array<std::byte, 8> m_scalar{};
};

// The C runtime's atoi as linked into the original (MA 0x001d1483 atoi): skips
// white space, takes one optional sign and then decimal digits, wrapping on
// overflow; no digits give 0.
std::int32_t crtAtoi(std::string_view s);

// MA 0x001d0a50 _ftol2: truncation toward zero to 64 bits; NaN and values
// outside the 64-bit range give 0x8000000000000000. Callers keep the low bits.
std::int64_t ftol(double x);

} // namespace ma::moe
