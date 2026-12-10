#include "game/frontend/G32Pending.h"

#include "core/Pending.h"

namespace ma::game::g32_pending {

// --- core, XAPI --------------------------------------------------------------------------------------

LaunchData& LaunchStore_get() {
    MA_PENDING(0x00022660, "LaunchStore::Get");
    static LaunchData store;
    return store;
}

std::uint32_t LaunchStore_launchType() {
    MA_PENDING(0x000224d0, "LaunchStore::LoadFromLaunchData (0x0033d8d0)");
    return 0;
}

std::uint32_t LaunchStore_titleMenu() {
    MA_PENDING(0x000224d0, "LaunchStore::LoadFromLaunchData (0x00365378)");
    return 0;
}

void App_LaunchNewImage(const std::vector<std::byte>* /*data*/) {
    MA_PENDING(0x00016636, "XLaunchNewImageA (the app's relaunch)");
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

// --- E06 ---------------------------------------------------------------------------------------------

bool FontManager_LoadFont(std::string_view /*path*/, engine::mgFont** /*out*/) {
    MA_PENDING(0x0021cb90, "FontManager::LoadFont");
    return false;
}

int Font_LineHeight(engine::mgFont* /*font*/) {
    MA_PENDING(0x0007b5f0, "mgFont line height");
    return 0;
}

void Font_Release(engine::mgFont* /*font*/) {
    MA_PENDING(0x0007b570, "mgFont release (slot 3)");
}

engine::TextWriter* TextWriter_Create() {
    MA_PENDING(0x0007b4d0, "TextWriter::TextWriter");
    return nullptr;
}

void TextWriter_Destroy(engine::TextWriter* /*writer*/) {
    MA_PENDING(0x0007b380, "TextWriter::~TextWriter");
}

void TextWriter_SetFont(engine::TextWriter* /*writer*/, engine::mgFont* /*font*/) {
    MA_PENDING(0x0007b540, "TextWriter::SetFont");
}

int TextWriter_TextWidth(engine::TextWriter* /*writer*/, std::u16string_view /*text*/) {
    MA_PENDING(0x0007ad70, "TextWriter text width");
    return 0;
}

void Sprite2D_FlushAll() {
    MA_PENDING(0x00048960, "Sprite2DMgr::FlushAll");
}

void Sprite2D_DrawTexture(engine::mgTexture* /*texture*/, const engine::GoGuiRect& /*source*/,
                          const engine::GoGuiRect& /*destination*/, const ColourBytes& /*colour*/,
                          int /*flags*/) {
    MA_PENDING(0x00048d00, "Sprite2DMgr draw texture");
}

bool MovieDesc_Load(std::string_view /*path*/, MovieDesc** out) {
    MA_PENDING(0x002066b0, "MovieDesc::Load");
    if (out != nullptr)
        *out = nullptr;
    return false;
}

void Movie_Destroy(MovieDesc* /*movie*/) {
    MA_PENDING(0x002066b0, "MovieDesc slot 0 (destructor)");
}

void Movie_Stop(MovieDesc* /*movie*/) {
    MA_PENDING(0x002066b0, "MovieDesc slot 2 (Stop)");
}

void Movie_Play(MovieDesc* /*movie*/, int /*flags*/) {
    MA_PENDING(0x002066b0, "MovieDesc slot 3 (Play)");
}

void Movie_Slot6(MovieDesc* /*movie*/) {
    MA_PENDING(0x002066b0, "MovieDesc slot 6");
}

bool Movie_IsPlaying(MovieDesc* /*movie*/) {
    MA_PENDING(0x002066b0, "MovieDesc slot 11 (IsPlaying)");
    return false;
}

void Movie_SetRect(MovieDesc* /*movie*/, int /*x*/, int /*y*/, int /*width*/, int /*height*/) {
    MA_PENDING(0x002066b0, "MovieDesc slot 12 (SetRect)");
}

void Movie_Update(MovieDesc* /*movie*/) {
    MA_PENDING(0x002066b0, "MovieDesc slot 20 (Update)");
}

void Movie_Render(MovieDesc* /*movie*/) {
    MA_PENDING(0x002066b0, "MovieDesc slot 22 (Render)");
}

// --- G01 ---------------------------------------------------------------------------------------------

void FrontEndMusic_Slot6(int /*value*/) {
    MA_PENDING(0x00011f40, "App::EnterFrontEnd's music stream (0x0035242c) slot 6");
}

// --- G03 ---------------------------------------------------------------------------------------------

bool GameOptions_IsMultiplayer() {
    MA_PENDING(0x000e52d0, "GameOptions +0x84");
    return false;
}

void GameOptions_SetMultiplayer(bool /*on*/) {
    MA_PENDING(0x000e52d0, "GameOptions +0x84 (set)");
}

bool GameOptions_Byte85() {
    MA_PENDING(0x000e52d0, "GameOptions +0x85");
    return false;
}

void GameOptions_SetByte85(bool /*on*/) {
    MA_PENDING(0x000e52d0, "GameOptions +0x85 (set)");
}

void GameOptions_SetByte86(bool /*on*/) {
    MA_PENDING(0x000e52d0, "GameOptions +0x86 (set)");
}

std::uint32_t GameOptions_MissionNumber() {
    MA_PENDING(0x000e52d0, "GameOptions +0x94");
    return 0;
}

std::int32_t GameOptions_FeObjectiveCount() {
    MA_PENDING(0x000e52d0, "GameOptions +0x98");
    return 0;
}

std::int32_t GameOptions_BriefingTextBase() {
    MA_PENDING(0x000e52d0, "GameOptions +0xa0");
    return 0;
}

std::int32_t GameOptions_MissionEndReason() {
    MA_PENDING(0x000e52d0, "GameOptions +0x11c");
    return 0;
}

int PlayerList_CountLocal() {
    MA_PENDING(0x000d2ec0, "PlayerList::CountLocal");
    return 0;
}

MoeEntity* PlayerList_GetLocal(int /*index*/) {
    MA_PENDING(0x000d2e70, "PlayerList::GetLocal");
    return nullptr;
}

MoeEntity* PlayerList_GetPlayer(int /*index*/) {
    MA_PENDING(0x000d2770, "PlayerList::GetPlayer");
    return nullptr;
}

int PlayerList_Size() {
    MA_PENDING(0x000d2770, "PlayerList size (0x00387cf4)");
    return 0;
}

bool PlayerList_LocalPadConnected(int /*index*/) {
    MA_PENDING(0x000d3460, "PlayerList local pad connected");
    return true;
}

int MAPlayer_GetPort(MoeEntity* /*player*/) {
    MA_PENDING(0x000d2390, "MAPlayer::GetPort");
    return 0;
}

std::u16string MAPlayer_Name(MoeEntity* /*player*/) {
    MA_PENDING(0x000d25d0, "MAPlayer name");
    return {};
}

std::int32_t MAPlayer_Nation(MoeEntity* /*player*/) {
    MA_PENDING(0x000d3fe0, "MAPlayer +0x90");
    return 0;
}

std::int32_t MAPlayer_ColourIndex(MoeEntity* /*player*/) {
    MA_PENDING(0x000d3fe0, "MAPlayer +0xa8");
    return 0;
}

std::int32_t MAPlayer_Stat(MoeEntity* /*player*/, int /*stat*/) {
    MA_PENDING(0x000d3fe0, "MAPlayer +0xec statistics slot 0");
    return 0;
}

// --- G27 ---------------------------------------------------------------------------------------------

std::u16string MPGameType_GetName(int /*type*/) {
    MA_PENDING(0x000fdeb0, "MPGameType::GetName");
    return {};
}

std::u16string MPGameType_TeamLabel(int /*team*/, int /*type*/) {
    MA_PENDING(0x000fdfb0, "MPGameType team label");
    return {};
}

bool MPGameType_IsScoreLimited(int /*type*/) {
    MA_PENDING(0x000fdfe0, "MPGameType::IsScoreLimited");
    return false;
}

bool MPGameType_IsGrinder(int /*type*/) {
    MA_PENDING(0x000fe020, "MPGameType::IsGrinder");
    return false;
}

bool MPGameType_IsTerritories(int /*type*/) {
    MA_PENDING(0x000fe060, "MPGameType::IsTerritories");
    return false;
}

bool MPGameType_IsTeamGame(int /*type*/) {
    MA_PENDING(0x000fe180, "MPGameType::IsTeamGame");
    return false;
}

std::int32_t MANationStats_Get(int /*stat*/, int /*nation*/) {
    MA_PENDING(0x00103200, "MANationStats::Get");
    return 0;
}

int Objectives_Current() {
    MA_PENDING(0x000fc210, "MissionObjectives current (0x00387ec8)");
    return 0;
}

bool Objectives_IsShown(int /*index*/) {
    MA_PENDING(0x000fc210, "MissionObjectives +0x00 (0x0038869c)");
    return false;
}

bool Objectives_IsDone(int /*index*/) {
    MA_PENDING(0x000fc210, "MissionObjectives +0x4c (0x003886e8)");
    return false;
}

std::uint32_t Objectives_TextId(int /*index*/) {
    MA_PENDING(0x000fc210, "MissionObjectives +0x08 (0x003886a4)");
    return 0;
}

std::int32_t MissionResult_Winner() {
    MA_PENDING(0x00103200, "the multiplayer winner (0x00388b18)");
    return 0;
}

void MissionResult_SetWinner(std::int32_t /*winner*/) {
    MA_PENDING(0x00103200, "the multiplayer winner (0x00388b18, set)");
}

// --- G30 ---------------------------------------------------------------------------------------------

std::uint32_t ChatterBox_PlayEvent(std::string_view /*name*/) {
    MA_PENDING(0x000d2060, "ChatterBox::PlayEvent");
    return 0;
}

void ChatterBox_StopEvent(std::uint32_t /*handle*/) {
    MA_PENDING(0x000d1290, "ChatterBox::StopEvent");
}

void ChatterBox_Update() {
    MA_PENDING(0x000d13a0, "ChatterBox::Update");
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

// --- G34 ---------------------------------------------------------------------------------------------

void Text_SetTextW(GoGuiComponent* /*text*/, std::u16string_view /*value*/) {
    MA_PENDING(0x0008ced0, "MAComponentDebugText::SetTextW");
}

void Text_SetText(GoGuiComponent* /*text*/, std::uint32_t /*textId*/) {
    MA_PENDING(0x0008d2b0, "MAComponentDebugText::SetText");
}

void Text_SetFontPath(GoGuiComponent* /*text*/, std::string_view /*path*/) {
    MA_PENDING(0x0008d3d0, "MAComponentDebugText FontPath");
}

void Text_SetFontColour(GoGuiComponent* /*text*/, int /*state*/, const ColourBytes& /*colour*/,
                        float /*alpha*/) {
    MA_PENDING(0x0008d3d0, "MAComponentDebugText +0xde (FontColor/FontAlpha)");
}

void Text_SetJustification(GoGuiComponent* /*text*/, int /*horizontal*/, int /*vertical*/) {
    MA_PENDING(0x0008d3d0, "MAComponentDebugText +0xd4 (justification)");
}

void Text_SetAllAlphas(GoGuiComponent* /*text*/, float /*alpha*/) {
    MA_PENDING(0x0008d3d0, "MAComponentDebugText +0xf8 (alphas)");
}

void Text_SetTypingStarted(GoGuiComponent* /*text*/, bool /*on*/) {
    MA_PENDING(0x0008d3d0, "MAComponentDebugText +0xc0");
}

void Text_SetTypingEnabled(GoGuiComponent* /*text*/, bool /*on*/) {
    MA_PENDING(0x0008d3d0, "MAComponentDebugText +0xc1");
}

bool Text_IsTypingFinished(GoGuiComponent* /*text*/) {
    MA_PENDING(0x0008c840, "MAComponentDebugText typing finished");
    return true;
}

bool Text_IsTypingFinishedAndEnabled(GoGuiComponent* /*text*/) {
    MA_PENDING(0x0008c860, "MAComponentDebugText typing finished and enabled");
    return false;
}

void Text_RestartTyping(GoGuiComponent* /*text*/) {
    MA_PENDING(0x0008ce60, "MAComponentDebugText restart typing");
}

void Health_SetMaximum(GoGuiComponent* /*bar*/, std::int32_t /*maximum*/) {
    MA_PENDING(0x0008b850, "MAComponentHealth +0xb0");
}

void Health_SetValue(GoGuiComponent* /*bar*/, std::int32_t /*value*/) {
    MA_PENDING(0x0008b850, "MAComponentHealth +0xb4");
}

void Image_SetTexture(GoGuiComponent* /*image*/, std::string_view /*path*/) {
    MA_PENDING(0x0008f380, "MAComponentImage::SetTexture");
}

void Image_SetTextureName(GoGuiComponent* /*image*/, std::string_view /*path*/) {
    MA_PENDING(0x0008f1a0, "MAComponentImage TextureName");
}

void ColorOverlay_Set(GoGuiComponent* /*overlay*/, const OverlaySettings& /*settings*/) {
    MA_PENDING(0x000a55b0, "MAComponentColorOverlay fields");
}

void ColorOverlay_SetColour(GoGuiComponent* /*overlay*/, const ColourBytes& /*colour*/, float /*alpha*/) {
    MA_PENDING(0x000a55b0, "MAComponentColorOverlay +0x99 (OverlayColor, OverlayAlpha)");
}

ControllerMonitor* ControllerMonitor_Create() {
    MA_PENDING(0x000c3a90, "controller monitor constructor");
    return nullptr;
}

void ControllerMonitor_ClearForm(ControllerMonitor* /*monitor*/) {
    MA_PENDING(0x000119d0, "controller monitor form cleared");
}

bool ControllerMonitor_HasForm(ControllerMonitor* /*monitor*/) {
    MA_PENDING(0x000c39f0, "controller monitor has a form");
    return false;
}

bool ControllerMonitor_PadsBack(ControllerMonitor* /*monitor*/) {
    MA_PENDING(0x000c3cb0, "controller monitor pads back");
    return true;
}

void ControllerMonitor_SetForm(ControllerMonitor* /*monitor*/, GoGuiForm* /*form*/) {
    MA_PENDING(0x000c3d20, "controller monitor set form");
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
