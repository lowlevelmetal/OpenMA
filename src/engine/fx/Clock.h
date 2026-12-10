#pragma once

// The effect sequencer's clock (mgFX::Clock, vtable 0x2ecd1c, one slot, 0x14
// bytes; local/re/maps/fx.md 4.2). Every mgFX::Sequencer embeds one at +0x248
// (the analysis listed it as the sequencer's base class; the sequencer's
// constructor builds it as a member). It counts whole milliseconds of the
// game's timer: the frame step frameDtMs (MA 0x003645f8) and the game time
// gameTimeMs (MA 0x00364608), both from Timer::Tick (engine/core/GameTimer.h).
// The parity record is docs/parity/E11-fx-sequencer.md.

#include <cstdint>

namespace ma::engine::mgfx {

class Clock {
public:
    // The run state (+0x04).
    enum State : std::int32_t {
        kStopped = 0,
        kRunning = 1,
        kPaused = 2, // no function of the game sets it
    };

    // MA 0x0005fee0 Clock::Clock: stopped, start = now = previous = the game
    // time.
    Clock();
    // slot 0 MA 0x0005fe20 Clock::`scalar deleting dtor', MA 0x0005fe00
    // Clock::~Clock (only the vtable reset).
    virtual ~Clock() = default;

    // MA 0x0005fe40 Clock::Reset: stopped, start = now = previous = the game
    // time.
    void reset();
    // MA 0x0005fec0 Clock::Start: running, start = now = previous = the game
    // time.
    void start();
    // MA 0x0005fe60 Clock::Update, with t = now + the frame step: stopped,
    // now = previous = start = 0; running, previous = now and now = t;
    // paused, start, previous and now all move by the frame step (the
    // elapsed time stands still). Anything else changes nothing. 32-bit
    // wrapping arithmetic.
    void update();
    // MA 0x0005fe10 Clock::GetElapsedMs: now - start (32 bits, unsigned).
    std::uint32_t elapsedMs() const { return m_now - m_start; }

    State state() const { return static_cast<State>(m_state); }
    std::uint32_t now() const { return m_now; }
    std::uint32_t previous() const { return m_previous; }
    std::uint32_t startTime() const { return m_start; }

private:
    std::int32_t m_state = kStopped; // +0x04
    std::uint32_t m_now = 0;         // +0x08
    std::uint32_t m_previous = 0;    // +0x0c
    std::uint32_t m_start = 0;       // +0x10
};

} // namespace ma::engine::mgfx
