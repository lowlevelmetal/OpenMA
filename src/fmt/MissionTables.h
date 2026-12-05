#pragma once

// The mission tables in Common.mgf, all engine INI files:
//   \Missions\campaign.ini        the campaign: a chain of sections, each with
//                                 type, file, levelsetup and next
//   \Missions\MissionTitles.txt   [Missions] file = <wdf or mgv> <title text
//                                 id> <mission number>
//   \Missions\MissionList.ini     [Missions] file = "<wdf>"
//   \Multiplay\MissionEntryTable.ini
//                                 [Missions] file = <wdf> <game type> <title
//                                 text id> [<description text id>]
// Format notes: docs/formats/mission-tables.md.

#include "fmt/IniFile.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ma::fmt {

// MA 0x898c0 MACampaignManager::ReadState: the section's type.
enum class CampaignStep : std::int32_t {
    Error = -1,     // no such section, or an unknown type
    Init = 0,       // INIT (skipped by EvaluateState)
    End = 1,        // END
    LevelSetup = 2, // LEVEL with levelsetup = true (the briefing and mech selection run)
    Level = 3,      // LEVEL without levelsetup
    Movie = 4,      // MOVIE
    Reset = 5,      // RESET
};

struct CampaignSection {
    std::string name;   // without brackets
    bool found = false; // the section exists
    CampaignStep step = CampaignStep::Error;
    std::string type;
    bool levelSetup = false;
    std::optional<std::string> file;
    std::optional<std::string> next;
};

// campaign.ini as MACampaignManager reads it: one section at a time, by name.
class Campaign {
public:
    void parse(std::span<const std::byte> file) { m_ini.parse(file); }

    // MA 0x898c0 MACampaignManager::ReadState for the section `name`: the
    // step, the file (" %s", kept when the key is missing) and next.
    CampaignSection read(std::string_view name);

    // MA 0x897d0 MACampaignManager::AdvanceState: the section's next, or
    // "Error" when there is no such section (or it has no next: the original
    // then keeps the name it had).
    std::string advance(std::string_view name);

    // MA 0x89b40 MACampaignManager::EvaluateState(advanceFirst) from the
    // current section name: optionally advance, read, and step over an INIT
    // section once. `current` is updated as the original's global is
    // ("Error" stops everything).
    CampaignSection evaluate(std::string& current, bool advanceFirst);

    // OpenMA: the chain from "StartCampaign" to the first END, Error or
    // repeated section, as evaluate(.., true) walks it.
    std::vector<CampaignSection> chain();

    IniFile& ini() { return m_ini; }

private:
    IniFile m_ini;
};

// MA 0x8abf0 MACampaignManager::LoadMissionTitles: rows whose sscanf "%s %d
// %d" gives three fields.
struct MissionTitle {
    std::string file;
    std::int32_t titleId = 0;
    std::int32_t number = 0;
};
std::optional<std::vector<MissionTitle>> readMissionTitles(std::span<const std::byte> file,
                                                           std::string* error = nullptr);

// MA 0xb7b40 MAComponentCycleMission::Initialize, the MissionList.ini part:
// the names (without folder or extension) of the rows whose value is a
// quoted path. (The original then adds every D:\Missions\*.wdf not listed.)
std::optional<std::vector<std::string>> readMissionList(std::span<const std::byte> file,
                                                        std::string* error = nullptr);

// MA 0xcb830 MPMissionTable::Load: rows whose sscanf "%s %d %d %d" gives at
// least three fields; a game type outside 1..12 becomes 0, a missing
// description id 0.
struct MissionEntry {
    std::string file;
    std::int32_t gameType = 0; // 1 TeamLastManStanding ... 12 FFATerritories, 0 generic
    std::int32_t titleId = 0;
    std::int32_t descriptionId = 0;
};
std::optional<std::vector<MissionEntry>> readMissionEntryTable(std::span<const std::byte> file,
                                                               std::string* error = nullptr);

} // namespace ma::fmt
