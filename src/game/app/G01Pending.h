#pragma once

// Calls of unit G01 (the App) into original functions that are not ported yet
// (local/re/port/PLAN.md 4.7). Each stub logs once (MA_PENDING) and returns a
// neutral value; the unit that ports the target replaces the stub's callers
// and deletes the stub (search for "MA_PENDING(0x<address>").
//
// The App drives almost every system of the game. Where it reads or writes a
// field of an object whose class is not ported yet, the stub is an accessor
// named after the class and the field, and cites the class's constructor (or
// its singleton getter), so that the unit porting the class finds it with the
// same search. Objects of classes not ported yet are opaque pointers of
// forward-declared classes.

#include "core/Vector.h"
#include "core/X87.h"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ma::engine {
class GoGuiComponent;
class GoGuiDispatch;
class GoGuiForm;
class GoGuiManager;
class MoeEntity;
class MoeEntityLibrary;
class mgD3DRenderer;
class mgTexture;
class Sprite2DMgr;
class RenderHelper;
class TextWriter;
} // namespace ma::engine

namespace ma::game {

class AppNetListener;
class AppFrameCallback;
class LoadLog;
class MenuClassList;
class ResourceCache;

namespace g01_pending {

using engine::MoeEntity;

// --- E06: the 2D layer and text ---------------------------------------------------------------
// MA 0x000111d0 SpriteBatch::Get: the Sprite2DMgr singleton (0x35128c, 0x18c bytes, constructor MA
// 0x00048a20), made on first use. Its address is in G01's range, but the object is E06's and the engine
// (E07, E08) calls it too, so it belongs with its class (G01's hand-off: reassigned to E06).
engine::Sprite2DMgr* SpriteBatch_Get();
// MA 0x00011900 RenderHelper::Get: the debug-shape helper singleton (0x352488, 0x38 bytes, constructor
// MA 0x00048fa0), made on first use; reassigned to E06 likewise.
engine::RenderHelper* RenderHelper_Get();
// MA 0x00048d00: a textured quad, the source rectangle of the texture to the destination rectangle of
// the 640x480 screen, in a colour, the last argument 1.
void Sprite2DMgr_DrawTexture(engine::Sprite2DMgr* batch, engine::mgTexture* texture,
                             const std::int32_t (&source)[4], const std::int32_t (&destination)[4],
                             const std::uint8_t (&color)[4], std::int32_t flag);
// MA 0x00047a20 Sprite2DMgr::DrawRect(rect, colour, material): a filled rectangle.
void Sprite2DMgr_DrawRect(engine::Sprite2DMgr* batch, const std::int32_t (&rect)[4],
                          const std::uint8_t (&color)[4], void* material);
// MA 0x0007ae00: a narrow string widened (its static buffer).
std::u16string Text_Widen(std::string_view text);

// --- E13: the terrain ---------------------------------------------------------------------------
// The terrain 0x387d38 (set with the MATerrain, G17, MA 0x000debc0) and MA 0x00061280
// Terrain::GetWorldSizeX, MA 0x000612a0 Terrain::GetWorldSizeZ.
void* Terrain_Instance();

// --- vfs: missing from the file layer's port (docs/parity/files.md) ------------------------------
// MA 0x000242f0 StreamIO::EnableOpenLog, MA 0x00024300 StreamIO::SetOpenLogCallback (the -loadorder
// logger), MA 0x00025d30 ContentCache::Clear.
void StreamIO_EnableOpenLog(bool on);
void StreamIO_SetOpenLogCallback(void (*callback)(std::uint32_t mode, const char* path), std::uint32_t arg);
void ContentCache_Clear();

// --- G03: game options, players --------------------------------------------------------------
bool GameOptions_IsMultiplayer(); // +0x84
void GameOptions_SetMultiplayer(bool on);
std::uint32_t GameOptions_MissionNumber();    // +0x94
// MA 0x000d2770 PlayerList::GetPlayer(index, library) (the table 0x387cf4) and its size.
MoeEntity* PlayerList_GetPlayer(int index, engine::MoeEntityLibrary* library);
std::size_t PlayerList_Count();
MoeEntity* MAPlayer_GetVehicle(MoeEntity* player);                   // MA 0x000d2880

// --- G05: MAMech ------------------------------------------------------------------------------
const std::string& MAMech_SkinName(MoeEntity* mech);               // +0x9ac
void MAMech_SetSkinName(MoeEntity* mech, const std::string& skin); // +0x9ac
void MAMech_GetMultiplayerSkinName(MoeEntity* mech, int index);    // MA 0x000f4eb0

// --- G08: weapons -----------------------------------------------------------------------------
// The flag 0x384970 MA 0x000c62a0 (MAWeaponLoadout::Update) reads: cleared at the end of a session.
void MAWeaponLoadout_ClearRefreshFlag();

// --- G15: cameras, the load log ----------------------------------------------------------------
// MA 0x00011820 CameraManager::Get, MA 0x000dcfe0 CameraManager::FindDefaultCamera, MA 0x000dd6c0
// CameraManager::InitPlayerCameras.
MoeEntity* CameraManager_FindDefaultCamera();
void CameraManager_InitPlayerCameras();
// The default camera's byte +0xb8 and its floats (MACamera, MA 0x001409f0 MACamera::MACamera): the
// debug camera text reads them by offset.
bool MACamera_DebugEnabled(MoeEntity* camera);
float MACamera_Float(MoeEntity* camera, std::uint32_t offset);
// The load log (0x352484, 0x160 bytes, constructor MA 0x000ddc10, made by MA 0x00011890
// MissionTextFile::Get): MA 0x000dd910 Open(path), MA 0x000dd9f0 Close, MA 0x000de1e0 Record(entity) (an
// entity that did not activate), and the records World::ShowEntityInitErrors lists.
LoadLog* LoadLog_Create();
void LoadLog_Open(LoadLog* log, std::string_view path);
void LoadLog_Close(LoadLog* log);
void LoadLog_Record(LoadLog* log, MoeEntity* entity);
bool LoadLog_ShowEntityInitErrors(LoadLog* log);

// --- G21, G27: mission state -------------------------------------------------------------------
// MA 0x000cf630 (unnamed): App::Shutdown's.
void PowerUps_Shutdown();

// --- G30: ChatterBox -----------------------------------------------------------------------------
// MA 0x000d2220 ChatterBox::Get (0x387c78, made on first use), MA 0x000d13a0 ChatterBox::Update, MA
// 0x000d15d0 ChatterBox::StopAll, MA 0x000d1200 ChatterBox::DestroyInstance.
void ChatterBox_Get();
void ChatterBox_Update();

// --- G32: the front end ----------------------------------------------------------------------------
// The message box's parameters (0x1c bytes at least: the size at +0x0 and +0x4, a word at +0x8, a colour at
// +0x18; MA 0x00084f00 sets the defaults).
struct MessageBoxParams {
    std::int32_t width = 0;     // +0x0
    std::int32_t height = 0;    // +0x4
    std::int32_t word8 = 0;     // +0x8
    std::uint8_t color[4] = {}; // +0x18
};
// MA 0x00085d20 MAFrontEnd::RunModalMessageBox(0, text, title, buttons, params, callback, context, flag, 0):
// the box shown until it is closed; the button chosen. A null title is none.
using ModalCallback = std::uint32_t (*)(void* context, int phase, void* app);
std::int32_t MAFrontEnd_RunModalMessageBox(const std::u16string* text, const std::u16string* title,
                                           int buttons, const MessageBoxParams* params,
                                           ModalCallback callback, void* app, int flag);
// MA 0x00083860 (unnamed): an event forwarded to the HUD screen.
void MASingleHUDScreen_HandleEvent(engine::GoGuiDispatch* hud, std::uintptr_t a, std::uintptr_t b);

// --- G33: the campaign ------------------------------------------------------------------------------
// MA 0x00089ac0 MACampaignManager::CreateDefaultProfile, MA 0x00089d60 MACampaignManager::OnMissionEnd,
// the campaign's flag 0x383a74.
void MACampaignManager_CreateDefaultProfile();
void MACampaignManager_OnMissionEnd(bool completed);
bool MACampaignManager_Active();

// --- G34: the loading screen's components ----------------------------------------------------------
void MAComponentHealth_SetValues(engine::GoGuiComponent* bar, std::int32_t total, std::int32_t done);

// --- G40, G41, N03: the network ------------------------------------------------------------------
// CD1Net (MA 0x001b0600 CD1Net::Get, the singleton 0x389830).
void CD1Net_Get();
void CD1Net_SetListener(AppNetListener* listener);    // +0x5f8
void CD1Net_Update();                                 // MA 0x001b0f90
std::int32_t CD1Net_PollStatus();                     // MA 0x001abf50(&status)
void CD1Net_KeepAlive(bool on);                       // MA 0x001ad0d0
void CD1Net_NetGameSlot13();                          // the network game interface's slot 13 (+4, +0x34)
void CD1Net_Pump1b2380();                             // MA 0x001b2380
void CD1Net_Pump1ad3f0();                             // MA 0x001ad3f0
void MANetGame_CheckWinConditions();                  // MA 0x001b0b30
bool CD1Net_SessionAlive();                           // MA 0x001ac2d0
bool CD1Net_IsFatal(std::int32_t status);             // MA 0x001b21a0
std::u16string CD1Net_ErrorText(std::int32_t status); // MA 0x001b21d0(status, 0)
void CD1Net_FormatStatus(std::int32_t status, std::string* out); // MA 0x001ac330
void CD1Net_EndOfGame(bool flag);                                // MA 0x001aa6a0
void CD1Net_PlaceStartingMechs();                                // MA 0x001b2a90
void CD1Net_SessionStart();                                      // MA 0x001b27b0
bool CD1Net_PreloadDone();                                       // MA 0x001a9ce0
void CD1Net_PreloadSync();                                       // MA 0x001aaca0
void CD1Net_StartMatch1ac2b0();                                  // MA 0x001ac2b0
void CD1Net_StartMatch1ac290();                                  // MA 0x001ac290
void CD1Net_StartMatch1af190();                                  // MA 0x001af190
void CD1Net_PreLoad();                                           // MA 0x001b3090
std::int32_t CD1Net_Mode();                                      // +0x358 (1: Xbox Live)
void CD1Net_Shutdown();                                          // MA 0x001afe60
void CLobby_SetLoading(bool on);                                 // MA 0x001aa380 CLobby::Get, +0xfac2
std::vector<std::byte> XOnline_SessionBlob();                    // MA 0x002384b1 (500 bytes)

} // namespace g01_pending
} // namespace ma::game
