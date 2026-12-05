#pragma once

// The x87 model of the original's floating point (local/re/maps/numerics.md
// sections 2 and 6).
//
// The game runs with the x87 control word 0x027F: precision control 53 bits
// and round to nearest even. Under that setting the x87 + - * / and sqrt
// round to a 53-bit significand, which is exactly what IEEE double
// arithmetic does for every value a float program can produce. So:
//
//   * a value the original keeps on the x87 stack is a double here (X87);
//   * it is rounded to float exactly where the original stores a float
//     (FSTP dword: members, arrays, by-value float arguments, spills);
//   * functions that return a float in ST0 return X87, unrounded, as MSVC
//     leaves the value in ST0 for the caller.
//
// The transcendental instructions (FSIN, FPATAN, F2XM1, ...) keep a 64-bit
// significand; the ports compute them in double (core/Libm.h), which can
// differ from the Xbox in the last bit of the double (see docs/parity/core.md).
// Never use long double for this: it has 64-bit precision on GCC x86-64.

#include <cmath>
#include <cstdint>
#include <limits>

namespace ma {

// A value living on the x87 stack at 53-bit precision.
using X87 = double;

// MA 0x001d0a50 _ftol2 (the C runtime's float-to-integer conversion that all
// optimised game, engine and network code calls): truncation toward zero to a
// 64-bit integer. NaN and |x| >= 2^63 give the "integer indefinite"
// 0x8000000000000000. Callers use the low dword as int32 or uint32
// (ftol32/ftolU32), so an out-of-range value comes back as the low 32 bits of
// the truncated integer: 3e9 is 3000000000 as uint32 and -1294967296 as int32.
constexpr std::int64_t ftol(X87 x) {
    if (!(x > -0x1p63 && x < 0x1p63))
        return std::numeric_limits<std::int64_t>::min();
    return static_cast<std::int64_t>(x);
}
constexpr std::int32_t ftol32(X87 x) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(static_cast<std::uint64_t>(ftol(x))));
}
constexpr std::uint32_t ftolU32(X87 x) {
    return static_cast<std::uint32_t>(static_cast<std::uint64_t>(ftol(x)));
}

// The inline FISTP qword of the mgFX particle library (MA 0x0020e140-0x00213800,
// built with /QIfist): rounds to nearest, ties to even, in the round-to-nearest
// mode the game never changes. NaN and |x| >= 2^63 give 0x8000000000000000;
// callers use the low dword (fistpNearest32).
constexpr std::int64_t fistpNearest(X87 x) {
    if (!(x > -0x1p63 && x < 0x1p63))
        return std::numeric_limits<std::int64_t>::min();
    const double t = static_cast<double>(static_cast<std::int64_t>(x)); // toward zero, exact
    const double frac = x - t;                                          // exact
    std::int64_t r = static_cast<std::int64_t>(t);
    const double half = frac < 0.0 ? -frac : frac;
    if (half > 0.5 || (half == 0.5 && (r & 1) != 0))
        r += frac < 0.0 ? -1 : 1;
    return r;
}
constexpr std::int32_t fistpNearest32(X87 x) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(static_cast<std::uint64_t>(fistpNearest(x))));
}

// FISTP dword with the rounding control set to chop, as Math::Exp2
// (MA 0x001f5b20), Granny and D3DX do it: truncation; NaN and results outside
// the int32 range give the indefinite 0x80000000.
constexpr std::int32_t fistpChop32(X87 x) {
    if (!(x > -2147483649.0 && x < 2147483648.0))
        return std::numeric_limits<std::int32_t>::min();
    return static_cast<std::int32_t>(x);
}

} // namespace ma
