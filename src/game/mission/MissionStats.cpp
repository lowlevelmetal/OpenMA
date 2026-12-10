#include "game/mission/MissionStats.h"

#include "game/entity/MAEntity.h"
#include "game/mission/G27Pending.h"
#include "game/mission/MAObjectiveType.h"
#include "game/mission/triggers/TriggerHelpers.h"
#include "game/player/MAPlayer.h"
#include "game/world/World.h"

namespace ma::game {

namespace pending = g27_pending;

namespace {

// The value Get answers for the computed statistics, the stored one
// otherwise.
std::int32_t computed(std::int32_t index, std::int32_t stored) {
    if (index == MAGlobalStats::kTimeLeft)
        return World::get().netSlot15(); // MA 0x000c72a0
    if (index == MAGlobalStats::kAlive)
        return countAlivePlayerMechs();
    if (index == MAGlobalStats::kDead) {
        const std::int32_t alive = countAlivePlayerMechs();
        return static_cast<int>(PlayerList::players().size()) - alive;
    }
    return stored;
}

bool inRange(std::int32_t index) {
    return index >= 0 && index < MAGlobalStats::kCount;
}

// The nation of a player (MAPlayer +0x90, its MAEntity nation). OpenMA: a
// player that is no MAEntity (a stand-in) has none.
bool playerOfNation(engine::MoeEntity* player, std::int32_t nation) {
    const MAEntity* e = asMAEntity(player);
    return e != nullptr && e->nation() == nation;
}

} // namespace

std::array<std::int32_t, MAGlobalStats::kCount>& MAGlobalStats::values() {
    static std::array<std::int32_t, kCount> stats{}; // 0x00388ad8
    return stats;
}

// MA 0x00103100 MAGlobalStats::Get
std::int32_t MAGlobalStats::get(std::int32_t index) {
    const std::int32_t stored = inRange(index) ? values()[static_cast<std::size_t>(index)] : 0;
    return computed(index, stored);
}

// MA 0x00103150 MAGlobalStats::Set
std::int32_t MAGlobalStats::set(std::int32_t index, std::int32_t value) {
    if (inRange(index))
        values()[static_cast<std::size_t>(index)] = value;
    return computed(index, value);
}

// MA 0x00103200 (named maybe_MANationStats::Get)
std::int32_t MANationStats::get(std::int32_t stat, std::int32_t nation) {
    std::int32_t total = 0;
    if (stat == kNationObjectives)
        total = MAObjectiveType::countForNation(nation); // MA 0x00177d00
    const int count = static_cast<int>(PlayerList::players().size());
    for (int i = 0; i < count; ++i) {
        engine::MoeEntity* player = PlayerList::getPlayer(i, nullptr);
        if (playerOfNation(player, nation))
            total += pending::MAPlayer_GetStat(player, stat);
    }
    return total;
}

// MA 0x001031a0 (unnamed; OpenMA: MANationStats::IsNationPresent)
bool MANationStats::isNationPresent(std::int32_t nation) {
    const int count = static_cast<int>(PlayerList::players().size());
    for (int i = 0; i < count; ++i) {
        if (playerOfNation(PlayerList::getPlayer(i, nullptr), nation))
            return true;
    }
    return false;
}

} // namespace ma::game
