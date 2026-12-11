#pragma once

// The colours and rectangles the MA components keep and serialise.
//
// A component colour is four bytes in the original's memory order (the 2D
// layer, unit E06, reads them as one 32-bit colour; byte 3 is the alpha the
// components overwrite before drawing). In a property bag it is a Variant
// colour (type 12) whose 32-bit value holds the bytes little-endian: byte 0 is
// the low byte. MAComponentHealth stores its colours as uint32 values with
// byte 0 in bits 16-23 instead (see there).
//
// The text writer takes four floats (ColorF) made from such a colour.

#include "core/X87.h"
#include "engine/gogui/GoGuiComponent.h"
#include "moe/Variant.h"

#include <array>
#include <cstdint>

namespace ma::game {

using Rgba8 = std::array<std::uint8_t, 4>;

// The 32-bit value of a colour (byte 0 low).
constexpr std::uint32_t packColour(const Rgba8& c) {
    return static_cast<std::uint32_t>(c[0]) | (static_cast<std::uint32_t>(c[1]) << 8) |
           (static_cast<std::uint32_t>(c[2]) << 16) | (static_cast<std::uint32_t>(c[3]) << 24);
}
constexpr Rgba8 unpackColour(std::uint32_t v) {
    return {static_cast<std::uint8_t>(v), static_cast<std::uint8_t>(v >> 8),
            static_cast<std::uint8_t>(v >> 16), static_cast<std::uint8_t>(v >> 24)};
}

// MA 0x00087fd0 (named MAComponentMovie::Helper_87fd0): a Variant colour
// holding the four bytes.
moe::Variant colourVariant(const Rgba8& c);
// MA 0x00088460 Variant::AsColour (moe::Variant::asColour, named
// MAComponentMovie::Helper_88460): the bytes of a Variant colour.
Rgba8 variantColour(const moe::Variant& v);

// MA 0x0008f3e0 (named MAComponentImage::Helper_8f3e0; OpenMA:
// Variant::AsRect): a Variant rectangle (type 15) as x, y, width, height.
// Another type converts to a rectangle, which always yields None (the
// original's conversion table), and then recurses without end; the port
// answers the empty rectangle.
engine::GoGuiRect variantRect(const moe::Variant& v);
// A Variant rectangle of x, y, width, height (the Set side of "Source Rect").
moe::Variant rectVariant(const engine::GoGuiRect& r);

// A rectangle as the four integers x, y, width, height the 2D layer (unit
// E06's Sprite2DMgr) takes.
inline std::array<std::int32_t, 4> rectInts(const engine::GoGuiRect& r) {
    return {r.x, r.y, r.width, r.height};
}

// The four floats of a text colour.
struct ColorF {
    float v[4] = {0.0f, 0.0f, 0.0f, 0.0f};

    // MA 0x0008c8c0 ColorF::FromPackedRGBA: v[0] the top byte of `packed`
    // down to v[3] its low byte, each times 1/255 (the float 0x3b808081),
    // the product rounded to float.
    static ColorF fromPacked(std::uint32_t packed);
    // MA 0x000d4ef0 ColorF::ToPackedARGB: ftol(v[i] * 255) for each, shifted
    // in from the top (v[0] in bits 24-31); the values are not clamped, so
    // one out of 0..255 spills into its neighbours' bits as the original's.
    std::uint32_t toPacked() const;
};

} // namespace ma::game
