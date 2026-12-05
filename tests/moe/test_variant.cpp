// Variant: the size table, the conversion table and the accessors.
#include "moe/Variant.h"

#include <gtest/gtest.h>

#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>

using namespace ma;
using namespace ma::moe;

namespace {

Variant converted(VariantType target, const Variant& src) {
    Variant v;
    v.convertFrom(target, src);
    return v;
}

} // namespace

// MA 0x0002a160 Variant::SizeOfType: 0:0 1:1 2:2 3:4 4:1 5:2 6:4 7:4 8:8 9:len
// 10:8 11:12 12:4 13:blob 14:12 15:16 16:1.
TEST(Variant, SizeOfTypeMatchesTheJumpTable) {
    EXPECT_EQ(Variant().sizeOfType(), 0u);
    EXPECT_EQ(Variant::makeInt8(1).sizeOfType(), 1u);
    EXPECT_EQ(Variant::makeInt16(1).sizeOfType(), 2u);
    EXPECT_EQ(Variant::makeInt32(1).sizeOfType(), 4u);
    EXPECT_EQ(Variant::makeUInt8(1).sizeOfType(), 1u);
    EXPECT_EQ(Variant::makeUInt16(1).sizeOfType(), 2u);
    EXPECT_EQ(Variant::makeUInt32(1).sizeOfType(), 4u);
    EXPECT_EQ(Variant::makeFloat(1).sizeOfType(), 4u);
    EXPECT_EQ(Variant::makeDouble(1).sizeOfType(), 8u);
    EXPECT_EQ(Variant::makeString("abcde").sizeOfType(), 5u);
    EXPECT_EQ(Variant::makeVec2({1, 2}).sizeOfType(), 8u);
    EXPECT_EQ(Variant::makeVec3({1, 2, 3}).sizeOfType(), 12u);
    EXPECT_EQ(Variant::makeColour(0xff102030).sizeOfType(), 4u);
    EXPECT_EQ(Variant::makeBlob(std::vector<std::byte>(7)).sizeOfType(), 7u);
    EXPECT_EQ(Variant::makeRotation(VariantRotation::euler(1, 2, 3)).sizeOfType(), 12u);
    EXPECT_EQ(Variant::makeRect({0, 0, 32, 32}).sizeOfType(), 16u);
    EXPECT_EQ(Variant::makeBool(true).sizeOfType(), 1u);
}

TEST(Variant, StringsStopAtTheFirstNul) {
    using namespace std::string_view_literals;
    EXPECT_EQ(Variant::makeString("ab\0cd"sv).string(), "ab");
    const std::byte payload[] = {std::byte{'h'}, std::byte{'i'}, std::byte{0}, std::byte{'x'}};
    EXPECT_EQ(Variant::fromPayload(VariantType::String, payload).string(), "hi");
}

// An empty payload (a default span has a null data pointer) leaves zeroed slots.
TEST(Variant, EmptyPayloadGivesZeroes) {
    for (std::uint32_t t = 0; t < kVariantTypeCount; ++t) {
        const Variant v = Variant::fromPayload(static_cast<VariantType>(t), {});
        EXPECT_EQ(v.type(), static_cast<VariantType>(t));
        EXPECT_EQ(v.scalar<std::uint64_t>(), 0u);
        EXPECT_EQ(v.colour(), 0u);
        EXPECT_TRUE(v.string().empty());
        EXPECT_TRUE(v.blob().empty());
    }
}

// MA 0x0002a9c0: integers between widths copy or extend the low bits.
TEST(Variant, IntegerConversionsFollowTheTable) {
    EXPECT_EQ(Variant::makeInt8(-2).asInt32(), -2);              // movsx
    EXPECT_EQ(Variant::makeUInt8(0xFE).asInt32(), 0xFE);         // movzx
    EXPECT_EQ(Variant::makeInt16(-300).asUInt32(), 0xFFFFFED4u); // movsx word
    EXPECT_EQ(Variant::makeUInt32(0x12345678).asUInt8(), 0x78u); // low byte
    EXPECT_EQ(Variant::makeInt32(-1).asUInt32(), 0xFFFFFFFFu);   // copy
    EXPECT_EQ(converted(VariantType::Int16, Variant::makeUInt8(0xF0)).scalar<std::int16_t>(), 0xF0);
    EXPECT_EQ(converted(VariantType::UInt16, Variant::makeInt8(-1)).scalar<std::uint16_t>(), 0xFFFFu);
}

// Float to integer goes through _ftol2: truncation, out of range gives the
// 64-bit indefinite whose low bits are 0.
TEST(Variant, FloatToIntegerTruncatesLikeFtol) {
    EXPECT_EQ(Variant::makeFloat(2.9f).asInt32(), 2);
    EXPECT_EQ(Variant::makeFloat(-2.9f).asInt32(), -2);
    EXPECT_EQ(Variant::makeFloat(3e9f).asUInt32(), 3000000000u);
    EXPECT_EQ(Variant::makeFloat(3e9f).asInt32(), -1294967296);
    EXPECT_EQ(Variant::makeFloat(-1.0f).asUInt8(), 0xFFu);
    EXPECT_EQ(Variant::makeFloat(1e30f).asInt32(), 0);
    EXPECT_EQ(Variant::makeFloat(std::numeric_limits<float>::quiet_NaN()).asInt32(), 0);
    EXPECT_EQ(ftol(1e30), std::numeric_limits<std::int64_t>::min());
    EXPECT_EQ(Variant::makeDouble(-7.5).asInt32(), -7);
}

