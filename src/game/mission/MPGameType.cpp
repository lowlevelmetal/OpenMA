#include "game/mission/MPGameType.h"

#include "game/entity/Nation.h"
#include "game/world/World.h"

#include <array>

namespace ma::game::mp_game_type {

namespace {

// MA 0x000fdeb0's jump table 0x000fdf74, as text ids.
constexpr std::array<std::uint32_t, kCount> kNameText = {
    0x7d07, 0x7da3, 0x7d10, 0x7da2, 0x7d11, 0x7da4, 0x7d0d, 0x7d12, 0x7da5, 0x7d0f, 0x7d0a, 0x7d0c, 0x7d13,
};

// MA 0x000fe100's table.
constexpr std::array<std::int32_t, kCount> kMenuOrder = {6, 10, 3, 9, 1, 11, 5, 12, 8, 2, 4, 7, 0};

} // namespace

// MA 0x000fdeb0 MPGameType::GetName
std::u16string name(std::int32_t type) {
    if (type < 0 || type >= kCount)
        return {};                                                          // 0x0052ab14
    return World::get().getText(kNameText[static_cast<std::size_t>(type)]); // MA 0x000cb1e0
}

// MA 0x000fdfb0 (unnamed)
std::u16string teamName(std::int32_t team, std::int32_t type) {
    if (type == 2)
        return World::get().getText(0x7d90 - (team != 0 ? 1u : 0u));
    return nation::teamName(team); // MA 0x001032a0
}

// MA 0x000fdfe0 MPGameType::IsScoreLimited
bool isScoreLimited(std::int32_t type) {
    switch (type) {
    case 0:
    case 1:
    case 2:
    case 3:
    case 6:
    case 9:
    case 10:
        return false;
    default:
        return true;
    }
}

// MA 0x000fe020 MPGameType::IsGrinder
bool isGrinder(std::int32_t type) {
    switch (type) {
    case 0:
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
        return false;
    default:
        return true;
    }
}

// MA 0x000fe060 MPGameType::IsTerritories
bool isTerritories(std::int32_t type) {
    return type == 12 || type == 8;
}

// MA 0x000fe080 MPGameType::IsKingOfTheHill
bool isKingOfTheHill(std::int32_t type) {
    return type == 5 || type == 11;
}

// MA 0x000fe0a0 MPGameType::IsLastManStanding
bool isLastManStanding(std::int32_t type) {
    return type == 9 || type == 1;
}

// MA 0x000fe0c0 MPGameType::IsFreeForAll
bool isFreeForAll(std::int32_t type) {
    switch (type) {
    case 0:
    case 1:
    case 2:
    case 3:
    case 5:
    case 6:
    case 8:
        return false;
    default:
        return true;
    }
}

// MA 0x000fe100 MPGameType::FromMenuIndex
std::int32_t fromMenuIndex(std::int32_t index) {
    if (index < 0 || index >= kCount)
        return 0;
    return kMenuOrder[static_cast<std::size_t>(index)];
}

// MA 0x000fe180 MPGameType::IsTeamGame
bool isTeamGame(std::int32_t type) {
    switch (type) {
    case 1:
    case 2:
    case 3:
    case 5:
    case 8:
        return true;
    default:
        return false;
    }
}

// MA 0x000fe1b0 (named maybe_MPGameType::AllowsTeamSelect)
bool allowsTeamSelect(std::int32_t type) {
    switch (type) {
    case 4:
    case 6:
    case 7:
    case 9:
    case 10:
    case 11:
    case 12:
        return false;
    default:
        return true;
    }
}

// MA 0x000fe1f0 (named maybe_MPGameType::HasRespawn)
bool hasRespawn(std::int32_t type) {
    switch (type) {
    case 0:
    case 3:
    case 4:
    case 5:
    case 7:
    case 8:
    case 10:
    case 11:
    case 12:
        return true;
    default:
        return false;
    }
}

// MA 0x000fe400 (unnamed)
std::int32_t maxSides(std::int32_t type) {
    if (type == 2)
        return 2;
    switch (type) {
    case 0:
    case 1:
    case 3:
    case 5:
    case 6:
    case 8:
        return 4;
    default:
        return 12;
    }
}

} // namespace ma::game::mp_game_type
