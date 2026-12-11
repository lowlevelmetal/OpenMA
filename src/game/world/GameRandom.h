#pragma once

// The game's random number singleton (MA 0x00384980, 0x9d4 bytes: an
// MTRandom; local/re/maps/boot.md 10, numerics.md 8). It is reseeded from
// GetTickCount() when constructed, so the original's draws from it differ
// run to run (Game::PickTeamSpawnPoint's spawn choice). OpenMA seeds it from
// the clock too (World::tickCount, which reads an input recording's clock
// while one plays back), unless OPENMA_DEBUG_SEED gives a seed (tests,
// replays).

#include "core/Random.h"

#include <cstdint>
#include <optional>

namespace ma::game {

class GameRandom : public MTRandom {
public:
    // MA 0x000c74a0 GameRandom::Get: the singleton, constructed on first use.
    static GameRandom& get();
    // The singleton when it exists.
    static GameRandom* instance();
    // ~World deletes it (MA 0x000cadc0).
    static void destroy();

    // MA 0x00120660 GameRandom::GameRandom: the singleton pointer set first,
    // the MTRandom constructed (seed 4357), then Seed(GetTickCount()).
    GameRandom();
    // MA 0x001206c0 (filed under G13 by the plan): the singleton cleared.
    ~GameRandom();
    GameRandom(const GameRandom&) = delete;
    GameRandom& operator=(const GameRandom&) = delete;

    // OpenMA: the seed the constructor uses, OPENMA_DEBUG_SEED when set (a
    // decimal or 0x number), else GetTickCount() (World::tickCount).
    static std::uint32_t constructionSeed();
    // OpenMA (tests): a seed that overrides the environment until cleared.
    static void setSeedOverride(std::optional<std::uint32_t> seed);
};

} // namespace ma::game