TEST(Variant, IntegerToFloatIsOneRounding) {
    EXPECT_EQ(Variant::makeUInt32(0xFFFFFFFFu).asFloat(), 4294967296.0f);
    EXPECT_EQ(Variant::makeUInt32(16777217u).asFloat(), 16777216.0f);
    EXPECT_EQ(Variant::makeInt32(-16777217).asFloat(), -16777216.0f);
    EXPECT_EQ(Variant::makeDouble(0.1).asFloat(), 0.1f);
    EXPECT_EQ(converted(VariantType::Double, Variant::makeUInt32(0x80000000u)).scalar<double>(),
              2147483648.0);
}

// String to number uses atoi, so fractions are dropped.
TEST(Variant, StringToNumberUsesAtoi) {
    EXPECT_EQ(Variant::makeString("  42xyz").asInt32(), 42);
    EXPECT_EQ(Variant::makeString("-17").asInt32(), -17);
    EXPECT_EQ(Variant::makeString("2.5").asFloat(), 2.0f);
    EXPECT_EQ(Variant::makeString("abc").asUInt32(), 0u);
    EXPECT_EQ(Variant::makeString("4294967295").asUInt32(), 0xFFFFFFFFu); // wraps
    EXPECT_EQ(crtAtoi("+7"), 7);
    EXPECT_EQ(crtAtoi("\t\n 12"), 12);
    EXPECT_EQ(crtAtoi("- 5"), 0);
}

TEST(Variant, NumbersFormatAsTheRuntimePrintsThem) {
    EXPECT_EQ(Variant::makeInt8(-5).asString(), "-5");
    EXPECT_EQ(Variant::makeUInt8(250).asString(), "250");
    EXPECT_EQ(Variant::makeInt32(-123456).asString(), "-123456");
    EXPECT_EQ(Variant::makeUInt32(4000000000u).asString(), "4000000000");
    EXPECT_EQ(Variant::makeFloat(1.5f).asString(), "1.500000");
    EXPECT_EQ(Variant::makeFloat(-0.25f).asString(), "-0.250000");
    EXPECT_EQ(Variant::makeFloat(std::numeric_limits<float>::infinity()).asString(), "1.#INF00");
    // 17 significant digits, then zeros (the runtime's fixed format).
    EXPECT_EQ(Variant::makeFloat(1e20f).asString(), "100000002004087730000.000000");
    EXPECT_EQ(Variant::makeColour(0x80102030u).asString(), "#102030");
    EXPECT_EQ(Variant().asString(), "");
}

// The original reads a double's low four bytes as a float for "%f".
TEST(Variant, DoubleToStringReadsTheLowWordAsAFloat) {
    const double d = std::bit_cast<double>(std::uint64_t{0x400000003FC00000ull});
    EXPECT_EQ(Variant::makeDouble(d).asString(), "1.500000");
}

// sprintf("%d, %d") with doubles prints the two halves of the first one.
TEST(Variant, VectorToStringPrintsTheDoubleBits) {
    // 1.0 as a double is 0x3FF00000_00000000.
    EXPECT_EQ(Variant::makeVec2({1.0f, 2.0f}).asString(), "0, 1072693248");
    // 2.0 is 0x40000000_00000000; the third value is y's low half.
    EXPECT_EQ(Variant::makeVec3({2.0f, 3.0f, 4.0f}).asString(), "0, 1073741824, 0");
}

TEST(Variant, StringToVectorScansFloats) {
    EXPECT_EQ(Variant::makeString("1.5, -2, 3e1").asVec3(), (Vec3{1.5f, -2.0f, 30.0f}));
    EXPECT_EQ(Variant::makeString("1,2").asVec3(), (Vec3{1.0f, 2.0f, 0.0f}));
    // The literal comma must follow the number directly.
    EXPECT_EQ(Variant::makeString("1 ,2,3").asVec3(), (Vec3{1.0f, 0.0f, 0.0f}));
    EXPECT_EQ(converted(VariantType::Vec2, Variant::makeString(".5, 7")).vec2(), (Vec2{0.5f, 7.0f}));
    // Beyond the double range: HUGE_VAL above it, 0 below it (keeping the sign).
    const float inf = std::numeric_limits<float>::infinity();
    EXPECT_EQ(Variant::makeString("1e400, -1e-400, 0.00001e-330").asVec3(), (Vec3{inf, -0.0f, 0.0f}));
    EXPECT_TRUE(std::signbit(Variant::makeString("1, -1e-400").asVec3().y));
    EXPECT_EQ(Variant::makeString("123456789e-320, 0.0000001e320").asVec3(), (Vec3{0.0f, inf, 0.0f}));
}

