#include "game/frontend/G33Pending.h"

#include "core/Pending.h"

namespace ma::game::g33_pending {

// --- G35: MAComponentCycle ---------------------------------------------------------------------

// --- G35: MAComponentSlider ------------------------------------------------------------------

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

} // namespace ma::game::g33_pending
