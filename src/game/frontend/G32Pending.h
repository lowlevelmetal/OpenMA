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
// Most are the GoGui component classes of units G35 and G36, whose objects
// the front end makes (DBNodeDB::createNode) and fills: MAComponentList
// (constructor MA 0x000ac070) and MAComponentMsnSound (MA 0x000adca0). The
// classes of the merged units (E06's text, fonts, 2D layer and movies, G01's
// music, G03's options and players, G27's game types and objectives, G29's
// winner, G34's components and controller monitor) are called directly.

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
} // namespace ma::engine

namespace ma::game {
class NetPlayerRecord;
} // namespace ma::game

namespace ma::game::g32_pending {

using engine::GoGuiComponent;
using engine::GoGuiForm;
using engine::MoeEntity;

// --- core: the launch-data store's process instance --------------------------------------------
// The store itself (MA 0x00022660 LaunchStore::Get) is the App's
// (game/app/Launch.h, unit G01), as is the relaunch XLaunchNewImageA
// ("d:\default.xbe", data) asks for.
// 0x0033d8d0: the launch data's type (2 = a game-to-game relaunch, 3 = a
// command line); 0 while pending.
std::uint32_t LaunchStore_launchType();
// 0x00365378: the first dword of a title launch's data (type 2): the class
// id of the menu to open.
std::uint32_t LaunchStore_titleMenu();
// MA 0x00016636 XLaunchNewImageA(NULL, {2, 0, 0x55, 10}): the dashboard's
// memory-management page (MAMenuMain::OnActivate). OpenMA has no dashboard.
void App_LaunchDashboardMemory();
// MA 0x001f4e1a XFindFirstSaveGame("U:\\") (and XFindClose): whether a
// save game exists on the save drive (XAPI, replaced by the profiles' store).
bool SaveDrive_HasSaveGame();
// MA 0x00018384 GetDiskFreeSpaceExA(drive): the free bytes of "U:\\" or
// "T:\\"; false when the drive does not answer (XAPI, replaced).
bool Drive_FreeBytes(std::string_view drive, std::uint64_t* freeBytes);

// --- G33: the campaign -------------------------------------------------------------------------
void MACampaignManager_PersistProfileNames(); // MA 0x000892b0
void Campaign_SetMissionSelect(bool on);      // 0x00383c88
bool Campaign_Flag383a74();                   // 0x00383a74
void Campaign_SetFlag383a75(bool on);         // 0x00383a75

// --- G35: MAComponentList (MA 0x000ac070) --------------------------------------------------------
void List_SetColumnWidth(GoGuiComponent* list, int column, int width);           // MA 0x000aab40
void List_SetHeader(GoGuiComponent* list, int column, std::u16string_view text); // MA 0x000aba90
void List_Clear(GoGuiComponent* list);                                           // MA 0x000ac5e0
std::uintptr_t List_AddRow(GoGuiComponent* list, std::u16string_view text);      // MA 0x000ac500(text, 0, 0)
void List_SetCell(GoGuiComponent* list, std::uintptr_t row, int column,
                  std::u16string_view text);                                           // MA 0x000abad0
void List_SetRowColour(GoGuiComponent* list, std::uintptr_t row, std::int32_t colour); // MA 0x000aa960
std::u16string List_GetCell(GoGuiComponent* list, int row, int column);                // MA 0x000aaa00
void List_SelectRow(GoGuiComponent* list, int row);                                    // MA 0x000aaa70
int List_RowCount(GoGuiComponent* list);                            // (+0x98 - +0x94) / 0x14
void List_SetFontPath(GoGuiComponent* list, std::string_view path); // the font path string
void List_SetRowHeight(GoGuiComponent* list, int height);           // +0x13c
void List_SetByte142(GoGuiComponent* list, bool on);                // +0x142

// --- G36: MAComponentMsnSound (MA 0x000adca0) ----------------------------------------------------
void MsnSound_SetIndex(GoGuiComponent* sound, int index); // slot 22 (+0x58), MA 0x000adbf0
std::uint32_t MsnSound_Play(GoGuiComponent* sound);       // slot 24 (+0x60), MA 0x000add70
void MsnSound_Stop(GoGuiComponent* sound);                // slot 25 (+0x64), MA 0x000adc30

// --- G40 / G41: the network game (CD1Net, MA 0x001b0600 CD1Net::Get) ------------------------------
int CD1Net_GameType();        // +0x350
int CD1Net_Mode();            // +0x358 (1 Xbox Live, 2 local)
bool CD1Net_IsHostByte32b();  // +0x32b
bool CD1Net_ShowLiveIcon();   // +0x701
std::uint32_t CD1Net_Slot1(); // +0x364
std::uint32_t CD1Net_Slot2(); // +0x368
// The recent players (+0x0c count, +0x10 0x2c-byte records).
std::vector<std::vector<std::byte>> CD1Net_RecentPlayers();
void CD1Net_EndLiveSession(); // MA 0x001b1450
// MA 0x001ab570(callback, list, 2): the callback on each network player
// record; MA 0x001adbe0 the record's player.
void CD1Net_ForEachPlayer(bool (*callback)(NetPlayerRecord* record, GoGuiComponent* list),
                          GoGuiComponent* list);
bool NetPlayerRecord_IsLeaving(const NetPlayerRecord* record); // +0x2c, +0x26
bool NetPlayerRecord_IsWaiting(const NetPlayerRecord* record); // MA 0x001adbe0(...)->+0xc3
std::u16string NetPlayerRecord_Name(const NetPlayerRecord* record);
bool NetGame_HasTimeLimit();    // MA 0x001a9ce0 (G41)
X87 NetGame_RemainingSeconds(); // MA 0x001a9d30 (G41)
std::uint32_t Net_PlayMask();   // 0x0034e19c
std::uint32_t Net_GuestMask();  // 0x003898e4

} // namespace ma::game::g32_pending
