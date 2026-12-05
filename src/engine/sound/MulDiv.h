#pragma once

// MulDiv, the Win32 helper the game's sound code computes every volume with
// (MA 0x001f4570, linked from the XDK's XAPI library). OpenMA replaces XAPI,
// but the sound volumes depend on how this one rounds and how it fails, so
// the replacement follows the library's code.

#include <cstdint>

namespace ma::engine {

// MA 0x001f4570 MulDiv: number * numerator / denominator with a 64-bit
// product, rounded half away from zero (half the denominator's magnitude is
// added to the product's magnitude before the unsigned division), the sign
// from the three operands' signs. -1 when the denominator is 0, when the
// quotient does not fit in 32 bits, and when the unsigned quotient has its
// top bit set, whatever the result's sign (so a result of INT32_MIN is -1
// too). A denominator of INT32_MIN rounds with half of its negated pattern
// shifted arithmetically, as the library does.
std::int32_t mulDiv(std::int32_t number, std::int32_t numerator, std::int32_t denominator);

} // namespace ma::engine
