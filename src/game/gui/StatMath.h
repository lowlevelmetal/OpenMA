#pragma once

// The 32-bit integer arithmetic of the stat-linked components (unit G36):
// the original's IMUL, ADD and SUB wrap and its CDQ / IDIV truncates toward zero.

#include <cstdint>

namespace ma::game::stat_math {

// IMUL: the 32-bit product, which wraps.
constexpr std::int32_t mul32(std::int32_t a, std::int32_t b) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(a) * static_cast<std::uint32_t>(b));
}

// ADD: the 32-bit sum, which wraps.
constexpr std::int32_t add32(std::int32_t a, std::int32_t b) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(a) + static_cast<std::uint32_t>(b));
}

// SUB: the 32-bit difference, which wraps.
constexpr std::int32_t sub32(std::int32_t a, std::int32_t b) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(a) - static_cast<std::uint32_t>(b));
}

// CDQ / IDIV of a non-zero divisor, truncating toward zero. OpenMA: INT_MIN
// / -1 (a divide error in the original) gives INT_MIN.
constexpr std::int32_t div32(std::int32_t a, std::int32_t b) {
    if (b == -1)
        return static_cast<std::int32_t>(0u - static_cast<std::uint32_t>(a));
    return a / b;
}

} // namespace ma::game::stat_math
