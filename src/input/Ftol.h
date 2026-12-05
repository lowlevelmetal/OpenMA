#pragma once

// The original's float-to-integer conversion, for the input layer's ports.
// TODO(core): move to core once the numerics helpers (ftol and its
// relatives) land there.

#include <cstdint>
#include <limits>

namespace ma::input::detail {

// MA 0x001d0a50 _ftol2: the x87 value (a double here: the game runs the
// FPU at 53-bit precision) truncated toward zero to 64 bits; NaN and
// values whose magnitude reaches 2^63 give INT64_MIN. Callers keep the low
// 32 or 16 bits, as the original's callers use EAX or AX.
inline std::int64_t ftol(double x) {
    constexpr double kLimit = 9223372036854775808.0; // 2^63
    if (!(x >= -kLimit && x < kLimit))
        return std::numeric_limits<std::int64_t>::min();
    return static_cast<std::int64_t>(x);
}

} // namespace ma::input::detail
