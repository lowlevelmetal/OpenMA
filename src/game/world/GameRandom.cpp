#include "game/world/GameRandom.h"

#include <chrono>
#include <cstdlib>
#include <string>

namespace ma::game {

namespace {
GameRandom* g_instance = nullptr; // 0x384980
std::optional<std::uint32_t> g_seedOverride;
} // namespace

// MA 0x000c74a0 GameRandom::Get
GameRandom& GameRandom::get() {
    if (g_instance == nullptr)
        new GameRandom(); // the constructor publishes itself
    return *g_instance;
}

GameRandom* GameRandom::instance() {
    return g_instance;
}

void GameRandom::destroy() {
    delete g_instance; // the destructor clears the pointer
}

// MA 0x00120660 GameRandom::GameRandom
GameRandom::GameRandom() {
    g_instance = this;
    seed(constructionSeed());
}

// MA 0x001206c0
GameRandom::~GameRandom() {
    g_instance = nullptr;
}

std::uint32_t GameRandom::constructionSeed() {
    if (g_seedOverride)
        return *g_seedOverride;
    if (const char* text = std::getenv("OPENMA_DEBUG_SEED"); text != nullptr && *text != '\0')
        return static_cast<std::uint32_t>(std::strtoul(text, nullptr, 0));
    // GetTickCount(): milliseconds since boot; the steady clock's count.
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<std::uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now).count());
}

void GameRandom::setSeedOverride(std::optional<std::uint32_t> seed) {
    g_seedOverride = seed;
}

} // namespace ma::game
