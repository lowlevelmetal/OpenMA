#pragma once

// MAGame (MA vtable 0x002e8024, 13 slots, 0xcc bytes; local/re/maps/
// gameobj.md 1): the Game the App creates (App+0x10, GameOptions+0x124).
// It shows the transition screen (menus\transition\transition.ggf) while
// RestartLevel reloads a level, instead of Game's activation progress bar.

#include "game/world/Game.h"

namespace ma::game {

class LoadingScreen;

class MAGame : public Game {
public:
    // MA 0x000115e0 MAGame::MAGame: no transition screen.
    MAGame();
    // slot 2 MA 0x000116a0 (scalar deleting), MA 0x00011600 MAGame::~MAGame
    ~MAGame() override;

    // slot 11 (+0x2c) MA 0x00011610 MAGame::BeginLevelTransition: a
    // LoadingScreen of menus\transition\transition.ggf (flag 1) at +0xc8.
    void beginLevelTransition() override;
    // slot 12 (+0x30) MA 0x00011670 MAGame::EndLevelTransition: the screen's
    // deleting destructor, +0xc8 cleared.
    void endLevelTransition() override;

    LoadingScreen* transitionScreen() const { return m_transition; } // +0xc8

private:
    LoadingScreen* m_transition = nullptr; // +0xc8
};

} // namespace ma::game
