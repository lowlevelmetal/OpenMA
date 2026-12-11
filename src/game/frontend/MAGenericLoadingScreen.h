#pragma once

// MAGenericLoadingScreen (RuntimeClass, parent MAGoGuiDispatch; vtable
// 0x2f3f38, 27 slots, 0x54 bytes, descriptor 0x34b830; frontend map 3.5):
// the attract mode ("Attract Screen"), Movie\AttractMode\AttractMode.mgv
// full screen over the paused front-end music; a button pressed, a pad
// inserted or removed, or the movie's end goes back (or to the main menu).

#include "game/frontend/MAGoGuiDispatch.h"

#include <memory>

namespace ma::engine {
class Movie;
} // namespace ma::engine

namespace ma::game {

class MAGenericLoadingScreen : public MAGoGuiDispatch {
public:
    // MA 0x000a2940 MAGenericLoadingScreen::ctor: no movie, not kept on the
    // back stack.
    MAGenericLoadingScreen();
    // MA 0x000a2a50 MAGenericLoadingScreen::dtor, MA 0x000a2b70 (deleting).
    ~MAGenericLoadingScreen() override;
    // MA 0x000a29e0 MAGenericLoadingScreen::Create (0x54 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();
    // slot 0 MA 0x000a2930 MAGenericLoadingScreen::GetRuntimeClass (descriptor 0x34b830)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 5 MA 0x000a2b10 MAGenericLoadingScreen::Update: while the movie
    // plays and no button is pressed nor pad inserted or removed,
    // GoGuiDispatch::Update; else the menu stack popped (0) or, when it
    // cannot pop, MAMenuMain. OpenMA: the movie's update (slot 20), which the
    // original's RenderUnderlay ran after drawing, ends the game frame here
    // (PLAN 4.11).
    std::uint32_t update() override;
    // slot 7 MA 0x000a29b0 MAGenericLoadingScreen::RenderUnderlay: the movie
    // placed on the 640 x 480 screen (slot 12) and drawn (slot 22).
    void renderUnderlay() override;
    // slot 8 MA 0x000a2960 MAGenericLoadingScreen::GetDescription.
    const char* description() const override { return "Attract Screen"; }
    // slot 13 MA 0x000a2ac0 MAGenericLoadingScreen::Open: MAGoGuiDispatch::Open,
    // the front-end music paused, the movie loaded and played once.
    void open() override;
    // slot 14 MA 0x000a2970 MAGenericLoadingScreen::Close: MAGoGuiDispatch::Close,
    // the movie unloaded and deleted, the music resumed.
    void close() override;

    engine::Movie* movie() const { return m_movie; }

private:
    void releaseMovie();

    engine::Movie* m_movie = nullptr; // +0x50, owned
};

} // namespace ma::game
