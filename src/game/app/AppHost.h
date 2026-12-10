#pragma once

// OpenMA: what the ported App needs from the application around it
// (app::GameScreen implements it). Not in the original, whose App owned the
// console: it presented its own pictures, read the clock and slept.

#include <cstdint>

namespace ma::render {
class Device;
}

namespace ma::game {

class AppHost {
public:
    virtual ~AppHost() = default;

    // The RHI device the renderer draws with (the RenderWindow App::InitRenderer
    // gives Renderer::Init; the original's window word App+0x5c).
    virtual render::Device* rhi() = 0;

    // The frame clock read in the middle of a game frame (MA 0x0001c5f0
    // FrameClock::Now's real clock): blocking work inside a game frame (the
    // front end's archive mounting before its timer tick, a modal dialog's
    // frames) sees the real time pass on top of the game frame's reading.
    virtual double frameClockNow() = 0;

    // A picture was presented outside the application's drawn frames (the
    // loading screen's progress, the front end's first picture, a modal
    // dialog's frames): the host ends the RHI frame, handles the window's
    // events and begins the next frame, so the next picture can be drawn.
    virtual void pictureOutsideDrawFrame() = 0;

    // The original's Sleep(ms) (the waits of the boot and the direct mission
    // launch).
    virtual void sleepMs(std::uint32_t ms) = 0;

    // The soft relaunch has torn the game down and boots it again: what the
    // host keeps for the game's process (the file layer's mounted archives)
    // starts again as at the first boot.
    virtual void processRestarting() {}
};

} // namespace ma::game
