#include "game/frontend/G32Pending.h"

#include "core/Pending.h"

namespace ma::game::g32_pending {

// --- core, XAPI --------------------------------------------------------------------------------------

std::uint32_t LaunchStore_launchType() {
    MA_PENDING(0x000224d0, "LaunchStore::LoadFromLaunchData (0x0033d8d0)");
    return 0;
}

std::uint32_t LaunchStore_titleMenu() {
    MA_PENDING(0x000224d0, "LaunchStore::LoadFromLaunchData (0x00365378)");
    return 0;
}

void App_LaunchDashboardMemory() {
    MA_PENDING(0x00016636, "XLaunchNewImageA (the dashboard)");
}

bool Drive_FreeBytes(std::string_view /*drive*/, std::uint64_t* /*freeBytes*/) {
    MA_PENDING(0x00018384, "GetDiskFreeSpaceExA");
    return false;
}

// --- G40 / G41 ---------------------------------------------------------------------------------------

bool CD1Net_IsHostByte32b() {
    MA_PENDING(0x001b0240, "CD1Net +0x32b");
    return false;
}

bool CD1Net_ShowLiveIcon() {
    MA_PENDING(0x001b0240, "CD1Net +0x701");
    return false;
}

std::vector<std::vector<std::byte>> CD1Net_RecentPlayers() {
    MA_PENDING(0x001b0240, "CD1Net +0x0c recent players");
    return {};
}

void CD1Net_EndLiveSession() {
    MA_PENDING(0x001b1450, "CD1Net end of the Live session");
}

std::uint32_t Net_GuestMask() {
    MA_PENDING(0x001b0240, "the guest mask (0x003898e4)");
    return 0;
}

} // namespace ma::game::g32_pending
