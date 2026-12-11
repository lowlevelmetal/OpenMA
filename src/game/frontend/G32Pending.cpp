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

bool SaveDrive_HasSaveGame() {
    MA_PENDING(0x001f4e1a, "XFindFirstSaveGame");
    return false;
}

bool Drive_FreeBytes(std::string_view /*drive*/, std::uint64_t* /*freeBytes*/) {
    MA_PENDING(0x00018384, "GetDiskFreeSpaceExA");
    return false;
}

// --- G33 ---------------------------------------------------------------------------------------------

void MACampaignManager_PersistProfileNames() {
    MA_PENDING(0x000892b0, "MACampaignManager::PersistProfileNames");
}

void Campaign_SetMissionSelect(bool /*on*/) {
    MA_PENDING(0x0008a4e0, "MACampaignManager mission select (0x00383c88)");
}

bool Campaign_Flag383a74() {
    MA_PENDING(0x0008a4e0, "MACampaignManager flag 0x00383a74");
    return false;
}

void Campaign_SetFlag383a75(bool /*on*/) {
    MA_PENDING(0x0008a4e0, "MACampaignManager flag 0x00383a75");
}

// --- G35 ---------------------------------------------------------------------------------------------

void List_SetColumnWidth(GoGuiComponent* /*list*/, int /*column*/, int /*width*/) {
    MA_PENDING(0x000aab40, "MAComponentList column width");
}

void List_SetHeader(GoGuiComponent* /*list*/, int /*column*/, std::u16string_view /*text*/) {
    MA_PENDING(0x000aba90, "MAComponentList header");
}

void List_Clear(GoGuiComponent* /*list*/) {
    MA_PENDING(0x000ac5e0, "MAComponentList clear");
}

std::uintptr_t List_AddRow(GoGuiComponent* /*list*/, std::u16string_view /*text*/) {
    MA_PENDING(0x000ac500, "MAComponentList add row");
    return 0;
}

void List_SetCell(GoGuiComponent* /*list*/, std::uintptr_t /*row*/, int /*column*/,
                  std::u16string_view /*text*/) {
    MA_PENDING(0x000abad0, "MAComponentList set cell");
}

void List_SetRowColour(GoGuiComponent* /*list*/, std::uintptr_t /*row*/, std::int32_t /*colour*/) {
    MA_PENDING(0x000aa960, "MAComponentList row colour");
}

std::u16string List_GetCell(GoGuiComponent* /*list*/, int /*row*/, int /*column*/) {
    MA_PENDING(0x000aaa00, "MAComponentList get cell");
    return {};
}

void List_SelectRow(GoGuiComponent* /*list*/, int /*row*/) {
    MA_PENDING(0x000aaa70, "MAComponentList select row");
}

int List_RowCount(GoGuiComponent* /*list*/) {
    MA_PENDING(0x000ac070, "MAComponentList row count ((+0x98 - +0x94) / 0x14, MA 0x00082ea0)");
    return 0;
}

void List_SetFontPath(GoGuiComponent* /*list*/, std::string_view /*path*/) {
    MA_PENDING(0x000ac070, "MAComponentList font path");
}

void List_SetRowHeight(GoGuiComponent* /*list*/, int /*height*/) {
    MA_PENDING(0x000ac070, "MAComponentList +0x13c");
}

void List_SetByte142(GoGuiComponent* /*list*/, bool /*on*/) {
    MA_PENDING(0x000ac070, "MAComponentList +0x142");
}

// --- G36 ---------------------------------------------------------------------------------------------

void MsnSound_SetIndex(GoGuiComponent* /*sound*/, int /*index*/) {
    MA_PENDING(0x000adbf0, "MAComponentMsnSound slot 22");
}

std::uint32_t MsnSound_Play(GoGuiComponent* /*sound*/) {
    MA_PENDING(0x000add70, "MAComponentMsnSound slot 24");
    return 0;
}

void MsnSound_Stop(GoGuiComponent* /*sound*/) {
    MA_PENDING(0x000adc30, "MAComponentMsnSound slot 25");
}

// --- G40 / G41 ---------------------------------------------------------------------------------------

int CD1Net_GameType() {
    MA_PENDING(0x001b0240, "CD1Net +0x350");
    return 0;
}

int CD1Net_Mode() {
    MA_PENDING(0x001b0240, "CD1Net +0x358");
    return 0;
}

bool CD1Net_IsHostByte32b() {
    MA_PENDING(0x001b0240, "CD1Net +0x32b");
    return false;
}

bool CD1Net_ShowLiveIcon() {
    MA_PENDING(0x001b0240, "CD1Net +0x701");
    return false;
}

std::uint32_t CD1Net_Slot1() {
    MA_PENDING(0x001b0240, "CD1Net +0x364");
    return 0;
}

std::uint32_t CD1Net_Slot2() {
    MA_PENDING(0x001b0240, "CD1Net +0x368");
    return 0;
}

std::vector<std::vector<std::byte>> CD1Net_RecentPlayers() {
    MA_PENDING(0x001b0240, "CD1Net +0x0c recent players");
    return {};
}

void CD1Net_EndLiveSession() {
    MA_PENDING(0x001b1450, "CD1Net end of the Live session");
}

void CD1Net_ForEachPlayer(bool (* /*callback*/)(NetPlayerRecord* record, GoGuiComponent* list),
                          GoGuiComponent* /*list*/) {
    MA_PENDING(0x001ab570, "CD1Net for each player");
}

bool NetPlayerRecord_IsLeaving(const NetPlayerRecord* /*record*/) {
    MA_PENDING(0x001ab570, "network player record +0x2c / +0x26");
    return true;
}

bool NetPlayerRecord_IsWaiting(const NetPlayerRecord* /*record*/) {
    MA_PENDING(0x001adbe0, "network player +0xc3");
    return false;
}

std::u16string NetPlayerRecord_Name(const NetPlayerRecord* /*record*/) {
    MA_PENDING(0x001ab570, "network player record name");
    return {};
}

bool NetGame_HasTimeLimit() {
    MA_PENDING(0x001a9ce0, "the network game's time limit");
    return false;
}

X87 NetGame_RemainingSeconds() {
    MA_PENDING(0x001a9d30, "the network game's time left");
    return 0.0;
}

std::uint32_t Net_PlayMask() {
    MA_PENDING(0x001b0240, "the play mask (0x0034e19c)");
    return 0;
}

std::uint32_t Net_GuestMask() {
    MA_PENDING(0x001b0240, "the guest mask (0x003898e4)");
    return 0;
}

} // namespace ma::game::g32_pending
