#pragma once

// The mission's statistics as the triggers and actions read them (unit G27;
// local/re/maps/ai.md 3.2): the global statistics User1..User8 (indices
// 0-7, kept in the array 0x00388ad8) and the computed TimeLeft (8), Alive
// (9) and Dead (10); and the nation statistics, the sum of a statistic over
// the players of a nation (MATriggerStatCompare, MAActionStatInc, the HUD's
// scoreboard and d1Net's victory announcer).

#include <array>
#include <cstdint>

namespace ma::game {

class MAGlobalStats {
public:
    static constexpr std::int32_t kTimeLeft = 8;
    static constexpr std::int32_t kAlive = 9;
    static constexpr std::int32_t kDead = 10;
    static constexpr std::int32_t kCount = 11;

    // MA 0x00103100 MAGlobalStats::Get: TimeLeft from the network game (the
    // World's MA 0x000c72a0, net hook slot 15), Alive the players whose mech
    // lives (MA 0x00103090), Dead the other players; the stored value
    // otherwise. OpenMA: an index outside 0-10 gives 0 (the original reads
    // beyond the array).
    static std::int32_t get(std::int32_t index);
    // MA 0x00103150 MAGlobalStats::Set: stores the value (also for 8-10,
    // which Get never reads back) and answers what Get would.
    static std::int32_t set(std::int32_t index, std::int32_t value);
    // The stored values (OpenMA, for tests and for clearing).
    static std::array<std::int32_t, kCount>& values();
};

class MANationStats {
public:
    // MA 0x00103200 (named maybe_MANationStats::Get): statistic `stat` summed
    // over the players of `nation` (player +0x90), through each player's
    // statistics object (+0xec, slot 0); for statistic 24 (Nation
    // Objectives) the nation's objective-type markers count too (MA
    // 0x00177d00, MAObjectiveType::CountForNation).
    static std::int32_t get(std::int32_t stat, std::int32_t nation);
    // MA 0x001031a0 (unnamed; OpenMA: MANationStats::IsNationPresent): some
    // player belongs to `nation`.
    static bool isNationPresent(std::int32_t nation);

    static constexpr std::int32_t kNationObjectives = 24;
};

} // namespace ma::game
