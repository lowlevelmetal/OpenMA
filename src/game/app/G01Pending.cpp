// Unit G01's pending stubs (G01Pending.h): each logs once (MA_PENDING) and
// returns a neutral value.
#include "game/app/G01Pending.h"

#include "core/Pending.h"
#include "engine/gogui/GoGuiManager.h"

namespace ma::game::g01_pending {

namespace {

const std::string& emptyString() {
    static const std::string s;
    return s;
}

} // namespace

// --- E06 ---------------------------------------------------------------------------------------

engine::Sprite2DMgr* SpriteBatch_Get() {
    MA_PENDING(0x000111d0, "SpriteBatch::Get (Sprite2DMgr, E06)");
    return nullptr;
}

engine::RenderHelper* RenderHelper_Get() {
    MA_PENDING(0x00011900, "RenderHelper::Get (E06)");
    return nullptr;
}

void Sprite2DMgr_DrawTexture(engine::Sprite2DMgr* /*batch*/, engine::mgTexture* /*texture*/,
                             const std::int32_t (& /*source*/)[4], const std::int32_t (& /*destination*/)[4],
                             const std::uint8_t (& /*color*/)[4], std::int32_t /*flag*/) {
    MA_PENDING(0x00048d00, "Sprite2DMgr (draw a texture)");
}

void Sprite2DMgr_DrawRect(engine::Sprite2DMgr* /*batch*/, const std::int32_t (& /*rect*/)[4],
                          const std::uint8_t (& /*color*/)[4], void* /*material*/) {
    MA_PENDING(0x00047a20, "Sprite2DMgr::DrawRect");
}

std::u16string Text_Widen(std::string_view /*text*/) {
    MA_PENDING(0x0007ae00, "Text (narrow to wide)");
    return {};
}

// --- E13 ----------------------------------------------------------------------------------------

void* Terrain_Instance() {
    MA_PENDING(0x000debc0, "MATerrain (the terrain 0x387d38)");
    return nullptr;
}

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

// --- G03 ----------------------------------------------------------------------------------------

bool GameOptions_IsMultiplayer() {
    MA_PENDING(0x000e5620, "GameOptions::Get (+0x84)");
    return false;
}

void GameOptions_SetMultiplayer(bool /*on*/) {
    MA_PENDING(0x000e5620, "GameOptions::Get (set +0x84)");
}

std::uint32_t GameOptions_MissionNumber() {
    MA_PENDING(0x000e5620, "GameOptions::Get (+0x94)");
    return 0;
}

MoeEntity* PlayerList_GetPlayer(int /*index*/, engine::MoeEntityLibrary* /*library*/) {
    MA_PENDING(0x000d2770, "PlayerList::GetPlayer");
    return nullptr;
}

std::size_t PlayerList_Count() {
    MA_PENDING(0x000d2770, "PlayerList::GetPlayer (the table 0x387cf4's size)");
    return 0;
}

MoeEntity* MAPlayer_GetVehicle(MoeEntity* /*player*/) {
    MA_PENDING(0x000d2880, "MAPlayer::GetVehicle");
    return nullptr;
}

// --- G05 ----------------------------------------------------------------------------------------

const std::string& MAMech_SkinName(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech (+0x9ac, the skin)");
    return emptyString();
}

void MAMech_SetSkinName(MoeEntity* /*mech*/, const std::string& /*skin*/) {
    MA_PENDING(0x000f3cd0, "MAMech (set +0x9ac)");
}

void MAMech_GetMultiplayerSkinName(MoeEntity* /*mech*/, int /*index*/) {
    MA_PENDING(0x000f4eb0, "MAMech::GetMultiplayerSkinName");
}

// --- G08 ----------------------------------------------------------------------------------------

void MAWeaponLoadout_ClearRefreshFlag() {
    MA_PENDING(0x000c62a0, "MAWeaponLoadout::Update (its flag 0x384970)");
}

// --- G15 ----------------------------------------------------------------------------------------

MoeEntity* CameraManager_FindDefaultCamera() {
    MA_PENDING(0x000dcfe0, "CameraManager::FindDefaultCamera");
    return nullptr;
}

void CameraManager_InitPlayerCameras() {
    MA_PENDING(0x000dd6c0, "CameraManager::InitPlayerCameras");
}

bool MACamera_DebugEnabled(MoeEntity* /*camera*/) {
    MA_PENDING(0x001409f0, "MACamera (+0xb8)");
    return false;
}

float MACamera_Float(MoeEntity* /*camera*/, std::uint32_t /*offset*/) {
    MA_PENDING(0x001409f0, "MACamera (a float field)");
    return 0.0f;
}

LoadLog* LoadLog_Create() {
    MA_PENDING(0x000ddc10, "the load log (0x160 bytes)");
    return nullptr;
}

void LoadLog_Open(LoadLog* /*log*/, std::string_view /*path*/) {
    MA_PENDING(0x000dd910, "the load log (open)");
}

void LoadLog_Close(LoadLog* /*log*/) {
    MA_PENDING(0x000dd9f0, "the load log (close)");
}

void LoadLog_Record(LoadLog* /*log*/, MoeEntity* /*entity*/) {
    MA_PENDING(0x000de1e0, "the load log (record an entity)");
}

bool LoadLog_ShowEntityInitErrors(LoadLog* /*log*/) {
    MA_PENDING(0x000ddc10, "the load log (its records for World::ShowEntityInitErrors)");
    return true;
}

// --- G21, G27 -------------------------------------------------------------------------------------

void PowerUps_Shutdown() {
    MA_PENDING(0x000cf630, "(App::Shutdown's power-ups)");
}

// --- G30 ------------------------------------------------------------------------------------------

void ChatterBox_Get() {
    MA_PENDING(0x000d2220, "ChatterBox::Get");
}

void ChatterBox_Update() {
    MA_PENDING(0x000d13a0, "ChatterBox::Update");
}

// --- G32 ------------------------------------------------------------------------------------------

std::int32_t MAFrontEnd_RunModalMessageBox(const std::u16string* /*text*/, const std::u16string* /*title*/,
                                           int /*buttons*/, const MessageBoxParams* /*params*/,
                                           ModalCallback /*callback*/, void* /*app*/, int /*flag*/) {
    MA_PENDING(0x00085d20, "MAFrontEnd::RunModalMessageBox");
    return 0;
}

void MASingleHUDScreen_HandleEvent(engine::GoGuiDispatch* /*hud*/, std::uintptr_t /*a*/,
                                   std::uintptr_t /*b*/) {
    MA_PENDING(0x00083860, "(an event to the HUD screen)");
}

// --- G33 ------------------------------------------------------------------------------------------

void MACampaignManager_CreateDefaultProfile() {
    MA_PENDING(0x00089ac0, "MACampaignManager::CreateDefaultProfile");
}

void MACampaignManager_OnMissionEnd(bool /*completed*/) {
    MA_PENDING(0x00089d60, "MACampaignManager::OnMissionEnd");
}

bool MACampaignManager_Active() {
    MA_PENDING(0x00089d60, "MACampaignManager (the flag 0x383a74)");
    return false;
}

// --- G34 ------------------------------------------------------------------------------------------

void MAComponentHealth_SetValues(engine::GoGuiComponent* /*bar*/, std::int32_t /*total*/,
                                 std::int32_t /*done*/) {
    MA_PENDING(0x0008b850, "MAComponentHealth (set +0xb0, +0xb4)");
}

// --- G40, G41, N03 ----------------------------------------------------------------------------------

void CD1Net_Get() {
    MA_PENDING(0x001b0600, "CD1Net::Get");
}

void CD1Net_SetListener(AppNetListener* /*listener*/) {
    MA_PENDING(0x001b0240, "CD1Net (+0x5f8, the listener)");
}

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

void CD1Net_FormatStatus(std::int32_t /*status*/, std::string* /*out*/) {
    MA_PENDING(0x001ac330, "(a network status's text)");
}

void CD1Net_EndOfGame(bool /*flag*/) {
    MA_PENDING(0x001aa6a0, "(the network told the game ended)");
}

void CD1Net_PlaceStartingMechs() {
    MA_PENDING(0x001b2a90, "CD1Net::PlaceStartingMechs");
}

void CD1Net_SessionStart() {
    MA_PENDING(0x001b27b0, "(the network session started)");
}

bool CD1Net_PreloadDone() {
    MA_PENDING(0x001a9ce0, "(the network's pre-load)");
    return false;
}

void CD1Net_PreloadSync() {
    MA_PENDING(0x001aaca0, "(the network's pre-load synchronised)");
}

void CD1Net_StartMatch1ac2b0() {
    MA_PENDING(0x001ac2b0, "(the network match started)");
}

void CD1Net_StartMatch1ac290() {
    MA_PENDING(0x001ac290, "(the network match started)");
}

void CD1Net_StartMatch1af190() {
    MA_PENDING(0x001af190, "(the network match started)");
}

void CD1Net_PreLoad() {
    MA_PENDING(0x001b3090, "(the network before the load)");
}

std::int32_t CD1Net_Mode() {
    MA_PENDING(0x001b0240, "CD1Net (+0x358)");
    return 0;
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
