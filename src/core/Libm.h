// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

// OpenMA's own elementary functions, for the ported game code.
//
// The original game's math library sends trigonometry straight to the x87
// (MA 0x001f5a60 sin, 0x001f5a70 cos, 0x001f5a80 sincos, 0x001f5aa0 tan,
// 0x001f5ab0 atan2: fsin, fcos, fptan, fpatan), which computes in extended
// precision whatever the precision control, the result being rounded when
// it is stored to a float. The C runtimes on the other hand round sin, cos,
// atan2, exp, log, pow and the rest differently in the last bit: glibc, the
// MSVC runtime and MinGW's (or Wine's) each have their own, so a port that
// called them would differ between platforms and from the original. These
// functions use only the basic operations (+ - * /, which IEEE 754 rounds
// the same way everywhere when the compiler neither fuses nor reorders
// them: cmake/CompilerOptions.cmake) and the exact ones (sqrt, floor, the
// exponent bits), so they give the same bits on every platform and
// compiler.
//
// Accuracy. The double versions are within an ulp (sin, cos, exp, log), two
// or three (tan, the inverse functions) or about |y log x| ulps (pow). The
// float versions are the double result rounded to float, which is what the
// x87 instructions stored to a float give. They are correctly rounded except
// where a double result lies within its error of a float's rounding
// boundary: 0 to 5 arguments per function in exhaustive sweeps of typical
// game ranges (measured in OpenMM2, where this code comes from). Which of
// these MA's code calls, and through which wrapper, is recorded per function
// in docs/parity/ as the math library is ported (inferred until then).
//
// Not here, because IEEE 754 makes their results exact (or correctly
// rounded) everywhere: std::sqrt, std::fmod, std::remainder, std::floor,
// std::ceil, std::trunc, std::round / std::lround, std::abs, std::copysign.

namespace ma::libm {

double sin(double x);
double cos(double x);
double tan(double x);
double asin(double x);
double acos(double x);
double atan(double x);
double atan2(double y, double x);
double exp(double x);
double exp2(double x);
double log(double x);
double log2(double x);
double pow(double x, double y);

inline float sin(float x) { return static_cast<float>(sin(static_cast<double>(x))); }
inline float cos(float x) { return static_cast<float>(cos(static_cast<double>(x))); }
inline float tan(float x) { return static_cast<float>(tan(static_cast<double>(x))); }
inline float asin(float x) { return static_cast<float>(asin(static_cast<double>(x))); }
inline float acos(float x) { return static_cast<float>(acos(static_cast<double>(x))); }
inline float atan(float x) { return static_cast<float>(atan(static_cast<double>(x))); }
inline float atan2(float y, float x) {
    return static_cast<float>(atan2(static_cast<double>(y), static_cast<double>(x)));
}
inline float exp(float x) { return static_cast<float>(exp(static_cast<double>(x))); }
inline float exp2(float x) { return static_cast<float>(exp2(static_cast<double>(x))); }
inline float log(float x) { return static_cast<float>(log(static_cast<double>(x))); }
inline float log2(float x) { return static_cast<float>(log2(static_cast<double>(x))); }
inline float pow(float x, float y) {
    return static_cast<float>(pow(static_cast<double>(x), static_cast<double>(y)));
}
// sqrt(x^2 + y^2): the squares are exact in double, so this is the sum
// rounded once and its square root rounded twice (to double, then float).
float hypot(float x, float y);

} // namespace ma::libm
