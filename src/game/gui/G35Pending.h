#pragma once

// Unit G35's calls into original functions other units port and that are not
// ported yet (local/re/port/PLAN.md 4.7). Each stub is named after its target,
// logs "pending: <address> <name>" once (core/Pending.h) and returns a neutral
// value its caller copes with. The unit that ports a target replaces the
// stub's callers with the real call and deletes the stub; search for
// "MA_PENDING(0x<address>".
//
// Reads of another unit's fields cite the constructor of the class that owns
// them.
//
// What the neutral values leave working: the barrels, sliders, lists and
// check boxes load, initialise, take the pad, update and draw. Without
// MAComponentLink's form search (unit G37) the components that follow a
// barrel or a slider through "LinkedID" find none, so they show nothing
// (the arrows hide, the selection text, movie and sprite stay empty).
// Without MAMech (G05) the 'Mech barrel names every 'Mech by type 0 and
// the stat sliders read nothing; without the weapons (G08) the defense
// slider reads 0. The XAPI file search has no OpenMA replacement yet, so
// the mission barrel lists MissionList.ini's missions only (the retail disc
// has no D:\Missions folder, so that is what the original lists too).

#include <cstdint>
#include <string>
#include <vector>

namespace ma::engine {
class DBNodeDB;
class GoGuiComponent;
class MoeEntity;
} // namespace ma::engine

namespace ma::game {

class MechArmor; // G07

namespace pendingG35 {

// --- G37: MAComponentLink's form search --------------------------------------------------------
// MA 0x000c32f0 (named MAComponentLink::Helper_c32f0) sets the class the
// search accepts (0x00384950, 0 for any), MA 0x000c3380 (named
// MAComponentLink::Helper_c3380) walks the form's nodes (+0x30, +0x40) for
// the first component that is not a GoGuiRootComponent, is of that class
// and has the tab id. Neutral: none.
engine::GoGuiComponent* FindLinkedComponent(engine::DBNodeDB* form, std::uint32_t classId,
                                            std::uint32_t tabId);

// --- G05: MAMech's fields ------------------------------------------------------------------------
// MAMech (MA 0x000f3cd0, the class's constructor): +0x4bc the mech type
// (0x16 has no charged weapon), +0x1e4 the armour (MechArmor, called
// directly), +0x50c and +0x514 the jump jets' charge and capacity, +0x590
// and +0x598 the heat values. Neutral: 0, none.
std::int32_t MAMech_MechType(engine::MoeEntity& mech);
MechArmor* MAMech_Armor(engine::MoeEntity& mech);
float MAMech_Float50c(engine::MoeEntity& mech);
float MAMech_Float514(engine::MoeEntity& mech);
float MAMech_Float590(engine::MoeEntity& mech);
float MAMech_Float598(engine::MoeEntity& mech);

// --- G08: the defense percentages ----------------------------------------------------------------
// MA 0x00109b00 (unnamed): the player index's entry of the table 0x00388b38
// (0 outside the player list). Neutral: 0.
std::int32_t DefensePercent(std::int32_t playerIndex);

// --- XAPI: FindFirstFileA / FindNextFileA --------------------------------------------------------
// MA 0x0001b50a FindFirstFileA and MA 0x0001b617 FindNextFileA (XAPI,
// replaced): the entries of a drive folder a wildcard names ("D:\Missions\*.wdf").
// The file layer (vfs) has no listing of the drives yet. Neutral: none.
struct DriveEntry {
    std::string name;
    bool directory = false;
};
std::vector<DriveEntry> Drive_FindFiles(const std::string& pattern);

} // namespace pendingG35
} // namespace ma::game
