#pragma once

// The nations (MAEntity +0x90, key "Nation") and the eight teams of the
// multiplayer games, as the code around MAEntity converts between them
// (unit G04; local/re/maps/mech.md 1, objects.md 4.4).
//
// The team table (MA 0x0034c4a4, eight dwords) gives the nation of each team
// index: 1, 2, 3, 4, 7, 8, 9, 10. Nation 0 is no nation, 5 and 6 are the two
// that have no team (they have names of their own).

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace ma::game::nation {

// MA 0x0034c4a4: the nation of each team index.
inline constexpr std::array<std::int32_t, 8> kTeamNations = {1, 2, 3, 4, 7, 8, 9, 10};

// MA 0x001032e0 (unnamed; OpenMA: Nation::FromTeamIndex): the table's entry
// (the original reads it unchecked; OpenMA answers 0 outside 0..7).
std::int32_t fromTeamIndex(std::int32_t team);

// MA 0x001032f0 Nation::ToTeamIndex: the first team index whose nation it is,
// -1 when none.
std::int32_t toTeamIndex(std::int32_t nation);

// MA 0x001032a0 (unnamed; OpenMA: Nation::TeamName): the text of team index
// `team`: text id 0x7d1f + team for 0..7, 0x7db4 + team from 8 on, the empty
// string below 0 (World::GetText).
std::u16string teamName(std::int32_t team);

// MA 0x00103490 (unnamed; OpenMA: Nation::Name): a nation's text: a team's
// nation the team's text (0x7d1f + index), nation 0 text 0x7d8c, 5 text
// 0x7d8d, 6 text 0x7d8e, anything else the empty string.
std::u16string name(std::int32_t nation);

} // namespace ma::game::nation
