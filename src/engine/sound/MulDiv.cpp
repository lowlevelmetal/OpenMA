#include "engine/sound/MulDiv.h"

namespace ma::engine {

// MA 0x001f4570 MulDiv
std::int32_t mulDiv(std::int32_t number, std::int32_t numerator, std::int32_t denominator) {
    const bool negativeNumber = number < 0;
    const bool negativeNumerator = numerator < 0;
    const bool negativeDenominator = denominator < 0;
    const std::uint32_t a = negativeNumber ? 0u - static_cast<std::uint32_t>(number) : static_cast<std::uint32_t>(number);
    const std::uint32_t b =
        negativeNumerator ? 0u - static_cast<std::uint32_t>(numerator) : static_cast<std::uint32_t>(numerator);
    const std::uint32_t c = negativeDenominator ? 0u - static_cast<std::uint32_t>(denominator)
                                                : static_cast<std::uint32_t>(denominator);
    // SAR of the magnitude's 32-bit pattern (only INT32_MIN has its top bit set).
    const auto half = static_cast<std::uint32_t>(static_cast<std::int32_t>(c) >> 1);
    const std::uint64_t product = static_cast<std::uint64_t>(a) * b + half;
    if (static_cast<std::uint32_t>(product >> 32) >= c)
        return -1; // the quotient overflows (or the denominator is 0)
    const auto quotient = static_cast<std::uint32_t>(product / c);
    // A quotient with its top bit set fails whatever the sign: a positive
    // result is refused on its sign bit (JS); a negative one is negated and
    // refused when the signed compare says greater than zero (JG), which NEG
    // of 0x80000000 also satisfies (it sets both SF and OF), so INT32_MIN is
    // never returned.
    if ((quotient & 0x80000000u) != 0)
        return -1;
    const auto magnitude = static_cast<std::int32_t>(quotient);
    // An odd number of negative operands: a negative result.
    return negativeNumber == (negativeNumerator == negativeDenominator) ? -magnitude : magnitude;
}

} // namespace ma::engine
