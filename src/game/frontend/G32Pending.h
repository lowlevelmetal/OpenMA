#pragma once

// Unit G32's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's callers
// with the real call and deletes the stub; search for "MA_PENDING(0x<address>".
//
// Reads and writes of other units' objects' fields go through stubs too,
// cited with the owning class's constructor (or the function the field
// belongs to) and the offset, so that the owner finds them the same way.
// Most are the GoGui component classes of units G34-G36, whose objects the
// front end makes (DBNodeDB::createNode) and fills: MAComponentDebugText
// (constructor MA 0x0008d3d0), MAComponentImage (MA 0x0008f1a0),
// MAComponentColorOverlay (MA 0x000a55b0), MAComponentList (MA 0x000ac070)
// and MAComponentMsnSound (MA 0x000adca0).

#include "core/LaunchData.h"
#include "core/X87.h"
#include "engine/gogui/GoGuiComponent.h"
#include "game/frontend/FrontEndTypes.h"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ma::engine {
class GoGuiForm;
class MoeEntity;
class mgFont;
class mgTexture;
class TextWriter;
} // namespace ma::engine

namespace ma::game {
class ControllerMonitor;
class MovieDesc;
class NetPlayerRecord;
} // namespace ma::game

namespace ma::game::g32_pending {

using engine::GoGuiComponent;
using engine::GoGuiForm;
using engine::MoeEntity;

// --- core: the launch-data store's process instance --------------------------------------------
// MA 0x00022660 LaunchStore::Get: the store (0x00365374), made at the first
// call from the XBE's launch data (MA 0x000225c0, 0x000224d0). OpenMA: the
// process-wide store, empty until the app restores one.
LaunchData& LaunchStore_get();
// 0x0033d8d0: the launch data's type (2 = a game-to-game relaunch, 3 = a
// command line); 0 while pending.
std::uint32_t LaunchStore_launchType();
// 0x00365378: the first dword of a title launch's data (type 2): the class
// id of the menu to open.
std::uint32_t LaunchStore_titleMenu();
// MA 0x00016636 XLaunchNewImageA("d:\default.xbe", data) (XAPI, replaced by
// the app's in-process relaunch): restart with the serialised store. Null
// data: the original's call without launch data.
void App_LaunchNewImage(const std::vector<std::byte>* data);
// MA 0x00016636 XLaunchNewImageA(NULL, {2, 0, 0x55, 10}): the dashboard's
// memory-management page (MAMenuMain::OnActivate). OpenMA has no dashboard.
void App_LaunchDashboardMemory();
// MA 0x001f4e1a XFindFirstSaveGame("U:\\") (and XFindClose): whether a
// save game exists on the save drive (XAPI, replaced by the profiles' store).
bool SaveDrive_HasSaveGame();
// MA 0x00018384 GetDiskFreeSpaceExA(drive): the free bytes of "U:\\" or
// "T:\\"; false when the drive does not answer (XAPI, replaced).
bool Drive_FreeBytes(std::string_view drive, std::uint64_t* freeBytes);

// --- E06: fonts, text writers, 2D sprites, movies ------------------------------------------------
// MA 0x0021cb90 FontManager::LoadFont(path, &font, 0) on the font manager
// (World+0x30, MA 0x0007b3e0).
bool FontManager_LoadFont(std::string_view path, engine::mgFont** out);
// MA 0x0007b5f0: the font's line height in pixels.
int Font_LineHeight(engine::mgFont* font);
// The font's slot 3 (+0x0c): its release.
void Font_Release(engine::mgFont* font);
// MA 0x0007b4d0 (a text writer on the stack), MA 0x0007b380 its destructor,
// MA 0x0007b540 SetFont.
engine::TextWriter* TextWriter_Create();
void TextWriter_Destroy(engine::TextWriter* writer);
void TextWriter_SetFont(engine::TextWriter* writer, engine::mgFont* font);
// MA 0x0007ad70: the width of a text in pixels.
int TextWriter_TextWidth(engine::TextWriter* writer, std::u16string_view text);
// MA 0x000111d0 SpriteBatch::Get (G01) and MA 0x00048960 Sprite2DMgr::FlushAll.
void Sprite2D_FlushAll();
// MA 0x000111d0 SpriteBatch::Get and MA 0x00048d00: a texture's source
// rectangle drawn into a screen rectangle with a colour and flags.
void Sprite2D_DrawTexture(engine::mgTexture* texture, const engine::GoGuiRect& source,
                          const engine::GoGuiRect& destination, const ColourBytes& colour, int flags);
// MA 0x00206640 MovieManager::Get(0) and MA 0x002066b0 MovieDesc::Load(path,
// &movie).
bool MovieDesc_Load(std::string_view path, MovieDesc** out);
// The movie's slots: 0 its deleting destructor, 2 (+0x08) Stop, 3 (+0x0c)
// Play(flags), 6 (+0x18), 11 (+0x2c) IsPlaying, 12 (+0x30) SetRect, 20
// (+0x50) Update, 22 (+0x58) Render.
void Movie_Destroy(MovieDesc* movie);
void Movie_Stop(MovieDesc* movie);
void Movie_Play(MovieDesc* movie, int flags);
void Movie_Slot6(MovieDesc* movie);
bool Movie_IsPlaying(MovieDesc* movie);
void Movie_SetRect(MovieDesc* movie, int x, int y, int width, int height);
void Movie_Update(MovieDesc* movie);
void Movie_Render(MovieDesc* movie);

// --- G01: the front-end music stream ------------------------------------------------------------
// The front-end music (0x0035242c, MA 0x00011f40 App::EnterFrontEnd starts
// \Music\Wrapper.wav): its slot 6 (+0x18) with an argument, when there is
// one.
void FrontEndMusic_Slot6(int value);

// --- G03: options, players ---------------------------------------------------------------------
// GameOptions (MA 0x000e52d0 GameOptions::GameOptions, the singleton of MA
// 0x000e5620 GameOptions::Get).
bool GameOptions_IsMultiplayer();                      // +0x84
void GameOptions_SetMultiplayer(bool on);              // +0x84
bool GameOptions_Byte85();                             // +0x85
void GameOptions_SetByte85(bool on);                   // +0x85
void GameOptions_SetByte86(bool on);                   // +0x86
std::uint32_t GameOptions_MissionNumber();             // +0x94
std::int32_t GameOptions_FeObjectiveCount();           // +0x98
std::int32_t GameOptions_BriefingTextBase();           // +0xa0
std::int32_t GameOptions_MissionEndReason();           // +0x11c
// PlayerList (the MAPlayer table 0x00387cf4..0x00387cf8).
int PlayerList_CountLocal();                           // MA 0x000d2ec0
MoeEntity* PlayerList_GetLocal(int index);             // MA 0x000d2e70
MoeEntity* PlayerList_GetPlayer(int index);            // MA 0x000d2770 (index, 0)
int PlayerList_Size();                                 // (0x00387cf8 - 0x00387cf4) / 4
bool PlayerList_LocalPadConnected(int index);          // MA 0x000d3460
// MAPlayer (MA 0x000d3fe0 MAPlayer::MAPlayer).
int MAPlayer_GetPort(MoeEntity* player);               // MA 0x000d2390
std::u16string MAPlayer_Name(MoeEntity* player);       // MA 0x000d25d0
std::int32_t MAPlayer_Nation(MoeEntity* player);       // +0x90
std::int32_t MAPlayer_ColourIndex(MoeEntity* player);  // +0xa8
std::int32_t MAPlayer_Stat(MoeEntity* player, int stat); // (+0xec)->slot 0

// --- G27: multiplayer game types, nation statistics, objectives ----------------------------------
std::u16string MPGameType_GetName(int type);           // MA 0x000fdeb0
std::u16string MPGameType_TeamLabel(int team, int type); // MA 0x000fdfb0
bool MPGameType_IsScoreLimited(int type);              // MA 0x000fdfe0
bool MPGameType_IsGrinder(int type);                   // MA 0x000fe020
bool MPGameType_IsTerritories(int type);               // MA 0x000fe060
bool MPGameType_IsTeamGame(int type);                  // MA 0x000fe180
std::int32_t MANationStats_Get(int stat, int nation);  // MA 0x00103200
// The mission objectives (MissionObjectives, the table 0x0038869c with
// 0x68-byte entries, the current one 0x00387ec8).
int Objectives_Current();                              // 0x00387ec8
bool Objectives_IsShown(int index);                    // +0x00 (0x0038869c)
bool Objectives_IsDone(int index);                     // +0x4c (0x003886e8)
std::uint32_t Objectives_TextId(int index);            // +0x08 (0x003886a4)
// The winning nation or player of a multiplayer game (0x00388b18).
std::int32_t MissionResult_Winner();
void MissionResult_SetWinner(std::int32_t winner);

// --- G30: sound events -------------------------------------------------------------------------
// MA 0x000d2220 ChatterBox::Get, MA 0x000d2060 ChatterBox::PlayEvent(name,
// 0, 0): the event's handle.
std::uint32_t ChatterBox_PlayEvent(std::string_view name);
// MA 0x000d1290 ChatterBox::StopEvent(handle).
void ChatterBox_StopEvent(std::uint32_t handle);
// MA 0x000d13a0 ChatterBox::Update.
void ChatterBox_Update();

// --- G33: the campaign -------------------------------------------------------------------------
void MACampaignManager_PersistProfileNames(); // MA 0x000892b0
void Campaign_SetMissionSelect(bool on);      // 0x00383c88
bool Campaign_Flag383a74();                   // 0x00383a74
void Campaign_SetFlag383a75(bool on);         // 0x00383a75

// --- G34: MAComponentDebugText (MA 0x0008d3d0) ------------------------------------------------
void Text_SetTextW(GoGuiComponent* text, std::u16string_view value);      // MA 0x0008ced0
void Text_SetText(GoGuiComponent* text, std::uint32_t textId);            // slot 22, MA 0x0008d2b0
void Text_SetFontPath(GoGuiComponent* text, std::string_view path);       // "FontPath"
// "FontColor%d"/"FontAlpha%d" of a state: the bytes (+0xde + 4 * state) and
// the alpha (+0xf8 + 4 * state), already c[3] * (1/255) as a float.
void Text_SetFontColour(GoGuiComponent* text, int state, const ColourBytes& colour, float alpha);
void Text_SetJustification(GoGuiComponent* text, int horizontal, int vertical); // +0xd4, +0xd8
void Text_SetAllAlphas(GoGuiComponent* text, float alpha);                // the six floats +0xf8..
void Text_SetTypingStarted(GoGuiComponent* text, bool on);                // +0xc0
void Text_SetTypingEnabled(GoGuiComponent* text, bool on);                // +0xc1
bool Text_IsTypingFinished(GoGuiComponent* text);                         // MA 0x0008c840
bool Text_IsTypingFinishedAndEnabled(GoGuiComponent* text);               // MA 0x0008c860
void Text_RestartTyping(GoGuiComponent* text);                            // MA 0x0008ce60
// --- G34: MAComponentHealth (MA 0x0008b850), legalese.ggf's loading bar ------------------------
void Health_SetMaximum(GoGuiComponent* bar, std::int32_t maximum);            // +0xb0
void Health_SetValue(GoGuiComponent* bar, std::int32_t value);                // +0xb4
// --- G34: MAComponentImage (MA 0x0008f1a0) -----------------------------------------------------
void Image_SetTexture(GoGuiComponent* image, std::string_view path);      // MA 0x0008f380
void Image_SetTextureName(GoGuiComponent* image, std::string_view path);  // "TextureName"
// --- G34: MAComponentColorOverlay (MA 0x000a55b0) ----------------------------------------------
struct OverlaySettings {
    ColourBytes colour{};       // +0x99 "OverlayColor"
    float alpha = 0.0f;         // +0xa0 "OverlayAlpha"
    bool frame = false;         // +0xa4 "EnableFrame"
    std::int32_t inset = 0;     // +0xa8 "FrameInset"
    std::int32_t thickness = 0; // +0xac "FrameThickNess"
    ColourBytes frameColour{};  // +0xb0 "FrameColor"
    float frameAlpha = 0.0f;    // +0xb4 "FrameAlpha"
    std::int32_t blending = 0;  // +0xb8 "OverlayBlending"
    bool setFrameFields = true; // OpenMA: false when the caller leaves +0xa8..+0xb4 alone
};
void ColorOverlay_Set(GoGuiComponent* overlay, const OverlaySettings& settings);
void ColorOverlay_SetColour(GoGuiComponent* overlay, const ColourBytes& colour, float alpha); // +0x99, +0xa0
// --- G34: the controller monitor (0x1c bytes, MA 0x000c3a90) -------------------------------------
ControllerMonitor* ControllerMonitor_Create();                              // MA 0x000c3a90
void ControllerMonitor_ClearForm(ControllerMonitor* monitor);               // MA 0x000119d0
bool ControllerMonitor_HasForm(ControllerMonitor* monitor);                 // MA 0x000c39f0
bool ControllerMonitor_PadsBack(ControllerMonitor* monitor);                // MA 0x000c3cb0
void ControllerMonitor_SetForm(ControllerMonitor* monitor, GoGuiForm* form); // MA 0x000c3d20

// --- G35: MAComponentList (MA 0x000ac070) --------------------------------------------------------
void List_SetColumnWidth(GoGuiComponent* list, int column, int width);      // MA 0x000aab40
void List_SetHeader(GoGuiComponent* list, int column, std::u16string_view text); // MA 0x000aba90
void List_Clear(GoGuiComponent* list);                                       // MA 0x000ac5e0
std::uintptr_t List_AddRow(GoGuiComponent* list, std::u16string_view text);  // MA 0x000ac500(text, 0, 0)
void List_SetCell(GoGuiComponent* list, std::uintptr_t row, int column, std::u16string_view text); // MA 0x000abad0
void List_SetRowColour(GoGuiComponent* list, std::uintptr_t row, std::int32_t colour); // MA 0x000aa960
std::u16string List_GetCell(GoGuiComponent* list, int row, int column);      // MA 0x000aaa00
void List_SelectRow(GoGuiComponent* list, int row);                          // MA 0x000aaa70
int List_RowCount(GoGuiComponent* list);                                     // (+0x98 - +0x94) / 0x14
void List_SetFontPath(GoGuiComponent* list, std::string_view path);          // the font path string
void List_SetRowHeight(GoGuiComponent* list, int height);                    // +0x13c
void List_SetByte142(GoGuiComponent* list, bool on);                         // +0x142

// --- G36: MAComponentMsnSound (MA 0x000adca0) ----------------------------------------------------
void MsnSound_SetIndex(GoGuiComponent* sound, int index); // slot 22 (+0x58), MA 0x000adbf0
std::uint32_t MsnSound_Play(GoGuiComponent* sound);       // slot 24 (+0x60), MA 0x000add70
void MsnSound_Stop(GoGuiComponent* sound);                // slot 25 (+0x64), MA 0x000adc30

// --- G40 / G41: the network game (CD1Net, MA 0x001b0600 CD1Net::Get) ------------------------------
int CD1Net_GameType();                 // +0x350
int CD1Net_Mode();                     // +0x358 (1 Xbox Live, 2 local)
bool CD1Net_IsHostByte32b();           // +0x32b
bool CD1Net_ShowLiveIcon();            // +0x701
std::uint32_t CD1Net_Slot1();          // +0x364
std::uint32_t CD1Net_Slot2();          // +0x368
// The recent players (+0x0c count, +0x10 0x2c-byte records).
std::vector<std::vector<std::byte>> CD1Net_RecentPlayers();
void CD1Net_EndLiveSession();          // MA 0x001b1450
// MA 0x001ab570(callback, list, 2): the callback on each network player
// record; MA 0x001adbe0 the record's player.
void CD1Net_ForEachPlayer(bool (*callback)(NetPlayerRecord* record, GoGuiComponent* list),
                          GoGuiComponent* list);
bool NetPlayerRecord_IsLeaving(const NetPlayerRecord* record); // +0x2c, +0x26
bool NetPlayerRecord_IsWaiting(const NetPlayerRecord* record); // MA 0x001adbe0(...)->+0xc3
std::u16string NetPlayerRecord_Name(const NetPlayerRecord* record);
bool NetGame_HasTimeLimit();           // MA 0x001a9ce0 (G41)
X87 NetGame_RemainingSeconds();        // MA 0x001a9d30 (G41)
std::uint32_t Net_PlayMask();          // 0x0034e19c
std::uint32_t Net_GuestMask();         // 0x003898e4

} // namespace ma::game::g32_pending
