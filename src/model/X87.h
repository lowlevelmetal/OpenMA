#pragma once

// How the model module reproduces the Granny runtime's x87 arithmetic.
//
// The original runs the x87 with 53-bit precision control (numerics map:
// _setdefaultprecision at startup, never changed for longer than one
// function), so every + - * / and FSQRT rounds to a double's significand,
// and IEEE double arithmetic gives the same results. The runtime keeps
// intermediates on the x87 stack and rounds them to float only where it
// stores them; the ports compute in double and call st() exactly where the
// original stores a float (each such point is noted at the port). Loading a
// float onto the stack is exact: x().

#include <cstdint>
#include <limits>

namespace ma::model::x87 {

// A float loaded onto the x87 stack (FLD m32: exact).
constexpr double x(float f) {
    return static_cast<double>(f);
}

// An x87 value stored to a float (FST m32: round to nearest even).
constexpr float st(double d) {
    return static_cast<float>(d);
}

// FISTP m32 with the rounding control set to chop, as the runtime does
// around its float-to-int conversions (MA 0x74940): truncation toward zero;
// NaN and values outside int32 give the integer indefinite, INT32_MIN.
constexpr std::int32_t fistpChop(double v) {
    if (!(v > -2147483649.0 && v < 2147483648.0))
        return std::numeric_limits<std::int32_t>::min();
    return static_cast<std::int32_t>(v);
}

} // namespace ma::model::x87