TEST(Variant, VectorsConvertBetweenSizes) {
    EXPECT_EQ(Variant::makeVec2({1, 2}).asVec3(), (Vec3{1, 2, 0}));
    EXPECT_EQ(converted(VariantType::Vec2, Variant::makeVec3({4, 5, 6})).vec2(), (Vec2{4, 5}));
    // Numbers become a zero vector.
    EXPECT_EQ(Variant::makeInt32(5).asVec3(), (Vec3{0, 0, 0}));
}

// A scalar destination converted from a vector zeroes its own vector slot and
// keeps its scalar; from a rotation it sets its own rotation to euler(0,0,0).
TEST(Variant, SharedTableEntriesWriteOtherSlots) {
    Variant v = Variant::makeVec3({1, 2, 3});
    Variant dst = Variant::makeInt32(99);
    dst.convertFrom(VariantType::Float, Variant::makeVec2({5, 6}));
    EXPECT_EQ(dst.type(), VariantType::Float);
    EXPECT_EQ(dst.scalar<std::int32_t>(), 99);
    EXPECT_EQ(dst.vec2(), (Vec2{0, 0}));

    Variant r;
    r.convertFrom(VariantType::Int32, Variant::makeRotation(VariantRotation::euler(1, 2, 3)));
    EXPECT_EQ(r.type(), VariantType::Int32);
    EXPECT_EQ(r.rotation(), VariantRotation::euler(0, 0, 0));
    EXPECT_EQ(v.asInt32(), 0);
}

// Colour, blob, rotation and rect destinations reset to None.
TEST(Variant, ConvertingToCompoundTypesGivesNone) {
    for (auto t : {VariantType::Colour, VariantType::Blob, VariantType::Rotation, VariantType::Rect}) {
        Variant v = Variant::makeString("x");
        v.convertFrom(t, Variant::makeInt32(1));
        EXPECT_EQ(v.type(), VariantType::None);
        EXPECT_EQ(v.string(), "");
    }
}

// A None source changes nothing; the same type copies.
TEST(Variant, NoneSourceAndSameType) {
    Variant v = Variant::makeInt32(5);
    v.convertFrom(VariantType::Float, Variant());
    EXPECT_EQ(v.type(), VariantType::Int32);
    EXPECT_EQ(v.asInt32(), 5);
    v.convertFrom(VariantType::String, Variant::makeString("hello"));
    EXPECT_EQ(v.string(), "hello");
    EXPECT_EQ(Variant().asInt32(), 0); // the original recurses without end here
}

// In place, the source type is read after the reset: the conversion sees its
// own new type and only the reset remains.
TEST(Variant, InPlaceConversionLeavesTheReset) {
    Variant v = Variant::makeString("123");
    v.convertFrom(VariantType::Int32, v);
    EXPECT_EQ(v.type(), VariantType::Int32);
    EXPECT_EQ(v.string(), "");
}

TEST(Variant, BoolConversions) {
    EXPECT_TRUE(Variant::makeInt16(256).asBool());
    EXPECT_FALSE(Variant::makeInt32(0).asBool());
    EXPECT_TRUE(Variant::makeFloat(std::numeric_limits<float>::quiet_NaN()).asBool());
    EXPECT_FALSE(Variant::makeFloat(-0.0f).asBool());
    EXPECT_FALSE(Variant::makeString("1").asBool()); // no rule from strings
    EXPECT_EQ(Variant::makeBool(true).asInt32(), 0); // nor from bool to numbers
}

TEST(Variant, ColourAccessor) {
    EXPECT_EQ(Variant::makeColour(0xff463c1cu).asColour(), 0xff463c1cu);
    EXPECT_EQ(Variant::makeInt32(7).asColour(), 0u);
    // The colour lives in its own slot: integer conversions do not see it.
    EXPECT_EQ(Variant::makeColour(0xff463c1cu).asUInt32(), 0u);
}

// AsFloat returns on the x87 stack and vec2 <-> vec3 move y through it (x
// through an integer register): a signalling NaN comes back quiet there.
TEST(Variant, X87LoadsQuietSignallingNaNs) {
    const float snan = std::bit_cast<float>(0x7F800001u);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(Variant::makeFloat(snan).asFloat()), 0x7FC00001u);
    Variant v;
    v.convertFrom(VariantType::Vec2, Variant::makeVec3({snan, snan, 0.0f}));
    EXPECT_EQ(std::bit_cast<std::uint32_t>(v.vec2().x), 0x7F800001u);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(v.vec2().y), 0x7FC00001u);
}

TEST(Variant, ResetKeepsScalarBits) {
    Variant v = Variant::makeInt32(1234);
    v.reset();
    EXPECT_EQ(v.type(), VariantType::None);
    EXPECT_EQ(v.scalar<std::int32_t>(), 1234);
}
