#pragma once

// Free functions of unit G28 that are no class's own: the radius triggers'
// helper sphere, and the statistics helpers next to MATriggerTimer in the
// original (the editor's stat names that MATriggerStatCompare and
// MAActionStatInc offer, and the count MAGlobalStats::Get answers for the
// "Alive" and "Dead" statistics).

#include "core/Math.h"

#include <array>
#include <cstdint>
#include <string_view>

namespace ma::engine {
class SDS;
}

namespace ma::game {

// The scene's spatial database the radius triggers query: World::Get (MA
// 0x000cb000), then its +0x18 getter (MA 0x00070b30). OpenMA: a test can put
// a database of its own in the World's place (the World makes its database
// only with a scene manager, which needs a renderer); null restores the
// World's.
engine::SDS* triggerSpatialDatabase();
void setTriggerSpatialDatabaseForTests(engine::SDS* sds);

// MA 0x00170cd0 (unnamed; slot 19 of MATriggerRadius and
// MATriggerNationRadius): RenderHelper::Get, then a 20-segment sphere of the
// radius around the point in the colour whose bytes are ff 00 00 40.
void drawTriggerSphere(const Vec3& centre, float radius);

// The global statistics' names (the table 0x0034c3e8, 11 entries; the
// editor's choices for m_nGlobalStat): User1..8, TimeLeft, Alive, Dead.
inline constexpr std::array<std::string_view, 11> kGlobalStatNames = {
    "Global Stat User1",    "Global Stat User2", "Global Stat User3", "Global Stat User4",
    "Global Stat User5",    "Global Stat User6", "Global Stat User7", "Global Stat User8",
    "Global Stat TimeLeft", "Global Stat Alive", "Global Stat Dead",
};
// The player and nation statistics' names (the table 0x0034c418, 25 entries;
// the editor's choices for m_nStat). The spellings are the original's.
inline constexpr std::array<std::string_view, 25> kNationStatNames = {
    "Unknown",
    "Mech Friendy Kills",
    "Mech Enemy Kills",
    "Mech Kills (Friendy + Enemy)",
    "Frags (Enemy - Friendly - Suicide)",
    "Deaths",
    "Killed Self",
    "Tonage Killed",
    "Damage Friendly Inflicted",
    "Damage Enemy Inflicted",
    "Damage Inflicted",
    "Damage Friendly Received",
    "Damage Enemy Received",
    "Damage Received",
    "Friendly Building",
    "Enemy Building",
    "Shots Fired",
    "Shots Hit",
    "Score",
    "Time Use",
    "Time Contested",
    "Time Uncontested",
    "Time Objective",
    "Killed Objectives",
    "Nation Objectives",
};

// MA 0x00103070 (unnamed): the name of global statistic `index`. OpenMA: an
// index outside the table answers an empty name (the original reads past it).
std::string_view globalStatName(std::int32_t index);
// MA 0x00103080 (unnamed): the name of nation statistic `index` (the same
// OpenMA bound).
std::string_view nationStatName(std::int32_t index);

// MA 0x00103090 (unnamed; OpenMA: CountAlivePlayerMechs): the players whose
// vehicle is kind of MAMech with its byte +0x8ec set, over the player table
// 0x387cf4 (MAGlobalStats::Get answers it for "Alive" and the players minus
// it for "Dead").
std::int32_t countAlivePlayerMechs();

} // namespace ma::game
