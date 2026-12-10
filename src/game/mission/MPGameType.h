#pragma once

// The multiplayer game types (unit G27): thirteen types, 0-12, numbered as
// the lobby and the mission table store them; the menus list them in another
// order (FromMenuIndex). The predicates are the game's own switch tables;
// their names are ours, from their callers (the HUD's scoreboard, the
// multiplayer menus, d1Net's victory rules).

#include <cstdint>
#include <string>

namespace ma::game::mp_game_type {

inline constexpr std::int32_t kCount = 13;

// MA 0x000fdeb0 MPGameType::GetName: the type's name from the text table
// (ids 0x7d07, 0x7da3, 0x7d10, 0x7da2, 0x7d11, 0x7da4, 0x7d0d, 0x7d12,
// 0x7da5, 0x7d0f, 0x7d0a, 0x7d0c, 0x7d13 for 0-12); another type gives the
// empty string (0x0052ab14).
std::u16string name(std::int32_t type);
// MA 0x000fdfb0 (unnamed; OpenMA: MPGameType::TeamName(team, type)): in
// type 2 the two sides' names (text 0x7d90 for team 0, 0x7d8f otherwise),
// else the nation's team name (MA 0x001032a0).
std::u16string teamName(std::int32_t team, std::int32_t type);
// MA 0x000fdfe0 MPGameType::IsScoreLimited: all but 0, 1, 2, 3, 6, 9, 10.
bool isScoreLimited(std::int32_t type);
// MA 0x000fe020 MPGameType::IsGrinder: 6, and any value outside 0-12.
bool isGrinder(std::int32_t type);
// MA 0x000fe060 MPGameType::IsTerritories: 8 and 12.
bool isTerritories(std::int32_t type);
// MA 0x000fe080 MPGameType::IsKingOfTheHill: 5 and 11.
bool isKingOfTheHill(std::int32_t type);
// MA 0x000fe0a0 MPGameType::IsLastManStanding: 1 and 9.
bool isLastManStanding(std::int32_t type);
// MA 0x000fe0c0 MPGameType::IsFreeForAll: all but 0, 1, 2, 3, 5, 6, 8.
bool isFreeForAll(std::int32_t type);
// MA 0x000fe100 MPGameType::FromMenuIndex: the type at a menu position
// (6, 10, 3, 9, 1, 11, 5, 12, 8, 2, 4, 7, 0). OpenMA: a position outside
// 0-12 gives 0 (the original reads its stack beyond the table).
std::int32_t fromMenuIndex(std::int32_t index);
// MA 0x000fe180 MPGameType::IsTeamGame: 1, 2, 3, 5 and 8.
bool isTeamGame(std::int32_t type);
// MA 0x000fe1b0 (named maybe_MPGameType::AllowsTeamSelect): all but 4, 6,
// 7, 9, 10, 11, 12.
bool allowsTeamSelect(std::int32_t type);
// MA 0x000fe1f0 (named maybe_MPGameType::HasRespawn): 0, 3, 4, 5, 7, 8,
// 10, 11, 12.
bool hasRespawn(std::int32_t type);
// MA 0x000fe400 (unnamed; OpenMA: MPGameType::MaxSides): 2 for type 2; 4 for
// 0, 1, 3, 5, 6, 8; 12 otherwise. The multiplayer menus (MA 0x0009ee50,
// 0x000a0880) compare a count with it less one; what it limits is inferred.
std::int32_t maxSides(std::int32_t type);

} // namespace ma::game::mp_game_type
