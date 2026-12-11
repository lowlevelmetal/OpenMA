#pragma once

// MACampaignManager (RuntimeClass, parent MAGoGuiDispatch; vtable 0x2f1370,
// 27 slots, 0x74 bytes, descriptor 0x34aec0; MACampaignManager.cpp, frontend
// map 6 and 7): the campaign's runner and the profiles' store.
//
// The campaign is \missions\campaign.ini, a chain of sections (fmt's
// Campaign reads them); the section the campaign is at and its file are
// kept in globals (0x00383a30, 0x003839f0) and in the player's profile
// (PlayerProfile +0x14, +0x54). Open decides from the profile and the launch
// store's keys (mission_sel, mi, mretry) what comes next: the mission
// select form (campaignmissionselect.ggf, a barrel of "continue" and the
// completed missions), or the next step: a level with its briefing
// (MAMenuMissionBriefing), a level started at once (command 4), a movie
// (MACampaignMovie) or the campaign's reset. When it shows no form, its
// update answers that command at once.
//
// The profile functions (load, save, the names cached across relaunches)
// are the class's static helpers in the original; they are static here.

#include "fmt/MissionTables.h"
#include "game/frontend/MAGoGuiDispatch.h"
#include "game/frontend/PlayerProfile.h"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ma::vfs {
class FileManager;
} // namespace ma::vfs

namespace ma::game {

// The campaign's process state (MACampaignManager.cpp's globals).
namespace campaign {

// 0x00383a30: the campaign.ini section being evaluated ("Error" after a
// failure).
const std::string& currentSection();
void setCurrentSection(std::string_view section);
// 0x003839f0: the file of the last section read that has one.
const std::string& currentFile();
void setCurrentFile(std::string_view file);
// 0x00383a74: the campaign manager was opened (a campaign mission is
// played; the game session's end calls OnMissionEnd).
bool active();
void setActive(bool on);
// 0x00383a75: the mission select is shown (persisted as "mission_sel").
bool missionSelect();
void setMissionSelect(bool on);
// 0x00383a76: a completed mission is being replayed.
bool replay();
void setReplay(bool on);
// 0x00383a70: LoadLevel's counter (0-23; nothing reads it).
std::int32_t levelLoads();
// Everything as at the process's start (tests and the relaunch).
void reset();
// The engine's file manager the campaign's files are read through (MA
// 0x00026790 FileManager::Get, a singleton in the original): the World's
// once it mounted its archives, else the app's.
vfs::FileManager* gameFiles();

} // namespace campaign

class MACampaignManager : public MAGoGuiDispatch {
public:
    // The mission select barrel's tab id.
    static constexpr std::uint32_t kBarrelTab = 0x17;

    // MA 0x0008a4e0 MACampaignManager::ctor: no titles, no form, no
    // components, no next command; neither kept on the back stack (+0x1d) nor
    // over the background (+0x1c).
    MACampaignManager();
    // MA 0x0008a530 MACampaignManager::dtor, MA 0x0008a810 (deleting): the
    // form deleted, the titles freed.
    ~MACampaignManager() override;

    // MA 0x0008a780 MACampaignManager::Create (0x74 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();

    // slot 0 MA 0x00088c90 MACampaignManager::GetRuntimeClass (descriptor 0x34aec0)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 5 MA 0x0008a080 MACampaignManager::Update: without a form, the
    // next command when there is one; with the barrel, a new selection shows
    // its mission's picture (\Sprites\mission\SelectMission%.2d.tif) and
    // description (title id + 1, or 0xe for mission numbers from 50); then
    // MAGoGuiDispatch::Update.
    std::uint32_t update() override;
    // slot 8 MA 0x0008a520 MACampaignManager::GetDescription.
    const char* description() const override { return "Mech Assault Campaign Manager (do not use in GoGui"; }
    // slot 13 MA 0x0008b060 MACampaignManager::Open.
    void open() override;
    // slot 14 MA 0x00088ca0 MACampaignManager::Close: MAGoGuiDispatch::Close,
    // the form taken off and deleted, every form removed.
    void close() override;
    // slot 21 MA 0x0008aa40 MACampaignManager::OnActivate: the barrel's item
    // 0 continues the campaign from the profile's section, item n replays
    // the completed mission n-1 ("mi").
    std::uint32_t onActivate(engine::GoGuiComponent* component) override;

    // MA 0x00089d00 MACampaignManager::LookupMissionTitle(file, &title,
    // &number): the MissionTitles row of that file. False when none (the
    // outputs untouched).
    bool lookupMissionTitle(std::string_view file, std::int32_t* title, std::int32_t* number) const;
    // MA 0x0008abf0 MACampaignManager::LoadMissionTitles: the titles emptied
    // (MA 0x0008aba0 with MA 0x0008a9e0, STLport's erase), then the rows of
    // missions\MissionTitles.txt (fmt::readMissionTitles; MA 0x0008ac95 and
    // MA 0x0008aca0 are its loop's tail); the row count.
    int loadMissionTitles();
    // MA 0x0008ada0 MACampaignManager::PopulateMissionSelect.
    void populateMissionSelect();

