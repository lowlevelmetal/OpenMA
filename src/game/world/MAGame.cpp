#include "game/world/MAGame.h"

#include "game/app/LoadingScreen.h"

namespace ma::game {

// MA 0x000115e0 MAGame::MAGame
MAGame::MAGame() = default;

// MA 0x00011600 MAGame::~MAGame (the screen is not deleted here, as in the
// original; EndLevelTransition always runs after BeginLevelTransition).
MAGame::~MAGame() = default;

// MA 0x00011610 MAGame::BeginLevelTransition
void MAGame::beginLevelTransition() {
    m_transition = new LoadingScreen("menus\\transition\\transition.ggf", true); // 0x78 bytes, MA 0x00015ea0
}

// MA 0x00011670 MAGame::EndLevelTransition
void MAGame::endLevelTransition() {
    if (m_transition != nullptr) {
        delete m_transition; // slot 0 (1): MA 0x00015cd0
        m_transition = nullptr;
    }
}

} // namespace ma::game
