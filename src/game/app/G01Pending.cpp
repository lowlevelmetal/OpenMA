// Unit G01's pending stubs (G01Pending.h): each logs once (MA_PENDING) and
// returns a neutral value.
#include "game/app/G01Pending.h"

#include "core/Pending.h"
#include "engine/gogui/GoGuiManager.h"

namespace ma::game::g01_pending {

// --- vfs ----------------------------------------------------------------------------------------

void StreamIO_EnableOpenLog(bool /*on*/) {
    MA_PENDING(0x000242f0, "StreamIO::EnableOpenLog (vfs)");
}

void StreamIO_SetOpenLogCallback(void (* /*callback*/)(std::uint32_t, const char*), std::uint32_t /*arg*/) {
    MA_PENDING(0x00024300, "StreamIO::SetOpenLogCallback (vfs)");
}

void ContentCache_Clear() {
    MA_PENDING(0x00025d30, "ContentCache::Clear (vfs)");
}

// --- G40, G41, N03 ----------------------------------------------------------------------------------

void CD1Net_Update() {
    MA_PENDING(0x001b0f90, "CD1Net::Update");
}

std::int32_t CD1Net_PollStatus() {
    MA_PENDING(0x001abf50, "(the network's status)");
    return 0;
}

void CD1Net_KeepAlive(bool /*on*/) {
    MA_PENDING(0x001ad0d0, "(the network kept alive)");
}

void CD1Net_NetGameSlot13() {
    MA_PENDING(0x001b0240, "CD1Net (the network game interface's slot 13)");
}

void CD1Net_Pump1b2380() {
    MA_PENDING(0x001b2380, "(the network pumped)");
}

void CD1Net_Pump1ad3f0() {
    MA_PENDING(0x001ad3f0, "(the network pumped)");
}

void MANetGame_CheckWinConditions() {
    MA_PENDING(0x001b0b30, "MANetGame::CheckWinConditions");
}

bool CD1Net_SessionAlive() {
    MA_PENDING(0x001ac2d0, "(the network session alive)");
    return true;
}

bool CD1Net_IsFatal(std::int32_t /*status*/) {
    MA_PENDING(0x001b21a0, "(a fatal network error)");
    return false;
}

std::u16string CD1Net_ErrorText(std::int32_t /*status*/) {
    MA_PENDING(0x001b21d0, "(a network error's text)");
    return {};
}

void CD1Net_FormatStatus(std::int32_t /*status*/, std::u16string* /*out*/) {
    MA_PENDING(0x001ac330, "(a network status's text)");
}

void CD1Net_EndOfGame(bool /*flag*/) {
    MA_PENDING(0x001aa6a0, "(the network told the game ended)");
}

void CD1Net_Shutdown() {
    MA_PENDING(0x001afe60, "CD1Net::Shutdown");
}

void CLobby_SetLoading(bool /*on*/) {
    MA_PENDING(0x001aa380, "CLobby::Get (+0xfac2)");
}

std::vector<std::byte> XOnline_SessionBlob() {
    MA_PENDING(0x002384b1, "(the Xbox Live session, 500 bytes)");
    return std::vector<std::byte>(500);
}

} // namespace ma::game::g01_pending
