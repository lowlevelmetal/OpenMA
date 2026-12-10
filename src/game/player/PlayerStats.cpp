#include "game/player/PlayerStats.h"

namespace ma::game {

namespace {

// The 32-bit additions of the original (they wrap rather than overflow).
std::int32_t add(std::int32_t a, std::int32_t b) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(a) + static_cast<std::uint32_t>(b));
}
std::int32_t sub(std::int32_t a, std::int32_t b) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(a) - static_cast<std::uint32_t>(b));
}

} // namespace

// MA 0x00102f70
std::int32_t PlayerStats::get(int i) const {
    std::int32_t derived = 0;
    switch (i) {
    case 3: {
        const std::int32_t a = get(2);
        const std::int32_t b = get(1);
        return add(add(m_counts[3], a), b);
    }
    case 4: {
        const std::int32_t a = get(2);
        const std::int32_t b = get(1);
        const std::int32_t c = get(6);
        return add(m_counts[4], sub(sub(a, b), c));
    }
    case 10:
        derived = get(9);
        derived = add(derived, get(8));
        break;
    case 13:
        derived = get(12);
        derived = add(derived, get(11));
        break;
    case 22:
        derived = get(21);
        derived = add(derived, get(20));
        break;
    default:
        break;
    }
    // OpenMA: an index outside the counters reads 0 (the original reads past
    // the object).
    if (i < 0 || i >= kCount)
        return derived;
    return add(m_counts[static_cast<std::size_t>(i)], derived);
}

// MA 0x00103050
void PlayerStats::set(int i, std::int32_t value) {
    if (i >= 0 && i < kCount) // OpenMA: the original writes anywhere
        m_counts[static_cast<std::size_t>(i)] = value;
    (void)get(i);
}

// MA 0x00102f50
void PlayerStats::reset() {
    m_counts.fill(0);
}

} // namespace ma::game
