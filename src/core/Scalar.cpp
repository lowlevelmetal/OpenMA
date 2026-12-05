#include "core/Scalar.h"

#include "core/Libm.h"

#include <bit>
#include <cmath>
#include <limits>
#include <numbers>

namespace ma::math {

namespace {

// The x87 transcendental instructions leave a finite operand with
// |x| >= 2^63 unchanged and set C2 (outside their reduction range).
bool outsideX87TrigRange(float x) {
    return std::isfinite(x) && std::abs(x) >= 0x1p63f;
}

// What a store of an empty x87 register gives: the "real indefinite" QNaN,
// 0xFFC00000 as a float, 0xFFF8000000000000 as a double.
X87 indefinite() {
    return std::bit_cast<double>(0xFFF8000000000000ull);
}

// FLDPI loads pi rounded to the x87's 64-bit significand, which is the
// double pi plus this much (pi64 - pi53, exact in double).
constexpr double kPi64MinusPi53 = 0x1.1a8p-53; // 0x46a * 2^-63

// round53(pi64 - r): pi - r for the FLDPI/FADDP pair of Math::Acos, with the
// rounding error of the double subtraction recovered (Knuth's TwoSum) so the
// result is the 64-bit pi minus r rounded once, as the x87 rounds it.
X87 pi64Minus(double r) {
    const double a = std::numbers::pi;
    const double b = -r;
    const double s = a + b;
    const double bb = s - a;
    const double err = (a - (s - bb)) + (b - bb);
    return s + (err + kPi64MinusPi53);
}

} // namespace

// MA 0x001f5870 Math::Abs
X87 abs(float x) {
    return static_cast<X87>(std::abs(x));
}

// MA 0x001f5880 Math::FMod
X87 fmod(float a, float b) {
    if (std::bit_cast<std::uint32_t>(b) == 0)
        return 0.0;
    // FPREM until C2 clears: the exact remainder, which std::fmod also is.
    return std::fmod(static_cast<double>(a), static_cast<double>(b));
}

// MA 0x001f58b0 Math::Modf
X87 modf(float x, float* intPart) {
    double ip = 0.0;
    const double frac = std::modf(static_cast<double>(x), &ip);
    *intPart = static_cast<float>(ip);
    return frac;
}

// MA 0x001f58e0 Math::Floor
X87 floor(float x) {
    return std::floor(static_cast<double>(x));
}

// MA 0x001f5900 Math::FastLength3
X87 fastLength3(float x, float y, float z) {
    float max = std::abs(x);
    float mid = std::abs(y);
    float min = std::abs(z);
    // Three compare-and-swaps, each swapping only on a strict (ordered) less.
    if (max < mid) {
        const float t = max;
        max = mid;
        mid = t;
    }
    if (max < min) {
        const float t = max;
        max = min;
        min = t;
    }
    if (mid < min) {
        const float t = mid;
        mid = min;
        min = t;
    }
    // Products of two floats are exact at 53 bits; the sums round.
    return (static_cast<X87>(min) * kFastLengthMin + static_cast<X87>(mid) * kFastLengthMid) +
           static_cast<X87>(max) * kFastLengthMax;
}

// MA 0x001f59c0 Math::WrapDegrees360
X87 wrapDegrees360(float x) {
    X87 r = fmod(x, kDegrees360);
    if (r < 0.0)
        r += kDegrees360;
    return r;
}

// MA 0x001f59f0 Math::WrapDegrees180
X87 wrapDegrees180(float x) {
    const X87 r = fmod(x, kDegrees360);
    if (r > kDegrees180)
        return -(kDegrees360 - r);
    if (r < kDegreesMinus180)
        return r + kDegrees360;
    return r;
}

// MA 0x001f5a30 Math::WrapRadians2Pi
X87 wrapRadians2Pi(float x) {
    X87 r = fmod(x, kTwoPiF);
    if (r < 0.0)
        r += static_cast<X87>(kTwoPiF);
    return r;
}

// MA 0x001f5a60 Math::Sin
X87 sin(float x) {
    if (std::isnan(x) || outsideX87TrigRange(x))
        return x;
    if (std::isinf(x))
        return indefinite(); // FSIN of an infinity: invalid operation, masked
    return libm::sin(static_cast<double>(x));
}

// MA 0x001f5a70 Math::Cos
X87 cos(float x) {
    if (std::isnan(x) || outsideX87TrigRange(x))
        return x;
    if (std::isinf(x))
        return indefinite();
    return libm::cos(static_cast<double>(x));
}

// MA 0x001f5a80 Math::SinCos (thunk 0x001f5dc0)
void sinCos(float a, float* s, float* c) {
    if (std::isnan(a) || std::isinf(a)) {
        // A NaN comes out of both results; an infinity gives the indefinite
        // NaN in both.
        const float r = std::isnan(a) ? a : static_cast<float>(indefinite());
        *c = r;
        *s = r;
        return;
    }
    if (outsideX87TrigRange(a)) {
        // (inferred) FSINCOS leaves the operand alone and pushes nothing, so
        // the cosine store takes the operand and the sine store pops an empty
        // register: the indefinite NaN.
        *c = a;
        *s = static_cast<float>(indefinite());
        return;
    }
    const double x = static_cast<double>(a);
    *c = static_cast<float>(libm::cos(x));
    *s = static_cast<float>(libm::sin(x));
}

// MA 0x001f5aa0 Math::Tan
X87 tan(float x) {
    if (std::isnan(x))
        return x;
    if (std::isinf(x))
        return indefinite();
    if (outsideX87TrigRange(x))
        return indefinite(); // (inferred) FPTAN pushes no 1.0; the pop empties the stack
    return libm::tan(static_cast<double>(x));
}

// MA 0x001f5ab0 Math::Atan2
X87 atan2(float y, float x) {
    return libm::atan2(static_cast<double>(y), static_cast<double>(x));
}

// MA 0x001f5ac0 Math::Asin
X87 asin(float x) {
    const double s = static_cast<double>(x) * x;
    const double q = s / (1.0 - s);
    const double r = libm::atan2(std::sqrt(q), 1.0);
    return std::signbit(x) ? -r : r;
}

// MA 0x001f5af0 Math::Acos
X87 acos(float x) {
    const double s = static_cast<double>(x) * x;
    const double q = (1.0 - s) / s;
    const double r = libm::atan2(std::sqrt(q), 1.0);
    return std::signbit(x) ? pi64Minus(r) : r;
}

// MA 0x001f5b20 Math::Exp2
X87 exp2(float x) {
    // The control word is switched to chop for one FISTP dword.
    const std::int32_t i = fistpChop32(x);
    const double f = static_cast<double>(x) - static_cast<double>(i);
    // F2XM1(f) + 1. The original adds the 1 with chop rounding; libm's 2^f
    // rounds to nearest, so the double can differ in its last bit.
    const double twoF = libm::exp2(f);
    // 2^i from the exponent bits: (i << 20) + 0x3ff00000 as the high dword.
    const std::uint32_t hi = (static_cast<std::uint32_t>(i) << 20) + 0x3ff00000u;
    const double twoI = std::bit_cast<double>(static_cast<std::uint64_t>(hi) << 32);
    return twoI * twoF;
}

// MA 0x001f5b90 Math::Pow
X87 pow(float a, float b) {
    // FYL2X gives log2(a), multiplied by b at 53 bits and stored as a float.
    const float t = static_cast<float>(static_cast<double>(b) * libm::log2(static_cast<double>(a)));
    return exp2(t);
}

// MA 0x001f5bc0 Math::Log2OfPowerOfTwo
int log2OfPowerOfTwo(std::uint32_t x) {
    if (x == 0 || (x & (x - 1)) != 0 || x == 1)
        return 0;
    // The original counts n up from 1 until 1 << n == x.
    return std::countr_zero(x);
}

// MA 0x001f5bf0 Math::PopCount32
int popCount32(std::uint32_t x) {
    return std::popcount(x);
}

// MA 0x001f5c80 Math::SqrtClamped
X87 sqrtClamped(float x) {
    if (x < 0.0f)
        return 0.0;
    return std::sqrt(static_cast<double>(x));
}

// MA 0x001f5db0 Math::Sqrt
X87 sqrt(float x) {
    return std::sqrt(static_cast<double>(x));
}

// MA 0x001f5ca0 Math::FastExpSSE
float fastExpSSE(float x) {
    // MAXSS and MINSS return their second operand when either is NaN.
    const auto maxss = [](float a, float b) { return a > b ? a : b; };
    const auto minss = [](float a, float b) { return a < b ? a : b; };
    const float c = minss(maxss(x, kFastExpMin), kFastExpMax);
    const float u = c * kFastExpLog2e + 0.5f;
    // CVTTSS2SI truncates; one less when u is below zero (COMISS sets CF).
    const std::int32_t n = static_cast<std::int32_t>(u) - (u < 0.0f ? 1 : 0);
    const float nf = static_cast<float>(n);
    const std::uint32_t scaleBits = ((static_cast<std::uint32_t>(n) + 127u) & 0xffu) << 23;
    const float r = (c - nf * kFastExpLn2Hi) - nf * kFastExpLn2Lo;
    const float z = r * r;
    const float px = ((z * kFastExpP0 + kFastExpP1) * z) * r + r;
    const float qx = ((z * kFastExpQ0 + kFastExpQ1) * z + kFastExpQ2) * z + kFastExpQ3;
    // OpenMA: RCPSS(qx - px) replaced by the exact reciprocal (see Scalar.h).
    const float rcp = 1.0f / (qx - px);
    const float t = px * rcp;
    const float e = (t + t) + 1.0f;
    return std::bit_cast<float>(scaleBits) * e;
}

} // namespace ma::math
