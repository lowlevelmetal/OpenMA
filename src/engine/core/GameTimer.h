#pragma once

// The game's timer: the state MA 0x0001f280 Timer::Tick keeps in globals
// (0x003643e0-0x00364620, local/re/maps/boot.md 6.2), one per process. The
// game reads its integer outputs directly: gameTimeMs (0x00364608) is read
// by about 45 functions (MoeEntityLibrary::CreateEntity stamps it as the
// creation time, the modifiers schedule by it, rumble and the HUD time by
// it), frameDtMs (0x003645f8) by fewer. The original's App ticks it once per
// frame (GameSession::Frame, unit G01).
//
// The data is statically initialised in the original (no constructor runs),
// so the timer is simply a process-wide object here.

#include "core/Timer.h"

namespace ma::engine {

Timer& gameTimer();

} // namespace ma::engine
