#include "game/frontend/G33Pending.h"

#include "core/Pending.h"

namespace ma::game::g33_pending {

// --- G35: MAComponentCycle ---------------------------------------------------------------------

std::int32_t Cycle_GetSelectedIndex(GoGuiComponent* /*cycle*/) {
    MA_PENDING(0x000b90f0, "MAComponentCycle::GetSelectedIndex");
    return 0;
}

void Cycle_Clear(GoGuiComponent* /*cycle*/) {
    MA_PENDING(0x000bc4a0, "MAComponentCycle::Clear");
}

void Cycle_AddItem(GoGuiComponent* /*cycle*/, std::u16string_view /*text*/, std::int32_t /*value*/,
                   std::int32_t /*data*/, bool /*flag*/) {
    MA_PENDING(0x000bc360, "MAComponentCycle::AddItem");
}

void Cycle_SetSelected(GoGuiComponent* /*cycle*/, std::int32_t /*index*/, bool /*flag*/) {
    MA_PENDING(0x000b8440, "MAComponentCycle::SetSelected");
}

void Cycle_Helper_b8340(GoGuiComponent* /*cycle*/) {
    MA_PENDING(0x000b8340, "MAComponentCycle::Helper_b8340");
}

std::u16string Cycle_GetSelectedText(GoGuiComponent* /*cycle*/) {
    MA_PENDING(0x000b86a0, "MAComponentCycle::GetSelectedText");
    return {};
}

std::string Cycle_SelectedName(GoGuiComponent* /*cycle*/) {
    MA_PENDING(0x000b8630, "MAComponentCycle::Helper_b8630");
    return {};
}

// --- G35: MAComponentSlider ------------------------------------------------------------------

std::optional<float> Slider_GetValue(GoGuiComponent* /*slider*/) {
    MA_PENDING(0x000a8980, "MAComponentSlider::GetValue");
    return std::nullopt;
}

void Slider_SetPosition(GoGuiComponent* /*slider*/, float /*position*/) {
    MA_PENDING(0x000a8990, "MAComponentSlider::Helper_a8990");
}

// --- vfs / G01 ----------------------------------------------------------------------------------

void StreamIO_EnableOpenLog(bool /*on*/) {
    MA_PENDING(0x000242f0, "StreamIO::EnableOpenLog (vfs)");
}

// --- G40 -----------------------------------------------------------------------------------------

std::int32_t CD1Net_Mode() {
    MA_PENDING(0x001b0600, "CD1Net +0x358");
    return 0;
}

bool CD1Net_LiveIconA() {
    MA_PENDING(0x001b0600, "CD1Net +0x701");
    return false;
}

bool CD1Net_LiveIconB() {
    MA_PENDING(0x001b0600, "CD1Net +0x702");
    return false;
}

std::uint32_t Net_PlayMask() {
    MA_PENDING(0x001b0600, "the play mask (0x0034e19c)");
    return 0;
}

bool CD1Net_Fn1aba60(std::int32_t /*port*/) {
    MA_PENDING(0x001aba60, "CD1Net (a port barred from the voice)");
    return true;
}

bool CD1Net_Fn1a9cd0(std::int32_t /*port*/) {
    MA_PENDING(0x001a9cd0, "CD1Net (a port's voice off)");
    return false;
}

void CD1Net_Fn1aedd0(std::int32_t /*port*/, bool /*on*/) {
    MA_PENDING(0x001aedd0, "CD1Net (a port's voice set)");
}

// --- G39 -----------------------------------------------------------------------------------------

void OnlineFriends_Request(std::int32_t /*port*/) {
    MA_PENDING(0x0009be10, "MAMenuOnlineFriends (0x00384138, 0x00384139, 0x00384160)");
}

// --- G05: MAMech -------------------------------------------------------------------------------

std::int32_t MAMech_MechType(engine::MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x4bc (the mech type)");
    return 0;
}

} // namespace ma::game::g33_pending
