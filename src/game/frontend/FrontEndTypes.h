#pragma once

// Small types the front end's code passes around (unit G32).

#include "core/X87.h"

#include <array>
#include <bit>
#include <cstdint>

namespace ma::game {

// A colour as the GoGui components store it: four bytes in memory order,
// the last one the alpha (the front end's alpha floats are byte 3 times
// 1/255). The original passes them as a dword in registers or memory.
using ColourBytes = std::array<std::uint8_t, 4>;

// The class of the opaque objects other units own and the front end holds.
class ControllerMonitor; // unit G34's controller-removed watcher (0x1c bytes, MA 0x000c3a90)
class MovieDesc;         // unit E06's movie (MA 0x002066b0 MovieDesc::Load)
class NetPlayerRecord;   // unit G40's record of a network player

// The 1/255 the front end converts alpha bytes with (the float at
// 0x002e97f4, 0x3b808081): FILD of the byte, FMUL by it, FSTP to a float.
inline constexpr float kByteToUnit = std::bit_cast<float>(0x3b808081u);

// A colour's alpha as the front end stores it: (float)(byte * (1/255)), the
// product of the exact byte and the float constant rounded once.
inline float alphaOf(const ColourBytes& colour) {
    return static_cast<float>(static_cast<X87>(colour[3]) * kByteToUnit);
}

} // namespace ma::game
