#pragma once

// Unit G33's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's callers
// with the real call and deletes the stub; search for "MA_PENDING(0x<address>".
//
// Most are the menu widgets of unit G35 (MAComponentCycle, the barrel, and
// MAComponentSlider), which the menus' forms hold and the screens drive.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace ma::engine {
class GoGuiComponent;
class MoeEntity;
} // namespace ma::engine

namespace ma::game::g33_pending {

using engine::GoGuiComponent;

// --- G35: MAComponentCycle (constructor MA 0x000b9b70) --------------------------------------

// --- G35: MAComponentSlider (constructor MA 0x000a8a50) ----------------------------------------

// --- vfs / G01: the open log -----------------------------------------------------------------
// MA 0x000242f0 StreamIO::EnableOpenLog (G01 calls it through its own stub).
void StreamIO_EnableOpenLog(bool on);

// --- G40: the network game (MA 0x001b0600 CD1Net::Get) -----------------------------------------
std::int32_t CD1Net_Mode();   // +0x358 (1 Xbox Live)
bool CD1Net_LiveIconA();      // +0x701
bool CD1Net_LiveIconB();      // +0x702
std::uint32_t Net_PlayMask(); // 0x0034e19c
// MA 0x001aba60 (unnamed): a port's player is barred from the voice and
// the friends (true while pending: nothing offered).
bool CD1Net_Fn1aba60(std::int32_t port);
// MA 0x001a9cd0 (unnamed): a port's voice is off.
bool CD1Net_Fn1a9cd0(std::int32_t port);
// MA 0x001aedd0 (unnamed): a port's voice set on or off.
void CD1Net_Fn1aedd0(std::int32_t port, bool on);

// --- G39: the friends screen's requests (0x00384138, 0x00384139, 0x00384160) ---------------------
void OnlineFriends_Request(std::int32_t port);

// --- G05: MAMech (constructor MA 0x000f3cd0) ------------------------------------------------

} // namespace ma::game::g33_pending
