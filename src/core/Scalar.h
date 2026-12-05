#pragma once

// The engine's scalar math module (MA 0x001f5870-0x001f5dc0, Math::*), which
// every game and engine function calls for its transcendentals, square roots,
// remainders and angle wrapping (local/re/maps/numerics.md section 3: no game
// code inlines an x87 transcendental).
//
// Every original function takes float arguments and leaves its result in ST0
// without rounding it, so the ports take float and return X87 (double): a
// caller rounds where the original stores a float. Arithmetic is the x87's
// at 53-bit precision (core/X87.h); the transcendental instructions go
// through core/Libm.h, which gives the same bits on every platform. The
// parity record is docs/parity/core.md.

#include "core/X87.h"

#include <bit>
#include <cstdint>
#include <numbers>

namespace ma {

inline constexpr float kPi = std::numbers::pi_v<float>;
inline constexpr float kTwoPi = 2.0f * kPi;
inline constexpr float kHalfPi = 0.5f * kPi;
inline constexpr float kDegToRad = kPi / 180.0f;
inline constexpr float kRadToDeg = 180.0f / kPi;

// OpenMA: small utilities for OpenMA's own code (the UI, the renderer).
// Ported game code writes its expressions out as the original computes them.
constexpr float lerp(float a, float b, float t) {
    return a + (b - a) * t;
}
constexpr float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

namespace math {

// MA 0x001f5870 Math::Abs: clears the sign bit (exact).
X87 abs(float x);

// MA 0x001f5880 Math::FMod: 0.0 when the bit pattern of b is zero (+0.0 only;
// -0.0 gives NaN), otherwise the remainder of a / b with the quotient
// truncated, with the sign of a (FPREM). The original's loop meant to repeat
// FPREM until it is complete tests bit 10 of the control word instead of C2
// of the status word, so FPREM runs once: the remainder is exact while the
// exponents of a and b differ by less than 64 (|a / b| < 2^63 or so), which
// covers every angle the game wraps. Beyond that the original leaves a partial
// remainder whose size the CPU chooses; OpenMA returns the exact remainder.
X87 fmod(float a, float b);

// MA 0x001f58b0 Math::Modf: the C runtime's modf on (double)x; the integer
// part is stored as a float, the fraction returned.
X87 modf(float x, float* intPart);

// MA 0x001f58e0 Math::Floor: the C runtime's floor on (double)x.
X87 floor(float x);

// MA 0x001f5900 Math::FastLength3: an approximation of the length of
// (x, y, z): the absolute values sorted max >= mid >= min (ties keep their
// order), then ((min * 0.2987f) + (mid * 0.3893f)) + max * 0.9398f. Radius
// triggers, projectiles, sound attenuation and others measure with it.
X87 fastLength3(float x, float y, float z);

// MA 0x001f59c0 Math::WrapDegrees360: fmod(x, 360), plus 360 when negative.
X87 wrapDegrees360(float x);
// MA 0x001f59f0 Math::WrapDegrees180: r = fmod(x, 360); r > 180 gives
// -(360 - r), r < -180 gives r + 360. The result is in [-180, 180]:
// +180 stays +180 and -180 stays -180.
X87 wrapDegrees180(float x);
// MA 0x001f5a30 Math::WrapRadians2Pi: fmod(x, 6.2831855f), plus 6.2831855f
// when negative.
X87 wrapRadians2Pi(float x);

// MA 0x001f5a60 Math::Sin, 0x001f5a70 Math::Cos (FSIN, FCOS). Like the x87,
// a finite argument with |x| >= 2^63 comes back unchanged, an infinity gives
// the indefinite NaN and a NaN passes through.
X87 sin(float x);
X87 cos(float x);
// MA 0x001f5a80 Math::SinCos (and its thunk 0x001f5dc0): FSINCOS, both
// results rounded to float.
void sinCos(float a, float* s, float* c);
// MA 0x001f5aa0 Math::Tan (FPTAN).
X87 tan(float x);
// MA 0x001f5ab0 Math::Atan2(y, x) (FPATAN).
X87 atan2(float y, float x);
// MA 0x001f5ac0 Math::Asin: s = x * x; atan(sqrt(s / (1 - s))), negated when
// the sign bit of x is set. |x| == 1 gives pi/2, |x| > 1 NaN.
X87 asin(float x);
// MA 0x001f5af0 Math::Acos: s = x * x; r = atan(sqrt((1 - s) / s)); pi - r
// when the sign bit of x is set. x == 0 gives pi/2.
X87 acos(float x);

// MA 0x001f5b20 Math::Exp2: with the rounding control set to chop, i =
// trunc(x) (FISTP), f = x - i (exact), 2^f = F2XM1(f) + 1 and the result
// 2^i * 2^f, with 2^i built from the exponent bits as the original does
// (valid for -1022 <= i <= 1023). The original's 1 + F2XM1(f) is chopped to
// 53 bits; OpenMA's 2^f comes from core/Libm.h rounded to nearest, so the
// unrounded result can differ from the Xbox's in the last bit of the double
// (docs/parity/core.md).
X87 exp2(float x);
// MA 0x001f5b90 Math::Pow: exp2(float(b * log2(a))) with log2 from FYL2X.
// For a <= 0 the original hands F2XM1 an argument outside its domain (the
// result is undefined); OpenMA gives what exp2 makes of log2's -inf or NaN
// (0 for a == 0 and b > 0, NaN for a < 0).
X87 pow(float a, float b);

// MA 0x001f5bc0 Math::Log2OfPowerOfTwo: n with 1 << n == x for x = 2, 4, 8,
// ...; 0 for anything else (0, 1, a value that is not a power of two).
int log2OfPowerOfTwo(std::uint32_t x);
// MA 0x001f5bf0 Math::PopCount32: the number of set bits (a nibble table).
int popCount32(std::uint32_t x);

// MA 0x001f5c80 Math::SqrtClamped: 0 for x < 0, otherwise FSQRT (NaN and
// -0 pass through). The common square root of the game (102 call sites).
X87 sqrtClamped(float x);
// MA 0x001f5db0 Math::Sqrt: FSQRT without the clamp.
X87 sqrt(float x);

// MA 0x001f5ca0 Math::FastExpSSE: a hand-written SSE e^x in float arithmetic
// (each operation rounded to float as SSE does it), used by one mgFX curve:
// c = clamp(x, -88, 88), n = floor(c * log2(e) + 0.5) (a negative integral
// value gives one less), r = c - n ln2 in two parts, a rational
// approximation px / (qx - px) of tanh(r / 2), then (2t + 1) * 2^n with 2^n
// built from the exponent bits.
//
// The divisor's reciprocal is RCPSS in the original: an approximation with a
// relative error up to 1.5 * 2^-12 whose bits come from a table inside the
// CPU (the Xbox's Pentium III), which no public document gives. OpenMA
// emulates RCPSS deterministically by the correctly rounded float reciprocal
// 1.0f / d, which is the same on every platform and lies inside RCPSS's error
// bound; the result then differs from the Xbox's by up to about 1e-4
// relative (visual only; docs/parity/core.md: deviation).
float fastExpSSE(float x);

// The engine's float constants, as stored in the executable.
inline constexpr float kFastLengthMax = std::bit_cast<float>(0x3f7096bcu); // 0.9398f, MA 0x31a4b8
inline constexpr float kFastLengthMid = std::bit_cast<float>(0x3ec75254u); // 0.3893f, MA 0x31a4bc
inline constexpr float kFastLengthMin = std::bit_cast<float>(0x3e98ef35u); // 0.2987f, MA 0x31a4c0
inline constexpr float kTwoPiF = std::bit_cast<float>(0x40c90fdbu);        // 6.2831855f, MA 0x2eba00
inline constexpr float kHalfPiF = std::bit_cast<float>(0x3fc90fdbu);       // 1.5707964f, MA 0x2ebc70
inline constexpr float kPiF = std::bit_cast<float>(0x40490fdbu);           // 3.1415927f, MA 0x1f8403 (push)
inline constexpr float kDegrees360 = 360.0f;                                // MA 0x306af4
inline constexpr float kDegrees180 = 180.0f;                                // MA 0x2fd4dc
inline constexpr float kDegreesMinus180 = -180.0f;                          // MA 0x31a4c4

// Math::FastExpSSE's constants (MA 0x31a5b0-0x31a5d8, 0x31a4d0, 0x31a4e0,
// 0x31a500).
inline constexpr float kFastExpP0 = std::bit_cast<float>(0x39044e6fu);     // 1.2617720e-4f, MA 0x31a5b0
inline constexpr float kFastExpP1 = std::bit_cast<float>(0x3cf83688u);     // 0.030299440f, MA 0x31a5b4
inline constexpr float kFastExpQ0 = std::bit_cast<float>(0x364975b6u);     // 3.0019851e-6f, MA 0x31a5b8
inline constexpr float kFastExpQ1 = std::bit_cast<float>(0x3b2571ceu);     // 2.5244835e-3f, MA 0x31a5bc
inline constexpr float kFastExpQ2 = std::bit_cast<float>(0x3e68b84du);     // 0.22726555f, MA 0x31a5c0
inline constexpr float kFastExpQ3 = 2.0f;                                   // MA 0x31a5c4
inline constexpr float kFastExpLog2e = std::bit_cast<float>(0x3fb8aa3bu);  // 1.442695f, MA 0x31a5c8
inline constexpr float kFastExpLn2Hi = std::bit_cast<float>(0x3f317200u);  // 0.69314575f, MA 0x31a5cc
inline constexpr float kFastExpLn2Lo = std::bit_cast<float>(0x35bfbe8eu);  // 1.4286068e-6f, MA 0x31a5d0
inline constexpr float kFastExpMax = 88.0f;                                 // MA 0x31a5d4
inline constexpr float kFastExpMin = -88.0f;                                // MA 0x31a5d8

} // namespace math
} // namespace ma
