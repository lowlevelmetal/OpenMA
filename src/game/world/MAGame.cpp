#include "game/world/MAGame.h"

#include "game/world/G02Pending.h"

namespace ma::game {

// MA 0x000115e0 MAGame::MAGame
MAGame::MAGame() = default;

// MA 0x00011600 MAGame::~MAGame (the screen is not deleted here, as in the
// original; EndLevelTransition always runs after BeginLevelTransition).
MAGame::~MAGame() = default;

// MA 0x00011610 MAGame::BeginLevelTransition
void MAGame::beginLevelTransition() {
    m_transition = g02_pending::LoadingScreen_Create("menus\\transition\\transition.ggf", true);
}

// MA 0x00011670 MAGame::EndLevelTransition
void MAGame::endLevelTransition() {
    if (m_transition != nullptr) {
        g02_pending::LoadingScreen_Destroy(m_transition);
        m_transition = nullptr;
    }
}

} // namespace ma::game
