#include "fmt/MissionTables.h"

#include "core/StringUtil.h"
#include "fmt/EnginePath.h"
#include "fmt/Scan.h"

#include <format>
#include <set>
#include <utility>

namespace ma::fmt {
namespace {

constexpr std::string_view kError = "Error";

template <class T>
std::optional<T> fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
    return std::nullopt;
}

} // namespace

// MA 0x898c0 MACampaignManager::ReadState
CampaignSection Campaign::read(std::string_view name) {
    CampaignSection s;
    s.name = std::string(name);
    if (!m_ini.findSection(std::format("[{}]", name)))
        return s; // the original renames the current section "Error"
    s.found = true;
    bool levelSetup = false;
    if (m_ini.getBool("levelsetup", levelSetup))
        s.levelSetup = levelSetup;
    m_ini.scan("type", "%s", &s.type);
    if (str::iequals(s.type, "INIT"))
        s.step = CampaignStep::Init;
    else if (str::iequals(s.type, "END"))
        s.step = CampaignStep::End;
    else if (str::iequals(s.type, "LEVEL"))
        s.step = s.levelSetup ? CampaignStep::LevelSetup : CampaignStep::Level;
    else if (str::iequals(s.type, "MOVIE"))
        s.step = CampaignStep::Movie;
    else if (str::iequals(s.type, "RESET"))
        s.step = CampaignStep::Reset;
    std::string value;
    if (m_ini.scan("next", "%s", &value) != 0)
        s.next = value;
    value.clear();
    if (m_ini.scan("file", "%s", &value) != 0)
        s.file = value;
    return s;
}

// MA 0x897d0 MACampaignManager::AdvanceState
std::string Campaign::advance(std::string_view name) {
    if (!m_ini.findSection(std::format("[{}]", name)))
        return std::string(kError);
    std::string next;
    if (m_ini.scan("next", "%s", &next) == 0)
        return std::string(name);
    return next;
}

// MA 0x89b40 MACampaignManager::EvaluateState
CampaignSection Campaign::evaluate(std::string& current, bool advanceFirst) {
    if (current == kError) {
        CampaignSection s;
        s.name = current;
        return s;
    }
    if (advanceFirst)
        current = advance(current);
    CampaignSection s = read(current);
    if (s.step == CampaignStep::Init) {
        current = advance(current);
        s = read(current);
    }
    if (!s.found)
        current = std::string(kError);
    return s;
}

std::vector<CampaignSection> Campaign::chain() {
    std::vector<CampaignSection> out;
    std::set<std::string> seen;
    std::string current = "StartCampaign";
    bool advanceFirst = false;
    for (;;) {
        CampaignSection s = evaluate(current, advanceFirst);
        advanceFirst = true;
        const bool stop =
            s.step == CampaignStep::End || s.step == CampaignStep::Error || !seen.insert(s.name).second;
        out.push_back(std::move(s));
        if (stop)
            break;
    }
    return out;
}

// MA 0x8abf0 MACampaignManager::LoadMissionTitles
std::optional<std::vector<MissionTitle>> readMissionTitles(std::span<const std::byte> file,
                                                           std::string* error) {
    IniFile ini;
    ini.parse(file);
    if (!ini.findSection("[Missions]"))
        return fail<std::vector<MissionTitle>>(error, "MissionTitles: no [Missions] section");
    std::vector<MissionTitle> out;
    MissionTitle row;
    while (const auto value = ini.nextKey(std::string_view("file"))) {
        if (fmt::scan(*value, "%s %d %d", &row.file, &row.titleId, &row.number) > 2)
            out.push_back(row);
    }
    return out;
}

// MA 0xb7b40 MAComponentCycleMission::Initialize (MissionList.ini)
std::optional<std::vector<std::string>> readMissionList(std::span<const std::byte> file, std::string* error) {
    IniFile ini;
    ini.parse(file);
    if (!ini.findSection("[Missions]"))
        return fail<std::vector<std::string>>(error, "MissionList: no [Missions] section");
    std::vector<std::string> out;
    while (const auto value = ini.nextKey(std::string_view("file"))) {
        std::string path;
        if (fmt::scan(*value, " \"%[^\"]", &path) == 1)
            out.push_back(cSplitPath(path).name); // _splitpath, no Path::Split
    }
    return out;
}

// MA 0xcb830 MPMissionTable::Load
std::optional<std::vector<MissionEntry>> readMissionEntryTable(std::span<const std::byte> file,
                                                               std::string* error) {
    IniFile ini;
    ini.parse(file);
    if (!ini.findSection("[Missions]"))
        return fail<std::vector<MissionEntry>>(error, "MissionEntryTable: no [Missions] section");
    std::vector<MissionEntry> out;
    MissionEntry row; // the original's locals carry over from line to line
    while (const auto value = ini.nextKey(std::string_view("file"))) {
        const int fields =
            fmt::scan(*value, "%s %d %d %d", &row.file, &row.gameType, &row.titleId, &row.descriptionId);
        if (fields <= 2)
            continue;
        if (fields == 3)
            row.descriptionId = 0;
        MissionEntry entry = row;
        if (entry.gameType < 1 || entry.gameType > 12)
            entry.gameType = 0;
        out.push_back(std::move(entry));
    }
    return out;
}

} // namespace ma::fmt