    // --- the profiles ------------------------------------------------------------------------
    // MA 0x00088cd0 MACampaignManager::CacheProfileNames: both names to
    // Z:\TempMAData\TempProfileNames.dat (64 wide characters each).
    static void cacheProfileNames();
    // MA 0x00088d70 MACampaignManager::SetProfileName(name, slot), then the
    // cache.
    static void setProfileName(std::u16string_view name, int slot);
    // MA 0x00088db0 MACampaignManager::ResetProfile: player 1's profile new.
    static void resetProfile();
    // MA 0x00088e10 MACampaignManager::NewProfile: player 1's profile new
    // and written raw to z:\tempprofile.dat (the packages off meanwhile).
    static void newProfile();
    // MA 0x00088f10 MACampaignManager::SaveGameExists(name).
    static bool saveGameExists(std::u16string_view name);
    // MA 0x00088f90 MACampaignManager::LoadProfile(root, name, slot): the
    // save's MASave.sav into the slot when it checks out. False for an empty
    // name, a slot other than 0 or 1, or a bad file (the slot untouched).
    static bool loadProfile(std::u16string_view name, int slot);
    // MA 0x00089150 MACampaignManager::SaveProfile(root, name, slot): the
    // save made or opened and MASave.sav written; a failed write deletes the
    // save.
    static bool saveProfile(std::u16string_view name, int slot);
    // MA 0x000892b0 MACampaignManager::PersistProfileNames: the non-empty
    // names to the launch store's "profile_1" / "profile_2" (with the NUL).
    static void persistProfileNames();
    // MA 0x00089330 MACampaignManager::RestoreProfileNames: the names back
    // from the launch store.
    static void restoreProfileNames();
    // MA 0x000893a0 MACampaignManager::ReloadProfiles: both slots reloaded
    // from their saves (player 1's LoadProfile inlined).
    static void reloadProfiles();
    // MA 0x00089560 (named maybe_MACampaignManager::Helper_89560; OpenMA:
    // AnySaveGameExists): whether U: holds a save.
    static bool anySaveGameExists();
    // MA 0x000895b0 (named maybe_MACampaignManager::LoadCurrentProfile): the
    // names from Z:\TempMAData\TempProfileNames.dat (0x40 bytes each: the
    // original reads half of what CacheProfileNames writes, so player 2's
    // name is the second half of player 1's buffer), then player 1's save
    // into slot 0. False when the file is missing or nothing loaded.
    static bool loadCurrentProfile();
    // MA 0x00089ac0 MACampaignManager::CreateDefaultProfile: player 1's
    // profile new; a save "MechWarrior" made from it unless one exists.
    static void createDefaultProfile();
    // MA 0x00089b40 MACampaignManager::EvaluateState(advanceFirst):
    // \missions\campaign.ini loaded (-1 without it); the current section
    // advanced first when asked, read (MA 0x000898c0 ReadState), and an
    // INIT section stepped over once (MA 0x000897d0 AdvanceState). The
    // step (fmt::CampaignStep's values, -1 for an error); the current file
    // follows each section read that names one.
    static std::int32_t evaluateState(bool advanceFirst);
    // MA 0x00089d60 MACampaignManager::OnMissionEnd(ended): "mretry" off;
    // a mission that did not end marks the profile's end pending; else the
    // ended count goes up and the end reason (GameOptions +0x11c) sets the
    // mission select, the retry and the last 'Mech. The profile is saved.
    static void onMissionEnd(bool ended);
    // MA 0x0008a830 MACampaignManager::LoadLevel: \Missions\<file> as
    // GameOptions' +0x00, the header loaded (Verify "Campaign System - Level
    // Not Found" when it does not), the profile's last 'Mech chosen for
    // player 1 when the mission allows it, else the first allowed one.
    static void loadLevel();

    engine::GoGuiForm* form() const { return m_form; }
    std::uint32_t nextCommand() const { return m_next; }
    const std::vector<fmt::MissionTitle>& titles() const { return m_titles; }

    // 0x0034aeb8: set by Open when the mission select form loads (1 at the
    // start; no reader found).
    static bool missionSelectLoaded();
    // 0x0034aed8: Update's last barrel selection (-2 at the start).
    static std::int32_t lastSelection();
    static void setLastSelection(std::int32_t index);

private:
    // Open's form: loaded, its components classified by tab id.
    void loadForm();

    std::vector<fmt::MissionTitle> m_titles;         // +0x50..+0x58, 0x14-byte rows
    std::uint32_t m_next = 0;                        // +0x5c the next command
    engine::GoGuiForm* m_form = nullptr;             // +0x60, owned
    engine::GoGuiComponent* m_barrelList = nullptr;  // +0x64 the barrel (PopulateMissionSelect's)
    engine::GoGuiComponent* m_description = nullptr; // +0x68 tab 1
    engine::GoGuiComponent* m_picture = nullptr;     // +0x6c tab 2
    engine::GoGuiComponent* m_barrel = nullptr;      // +0x70 tab 0x17
};

} // namespace ma::game
