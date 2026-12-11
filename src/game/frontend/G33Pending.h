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
// MA 0x000b90f0 MAComponentCycle::GetSelectedIndex: the selected item's value.
std::int32_t Cycle_GetSelectedIndex(GoGuiComponent* cycle);
// MA 0x000bc4a0 MAComponentCycle::Clear
void Cycle_Clear(GoGuiComponent* cycle);
// MA 0x000bc360 MAComponentCycle::AddItem(text, value, data, flag)
void Cycle_AddItem(GoGuiComponent* cycle, std::u16string_view text, std::int32_t value, std::int32_t data,
                   bool flag);
// MA 0x000b8440 MAComponentCycle::SetSelected(index, flag)
void Cycle_SetSelected(GoGuiComponent* cycle, std::int32_t index, bool flag);
// MA 0x000b8340 (named MAComponentCycle::Helper_b8340): called after the
// items are added.
void Cycle_Helper_b8340(GoGuiComponent* cycle);
// MA 0x000b86a0 MAComponentCycle::GetSelectedText: the selected item's text
// (empty for none).
std::u16string Cycle_GetSelectedText(GoGuiComponent* cycle);
// MA 0x000b8630 (named MAComponentCycle::Helper_b8630): the selected item's
// narrow data text (MAComponentCycleMission's mission name).
std::string Cycle_SelectedName(GoGuiComponent* cycle);

// --- G35: MAComponentSlider (constructor MA 0x000a8a50) ----------------------------------------
// MA 0x000a8980 MAComponentSlider::GetValue: the position, 0-1 (the float
// the FPU returns). OpenMA: nothing while pending (the menu then changes no
// volume).
std::optional<float> Slider_GetValue(GoGuiComponent* slider);
// MA 0x000a8990 (named MAComponentSlider::Helper_a8990): the position set
// (a float argument, 0-1).
void Slider_SetPosition(GoGuiComponent* slider, float position);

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
// +0x4bc: the 'Mech's type (0 while pending).
std::int32_t MAMech_MechType(engine::MoeEntity* mech);

} // namespace ma::game::g33_pending
