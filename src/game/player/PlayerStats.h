#pragma once

// A player's statistics (vtable 0x002fa3e8, 4 slots, 0x68 bytes; unit G03,
// the plan's Class_2fa3e8): 25 integer counters, created when the MAPlayer is
// activated (MAPlayer +0xec). Some read as sums of others: 3 adds 2 and 1, 4
// is (2 - 1) - 6 on top of its own count, 10 adds 9 and 8, 13 adds 12 and 11,
// 22 adds 21 and 20. Counter 0x17 counts destroyed objectives; the meaning of
// the others is the weapon, mission and network code's (units G08, G29, G40).

#include <array>
#include <cstdint>

namespace ma::game {

class PlayerStats {
public:
    static constexpr int kCount = 25;

    // The constructor (inline in MA 0x000d4150): the vtable, then Reset.
    PlayerStats() { reset(); }
    PlayerStats(const PlayerStats&) = delete;
    PlayerStats& operator=(const PlayerStats&) = delete;

    // slot 0 (+0x00) MA 0x00102f70: counter i, with the derived ones summed
    // (each through this slot, in the order 3: 2, 1; 4: 2, 1, 6; 10: 9, 8;
    // 13: 12, 11; 22: 21, 20).
    virtual std::int32_t get(int i) const;
    // slot 1 (+0x04) MA 0x00103050: counter i = value, then slot 0 asked for
    // it (the answer unused).
    virtual void set(int i, std::int32_t value);
    // slot 2 (+0x08) MA 0x00102f50: every counter 0.
    virtual void reset();
    // slot 3 (+0x0c) MA 0x000d25e0: the deleting destructor.
    virtual ~PlayerStats() = default;

private:
    std::array<std::int32_t, kCount> m_counts{}; // +0x04
};

} // namespace ma::game
