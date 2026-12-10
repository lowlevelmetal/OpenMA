#include "game/gui/ComponentColor.h"

#include <bit>

namespace ma::game {

namespace {
// 1/255 as the executable stores it (the float 0x3b808081 at 0x002e97f4).
constexpr float kInv255 = std::bit_cast<float>(0x3b808081u);
} // namespace

// MA 0x00087fd0 (named MAComponentMovie::Helper_87fd0)
moe::Variant colourVariant(const Rgba8& c) {
    return moe::Variant::makeColour(packColour(c));
}

// MA 0x00088460 Variant::AsColour (named MAComponentMovie::Helper_88460)
Rgba8 variantColour(const moe::Variant& v) {
    return unpackColour(v.asColour());
}

// MA 0x0008f3e0 (named MAComponentImage::Helper_8f3e0)
engine::GoGuiRect variantRect(const moe::Variant& v) {
    if (v.type() != moe::VariantType::Rect)
        return {}; // OpenMA: the original recurses without end
    const auto& r = v.rect();
    return {static_cast<std::int32_t>(r[0]), static_cast<std::int32_t>(r[1]), static_cast<std::int32_t>(r[2]),
            static_cast<std::int32_t>(r[3])};
}

moe::Variant rectVariant(const engine::GoGuiRect& r) {
    return moe::Variant::makeRect({static_cast<std::uint32_t>(r.x), static_cast<std::uint32_t>(r.y),
                                   static_cast<std::uint32_t>(r.width),
                                   static_cast<std::uint32_t>(r.height)});
}

// MA 0x0008c8c0 ColorF::FromPackedRGBA
ColorF ColorF::fromPacked(std::uint32_t packed) {
    // Each byte is loaded exactly (FILD; the unsigned fix-up never applies
    // to a byte) and multiplied at 53 bits, then stored as a float.
    ColorF c;
    c.v[0] = static_cast<float>(static_cast<X87>(packed >> 24) * kInv255);
    c.v[1] = static_cast<float>(static_cast<X87>((packed >> 16) & 0xffu) * kInv255);
    c.v[2] = static_cast<float>(static_cast<X87>((packed >> 8) & 0xffu) * kInv255);
    c.v[3] = static_cast<float>(static_cast<X87>(packed & 0xffu) * kInv255);
    return c;
}

// MA 0x000d4ef0 ColorF::ToPackedARGB
std::uint32_t ColorF::toPacked() const {
    std::uint32_t packed = static_cast<std::uint32_t>(ftol32(static_cast<X87>(v[0]) * 255.0f));
    packed = (packed << 8) | static_cast<std::uint32_t>(ftol32(static_cast<X87>(v[1]) * 255.0f));
    packed = (packed << 8) | static_cast<std::uint32_t>(ftol32(static_cast<X87>(v[2]) * 255.0f));
    packed = (packed << 8) | static_cast<std::uint32_t>(ftol32(static_cast<X87>(v[3]) * 255.0f));
    return packed;
}

} // namespace ma::game
