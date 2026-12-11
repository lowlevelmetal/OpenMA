#include "game/frontend/MACampaignManager.h"

#include "core/Log.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/Debug.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/gogui/GoGuiRootComponent.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/sound/SoundStream.h"
#include "game/app/App.h"
#include "game/app/Launch.h"
#include "game/frontend/G33Pending.h"
#include "game/frontend/MACampaignMovie.h"
#include "game/frontend/MAMenuMissionBriefing.h"
#include "game/frontend/SaveGames.h"
#include "game/gui/MAComponentCycle.h"
#include "game/gui/MAComponentDebugText.h"
#include "game/gui/MAComponentImage.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/player/PlayerAccess.h"
#include "game/world/EntityAccess.h"
#include "game/world/Game.h"
#include "game/world/World.h"
#include "vfs/StreamIO.h"

#include <cstdio>
#include <span>

namespace ma::game {

namespace pending = g33_pending;
using engine::GoGuiComponent;

namespace {

constexpr std::string_view kError = "Error";
constexpr const char* kCampaignIni = "\\missions\\campaign.ini";
constexpr const char* kMissionSelectForm = "menus\\campaignmissionselect\\campaignmissionselect.ggf";
constexpr const char* kProfileNamesFile = "Z:\\TempMAData\\TempProfileNames.dat";
constexpr const char* kTempProfileFile = "z:\\tempprofile.dat";

std::string g_section;             // 0x00383a30
std::string g_file;                // 0x003839f0
bool g_active = false;             // 0x00383a74
bool g_missionSelect = false;      // 0x00383a75
bool g_replay = false;             // 0x00383a76
std::int32_t g_levelLoads = 0;     // 0x00383a70
std::int32_t g_lastSelection = -2; // 0x0034aed8
bool g_missionSelectLoaded = true; // 0x0034aeb8 (set again by Open; nothing reads it)

PlayerProfile& profile1() {
    return profiles::slot(0);
}

// The launch store's one-byte and four-byte keys.
void setByteKey(std::string_view key, bool value) {
    const std::byte b{static_cast<unsigned char>(value ? 1 : 0)};
    launch::store().set(key, std::span<const std::byte>(&b, 1));
}

void setIntKey(std::string_view key, std::int32_t value) {
    std::array<std::byte, 4> b{};
    for (std::size_t i = 0; i < 4; ++i)
        b[i] = static_cast<std::byte>((static_cast<std::uint32_t>(value) >> (8 * i)) & 0xffu);
    launch::store().set(key, b);
}

std::int32_t intKey(std::string_view key) {
    const std::vector<std::byte>* data = launch::store().get(key);
    if (data == nullptr || data->size() < 4)
        return 0;
    std::uint32_t v = 0;
    for (std::size_t i = 0; i < 4; ++i)
        v |= static_cast<std::uint32_t>((*data)[i]) << (8 * i);
    return static_cast<std::int32_t>(v);
}

// A game file read whole (File::Exists and the loader's open): nothing when
// it is missing.
std::optional<std::vector<std::byte>> readGameFile(std::string_view path) {
    vfs::FileManager* files = campaign::gameFiles();
    if (files == nullptr)
        return std::nullopt;
    vfs::StreamIO stream;
    if (!stream.open(files, path, vfs::StreamIO::kRead))
        return std::nullopt;
    std::vector<std::byte> data(stream.size());
    if (stream.read(data) != data.size())
        return std::nullopt;
    return data;
}

// Player 1's profile saved when it has a name (Open's and OnMissionEnd's
// tail).
void saveNamedProfile() {
    if (!profiles::name(0).empty())
        MACampaignManager::saveProfile(profiles::name(0).view(), 0);
}

// The profile follows the campaign: its section and file from the globals.
void storeCampaignInProfile() {
    profile1().setSection(g_section);
    profile1().setFile(g_file);
    saveNamedProfile();
}

std::u16string textOf(std::int32_t id) {
    return World::get().getText(static_cast<std::uint32_t>(id)); // World::Get, TextManager::GetString
}

void setPicture(GoGuiComponent* picture, std::int32_t number) {
    char path[64];
    std::snprintf(path, sizeof path, "\\Sprites\\mission\\SelectMission%.2d.tif", number);
    if (MAComponentImage* image = MAComponentImage::from(picture))
        image->setTexture(std::string(path)); // MA 0x0008f380
}

// The description of a mission: its title text + 1, or 0xe for the numbers
// from 50 on.
void setDescription(GoGuiComponent* description, std::int32_t title, std::int32_t number) {
    const std::int32_t id = number < 0x32 ? title + 1 : 0xe;
    if (MAComponentDebugText* text = MAComponentDebugText::from(description))
        text->setTextW(textOf(id)); // MA 0x0008ced0
}

} // namespace

namespace campaign {

const std::string& currentSection() {
    return g_section;
}
void setCurrentSection(std::string_view section) {
    g_section = section;
}
const std::string& currentFile() {
    return g_file;
}
void setCurrentFile(std::string_view file) {
    g_file = file;
}
bool active() {
    return g_active;
}
void setActive(bool on) {
    g_active = on;
}
bool missionSelect() {
    return g_missionSelect;
}
void setMissionSelect(bool on) {
    g_missionSelect = on;
}
bool replay() {
    return g_replay;
}
void setReplay(bool on) {
    g_replay = on;
}
std::int32_t levelLoads() {
    return g_levelLoads;
}
vfs::FileManager* gameFiles() {
    World* world = World::instance();
    if (world != nullptr && world->fileManager() != nullptr)
        return world->fileManager();
    return World::defaultFileManager();
}
void reset() {
    g_section.clear();
    g_file.clear();
    g_active = false;
    g_missionSelect = false;
    g_replay = false;
    g_levelLoads = 0;
    g_lastSelection = -2;
    g_missionSelectLoaded = true;
}

} // namespace campaign

bool MACampaignManager::missionSelectLoaded() {
    return g_missionSelectLoaded;
}

std::int32_t MACampaignManager::lastSelection() {
    return g_lastSelection;
}
void MACampaignManager::setLastSelection(std::int32_t index) {
    g_lastSelection = index;
}

// MA 0x0008a4e0 MACampaignManager::ctor
MACampaignManager::MACampaignManager() {
    m_keepOnBackStack = false; // +0x1d
    m_showBackground = false;  // +0x1c
}

// MA 0x0008a530 MACampaignManager::dtor, MA 0x0008a810 MACampaignManager::ScalarDeletingDtor
MACampaignManager::~MACampaignManager() {
    delete m_form; // its slot 0 with 1
    m_form = nullptr;
    // MA 0x0008a3a0: the titles' vector destroyed (std::vector's).
}

// MA 0x0008a780 MACampaignManager::Create
std::unique_ptr<engine::RuntimeObj> MACampaignManager::create() {
    return std::make_unique<MACampaignManager>();
}

std::uint32_t MACampaignManager::staticClassId() {
    static const std::uint32_t id = engine::classId("MACampaignManager"); // 0x003839e8
    return id;
}

// MA 0x00088c90 MACampaignManager::GetRuntimeClass
const moe::ClassInfo& MACampaignManager::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MACampaignManager");
    return info;
}

// --- the profiles ---------------------------------------------------------------------------

// MA 0x00088cd0 MACampaignManager::CacheProfileNames
void MACampaignManager::cacheProfileNames() {
    // _mkdir("z:\TempMAData"), StreamIO::Open(path, 0xe), WriteWide(name, 0x40) twice.
    std::vector<std::byte> data;
    for (int slot = 0; slot < 2; ++slot) {
        const auto bytes = profiles::name(slot).toBytes();
        data.insert(data.end(), bytes.begin(), bytes.end());
    }
    utilitydrive::writeFile(kProfileNamesFile, data);
}

// MA 0x00088d70 MACampaignManager::SetProfileName
void MACampaignManager::setProfileName(std::u16string_view name, int slot) {
    profiles::name(slot == 0 ? 0 : 1).assign(name); // wcscpy
    cacheProfileNames();
}

// MA 0x00088db0 MACampaignManager::ResetProfile
void MACampaignManager::resetProfile() {
    profile1().setDefaults();
}

// MA 0x00088e10 MACampaignManager::NewProfile
void MACampaignManager::newProfile() {
    // FileManager::SetPackagesEnabled(false) around the write (z: is a
    // drive; OpenMA's utility drive does not go through the packages).
    profile1().setDefaults();
    utilitydrive::writeFile(kTempProfileFile, profile1().bytes()); // StreamIO::Open(path, 0xe), Write(0x186c)
}

// MA 0x00088f10 MACampaignManager::SaveGameExists
bool MACampaignManager::saveGameExists(std::u16string_view name) {
    // XFindFirstSaveGame("U:\") and XFindNextSaveGame until the name matches.
    for (const std::u16string& save : savegames::list())
        if (save == name)
            return true;
    return false;
}

// MA 0x00088f90 MACampaignManager::LoadProfile
bool MACampaignManager::loadProfile(std::u16string_view name, int slot) {
    if (name.empty() || name[0] == u'\0' || (slot != 0 && slot != 1))
        return false;
    if (!savegames::create(name, false)) // XCreateSaveGame(root, name, OPEN_EXISTING)
        return false;
    const auto file = savegames::readFile(name, masave::kFileName);
    if (!file)
        return false;
    const std::optional<PlayerProfile> loaded = masave::decode(*file);
    if (!loaded)
        return false;
    profiles::slot(slot) = *loaded;
    return true;
}

// MA 0x00089150 MACampaignManager::SaveProfile
bool MACampaignManager::saveProfile(std::u16string_view name, int slot) {
    if (name.empty() || name[0] == u'\0')
        return false;
    if (!savegames::create(name, true)) // XCreateSaveGame(root, name, OPEN_ALWAYS)
        return false;
    const std::vector<std::byte> file = masave::encode(profiles::slot(slot == 0 ? 0 : 1));
    if (savegames::writeFile(name, masave::kFileName, file))
        return true;
    savegames::remove(name); // XDeleteSaveGame
    return false;
}

// MA 0x000892b0 MACampaignManager::PersistProfileNames
void MACampaignManager::persistProfileNames() {
    static constexpr std::array<std::string_view, 2> kKeys = {"profile_1", "profile_2"};
    for (int slot = 0; slot < 2; ++slot) {
        const ProfileName& name = profiles::name(slot);
        if (name.empty())
            continue;
        // The name and its NUL, (wcslen + 1) * 2 bytes.
        const auto bytes = name.toBytes();
        const std::size_t size = std::min(bytes.size(), name.view().size() * 2 + 2);
        launch::store().set(kKeys[static_cast<std::size_t>(slot)],
                            std::span<const std::byte>(bytes.data(), size));
    }
}

// MA 0x00089330 MACampaignManager::RestoreProfileNames
void MACampaignManager::restoreProfileNames() {
    static constexpr std::array<std::string_view, 2> kKeys = {"profile_1", "profile_2"};
    for (int slot = 0; slot < 2; ++slot) {
        const std::vector<std::byte>* data = launch::store().get(kKeys[static_cast<std::size_t>(slot)]);
        if (data == nullptr)
            continue;
        std::u16string text;
        for (std::size_t i = 0; i + 1 < data->size(); i += 2) {
            const auto c = static_cast<char16_t>(static_cast<unsigned>((*data)[i]) |
                                                 (static_cast<unsigned>((*data)[i + 1]) << 8));
            if (c == u'\0')
                break;
            text.push_back(c);
        }
        profiles::name(slot).assign(text); // wcscpy
    }
}

// MA 0x000893a0 MACampaignManager::ReloadProfiles
void MACampaignManager::reloadProfiles() {
    const ProfileName& first = profiles::name(0);
    if (!first.empty())
        loadProfile(first.view(), 0); // inlined in the original
    const ProfileName& second = profiles::name(1);
    if (!second.empty())
        loadProfile(second.view(), 1);
}

// MA 0x00089560 (named maybe_MACampaignManager::Helper_89560)
bool MACampaignManager::anySaveGameExists() {
    return !savegames::list().empty(); // XFindFirstSaveGame("U:\"), the rest walked, XFindClose
}

// MA 0x000895b0 (named maybe_MACampaignManager::LoadCurrentProfile)
bool MACampaignManager::loadCurrentProfile() {
    const auto file = utilitydrive::readFile(kProfileNamesFile); // StreamIO::Open(path, 1)
    if (!file)
        return false;
    // StreamIO::Read(name, 0x40) twice: 0x40 bytes each, all or nothing.
    const std::span<const std::byte> bytes(*file);
    if (bytes.size() >= 0x40)
        profiles::name(0).readBytes(bytes.subspan(0, 0x40));
    if (bytes.size() >= 0x80)
        profiles::name(1).readBytes(bytes.subspan(0x40, 0x40));
    if (profiles::name(0).empty())
        return false;
    return loadProfile(profiles::name(0).view(), 0); // inlined in the original
}

// MA 0x00089ac0 MACampaignManager::CreateDefaultProfile
void MACampaignManager::createDefaultProfile() {
    profile1().setDefaults();
    if (!saveGameExists(u"MechWarrior"))
        saveProfile(u"MechWarrior", 0);
}

// MA 0x00089b40 MACampaignManager::EvaluateState
std::int32_t MACampaignManager::evaluateState(bool advanceFirst) {
    const auto data = readGameFile(kCampaignIni);
    if (!data)
        return -1;
    fmt::Campaign ini;
    ini.parse(*data);
    if (g_section == kError)
        return -1;
    // MA 0x000898c0 MACampaignManager::ReadState: the step; the file copied
    // when the section names one; a missing section renames the current one
    // "Error".
    auto read = [&ini]() {
        const fmt::CampaignSection s = ini.read(g_section);
        if (!s.found) {
            g_section = std::string(kError);
            return fmt::CampaignStep::Error;
        }
        if (s.file)
            g_file = *s.file;
        return s.step;
    };
    if (advanceFirst)
        g_section = ini.advance(g_section); // MA 0x000897d0 AdvanceState
    fmt::CampaignStep step = read();
    if (step == fmt::CampaignStep::Init) {
        g_section = ini.advance(g_section);
        step = read();
    }
    return static_cast<std::int32_t>(step);
}

// MA 0x00089d00 MACampaignManager::LookupMissionTitle
bool MACampaignManager::lookupMissionTitle(std::string_view file, std::int32_t* title,
                                           std::int32_t* number) const {
    for (const fmt::MissionTitle& row : m_titles) {
        if (row.file == file) {
            *title = row.titleId;
            *number = row.number;
            return true;
        }
    }
    return false;
}

// MA 0x00089d60 MACampaignManager::OnMissionEnd
void MACampaignManager::onMissionEnd(bool ended) {
    launch::store().remove("mretry");
    if (!ended) {
        profile1().setMissionEndPending(true);
        saveNamedProfile();
        return;
    }
    GameOptions& options = GameOptions::get();
    profile1().setMissionsEnded(profile1().missionsEnded() + 1);
    // The player's last 'Mech (PlayerList::GetPlayer(0, library) +0x194).
    // The original copies GameOptions' allowed 'Mechs into a temporary it
    // does not use.
    auto recordMech = [&options]() -> engine::MoeEntityLibrary* {
        Game* game = options.game(); // +0x124
        if (game == nullptr)
            return nullptr;
        engine::MoeEntityLibrary* library = game->library(); // MA 0x0006b910
        if (library == nullptr)
            return nullptr;
        if (engine::MoeEntity* player = PlayerList::getPlayer(0, library)) // MA 0x000d2770
            profile1().setLastMech(player_access::loadoutTemplate(player));
        return library;
    };
    switch (options.missionEndRequest()) { // +0x11c
    case 0:
        g_missionSelect = true;
        setByteKey("mission_sel", true);
        break;
    case 1:
    case 3:
        g_missionSelect = true;
        if (options.byte86()) { // the restart was asked for
            g_missionSelect = false;
            setByteKey("mission_sel", false);
            setByteKey("mretry", true);
        } else {
            setByteKey("mission_sel", true);
        }
        recordMech();
        break;
    case 2:
        if (!launch::store().has("mi"))
            profile1().setMissionEndPending(true);
        g_missionSelect = false;
        if (recordMech() != nullptr) {
            if (MAPlayer* local = PlayerList::local(0)) {          // MA 0x000d2e70
                if (engine::MoeEntity* vehicle = local->vehicle()) // MA 0x000d2880
                    profile1().setLastHitPoints(
                        static_cast<std::uint32_t>(entity_access::hitPoints(vehicle)));
            }
            if (g_replay)
                g_missionSelect = true;
            setByteKey("mission_sel", g_missionSelect);
        }
        break;
    default:
        break;
    }
    saveNamedProfile();
}

// MA 0x0008a830 MACampaignManager::LoadLevel
void MACampaignManager::loadLevel() {
    GameOptions& options = GameOptions::get();
    char path[260];
    std::snprintf(path, sizeof path, "\\Missions\\%s", g_file.c_str());
    options.setString00(path); // +0x00
    ++g_levelLoads;
    if (g_levelLoads > 0x17)
        g_levelLoads = 0;
    Game* game = options.game(); // +0x124
    if (game != nullptr && !game->loadMissionHeader(path))
        engine::verify("Campaign System - Level Not Found",
                       "c:\\mrmake\\buildMA\\src\\MAGoGui\\MACampaignManager.cpp", 0x296);
    if (game == nullptr)
        return;
    engine::MoeEntityLibrary* library = game->library();
    if (library == nullptr)
        return;
    const std::vector<std::uint32_t> allowed = options.allowedMechs(); // the copy of +0x128
    if (engine::MoeEntity* player = PlayerList::getPlayer(0, library)) {
        if (MAPlayer* p = asMAPlayer(player))
            (void)p->vehicleUid(); // MA 0x000d2840, its answer unused
    }
    if (allowed.empty())
        return;
    const std::uint32_t last = profile1().lastMech(); // +0x138
    bool found = false;
    for (const std::uint32_t uid : allowed)
        if (uid == last)
            found = true;
    options.setPlayerMechUid(0, found ? last : allowed.front()); // MA 0x000e57c0
}

// MA 0x0008abf0 MACampaignManager::LoadMissionTitles
int MACampaignManager::loadMissionTitles() {
    m_titles.clear(); // MA 0x0008aba0, MA 0x0008a9e0
    const auto data = readGameFile("missions\\MissionTitles.txt");
    if (!data)
        return 0;
    const auto rows = fmt::readMissionTitles(*data);
    if (!rows)
        return 0; // no [Missions]
    m_titles = *rows;
    return static_cast<int>(m_titles.size());
}

// MA 0x0008ada0 MACampaignManager::PopulateMissionSelect
void MACampaignManager::populateMissionSelect() {
    loadMissionTitles();
    if (m_barrelList == nullptr && m_form != nullptr) {
        // The root's children, the first exact MAComponentCycle (0x003845f8).
        engine::DBNode* root = m_form->root();
        for (engine::DBNode* node = root != nullptr ? root->child() : nullptr; node != nullptr;
             node = node->sibling()) {
            GoGuiComponent* c = GoGuiComponent::fromNode(node);
            if (c != nullptr && c->classId() == engine::classId("MAComponentCycle")) { // RuntimeObj::IsClass
                m_barrelList = c;
                break;
            }
        }
    }
    if (m_barrelList == nullptr)
        return;
    static_cast<MAComponentCycle*>(m_barrelList)->clear();
    // The original also formats "\Missions\<file>" here and copies
    // L"Unknown Level" into the item text, then overwrites it.
    std::u16string itemText = u"Unknown Level";
    std::int32_t title = 0;
    std::int32_t number = 0;
    const PlayerProfile& profile = profile1();
    for (std::int32_t i = 0; i < profile.recordCount(); ++i) {
        lookupMissionTitle(profile.recordFile(i), &title, &number); // the outputs carry over when not found
        itemText = textOf(title);
        static_cast<MAComponentCycle*>(m_barrelList)->addItem(itemText, i + 1, i + 1, true);
        if (i == 0) {
            if (m_picture != nullptr)
                setPicture(m_picture, number);
            if (m_description != nullptr)
                setDescription(m_description, title, number);
        }
    }
    if (!profile.campaignFinished()) {
        lookupMissionTitle(profile.file(), &title, &number);
        itemText = textOf(title);
        if (m_picture != nullptr)
            setPicture(m_picture, number);
        if (m_description != nullptr)
            setDescription(m_description, title, number);
        static_cast<MAComponentCycle*>(m_barrelList)->addItem(itemText, 0, 0, true);
        static_cast<MAComponentCycle*>(m_barrelList)->selectFirst();
        (void)static_cast<MAComponentCycle*>(m_barrelList)->setSelected(0, true);
    } else {
        static_cast<MAComponentCycle*>(m_barrelList)->selectFirst();
        (void)static_cast<MAComponentCycle*>(m_barrelList)->setSelected(1, true);
    }
}

// MA 0x0008a080 MACampaignManager::Update
std::uint32_t MACampaignManager::update() {
    if (m_form == nullptr) {
        if (m_next != 0)
            return m_next;
    } else if (m_barrel != nullptr) {
        const std::int32_t index =
            static_cast<std::int32_t>(static_cast<MAComponentCycle*>(m_barrel)->selectedId());
        if (index != g_lastSelection) {
            g_lastSelection = index;
            std::string file;
            if (index == 0)
                file = profile1().file(); // +0x54
            else
                file = profile1().recordFile(index - 1 < 0 ? 0 : index - 1);
            // OpenMA: 0 when the file has no row (the original's locals are
            // then uninitialised).
            std::int32_t title = 0;
            std::int32_t number = 0;
            lookupMissionTitle(file, &title, &number);
            World::get();
            if (m_picture != nullptr)
                setPicture(m_picture, number);
            if (m_description != nullptr)
                setDescription(m_description, title, number);
        }
    }
    return MAGoGuiDispatch::update();
}

void MACampaignManager::loadForm() {
    m_form = MAGoGuiDispatch::loadForm(kMissionSelectForm);
    if (m_form == nullptr)
        return;
    for (engine::DBNode* node = m_form->firstNode(); node != nullptr; node = node->nextNode()) {
        if (node->isKindOf(engine::GoGuiRootComponent::staticClassId())) // 0x003685c4
            continue;
        GoGuiComponent* c = GoGuiComponent::fromNode(node);
        if (c == nullptr)
            continue;
        switch (c->tabId()) {
        case 1:
            m_description = c;
            break;
        case 2:
            m_picture = c;
            break;
        case kBarrelTab:
            m_barrel = c;
            m_barrelList = c;
            break;
        default:
            break;
        }
    }
    g_missionSelectLoaded = true;
}

// MA 0x0008b060 MACampaignManager::Open
void MACampaignManager::open() {
    std::int32_t step = -1;
    g_active = true;
    g_replay = false;
    if (engine::SoundStream* music = app_state::frontEndMusic();
        music != nullptr && !music->isPlaying()) // slot 17
        music->play(true);                       // slot 6
    loadCurrentProfile();
    if (launch::store().has("mission_sel")) {
        const std::vector<std::byte>* data = launch::store().get("mission_sel");
        g_missionSelect = data != nullptr && !data->empty() && (*data)[0] != std::byte{0};
    }
    bool showSelect = false;
    if (g_missionSelect) {
        // "StartCampaign" compared with its NUL (14 bytes).
        if (profile1().section() != PlayerProfile::kStartSection || profile1().missionsEnded() != 0)
            showSelect = true;
        else
            g_missionSelect = false;
    }
    if (showSelect) {
        if (m_form == nullptr) {
            m_showBackground = true; // +0x1c
            loadForm();
        }
        // OpenMA: without a form there is no barrel to fill (the original
        // reads the missing form's root).
        if (m_form != nullptr || m_barrelList != nullptr)
            populateMissionSelect();
        if (g_missionSelect)
            setByteKey("mission_sel", true);
    } else {
        if (!profile1().missionEndPending()) { // +0x94
            bool fromRecord = false;
            if (launch::store().has("mi") && intKey("mi") != -1) {
                const std::int32_t i = intKey("mi");
                g_section = profile1().recordSection(i);
                g_file = profile1().recordFile(i);
                fromRecord = true;
            } else {
                g_section = profile1().section();
            }
            step = evaluateState(false);
            if (step == 2 || step == 3) {
                if (launch::store().has("mretry")) {
                    step = 3;
                    fromRecord = true;
                    if (launch::store().has("mi"))
                        g_replay = true;
                }
                launch::store().remove("mretry");
            }
            if (step != 1 && !fromRecord)
                storeCampaignInProfile();
        } else {
            if (!profile1().campaignFinished()) { // +0x95
                g_section = profile1().section();
                const std::int32_t n = profile1().recordCount(); // +0x170
                profile1().setRecord(n, profile1().section(), profile1().file(), profile1().missionsEnded());
                profile1().setRecordCount(n + 1);
                profile1().setMissionEndPending(false);
                step = evaluateState(true);
                if (step != 1)
                    storeCampaignInProfile();
            }
            launch::store().remove("mi");
        }
        switch (step) {
        case 1: // END
            profile1().setCampaignFinished(true);
            saveNamedProfile();
            g_missionSelect = true;
            if (m_form == nullptr) {
                loadForm();
                if (m_form != nullptr) {
                    g_missionSelect = true;
                    launch::store().remove("mission_sel");
                }
            }
            if (m_form != nullptr || m_barrelList != nullptr) // OpenMA: as above
                populateMissionSelect();
            break;
        case 2:                                              // LEVEL with its briefing
            m_next = MAMenuMissionBriefing::staticClassId(); // 0x0038390c
            loadLevel();
            break;
        case 3: // LEVEL started at once
            m_next = engine::kCommandGame;
            loadLevel();
            break;
        case 4:                                        // MOVIE
            m_next = MACampaignMovie::staticClassId(); // 0x00383ed0
            MACampaignMovie::setMovieFile(profile1().file());
            break;
        case 5: // RESET: the profile cleared but for its section (the options too)
            profile1().clear();
            profile1().setSection(PlayerProfile::kStartSection);
            saveNamedProfile();
            g_section = profile1().section();
            evaluateState(false);
            storeCampaignInProfile();
            m_next = MACampaignMovie::staticClassId();
            onMissionEnd(false);
            break;
        default:
            break;
        }
    }
    setIntKey("menu_start", static_cast<std::int32_t>(staticClassId())); // 0x003839e8
    MAGoGuiDispatch::open();
    focusFirstComponent();
}

// MA 0x00088ca0 MACampaignManager::Close
void MACampaignManager::close() {
    MAGoGuiDispatch::close();
    removeForm(m_form);
    delete m_form;
    m_form = nullptr;
    removeAllForms();
    // OpenMA: the form's components go with it (the original keeps the
    // stale pointers until the next form's are found).
    m_barrelList = nullptr;
    m_description = nullptr;
    m_picture = nullptr;
    m_barrel = nullptr;
}

// MA 0x0008aa40 MACampaignManager::OnActivate
std::uint32_t MACampaignManager::onActivate(GoGuiComponent* component) {
    g_replay = false;
    if (m_barrel == nullptr)
        return MAGoGuiDispatch::onActivate(component); // MA 0x001a9f80
    std::int32_t index = static_cast<std::int32_t>(static_cast<MAComponentCycle*>(m_barrel)->selectedId());
    if (index != 0) {
        index = index - 1 < 0 ? 0 : index - 1;
        g_section = profile1().recordSection(index);
        setIntKey("mi", index);
        const std::int32_t step = evaluateState(false);
        if (step == 2) {
            m_next = MAMenuMissionBriefing::staticClassId();
        } else if (step == 3) {
            m_next = engine::kCommandGame;
        } else if (step == 4) {
            m_next = MACampaignMovie::staticClassId();
            MACampaignMovie::setMovieFile(g_file);
            g_replay = true;
            return m_next;
        } else {
            return m_next;
        }
        loadLevel();
        g_replay = true;
        return m_next;
    }
    g_section = profile1().section();
    const std::int32_t step = evaluateState(false);
    if (step == 2) {
        m_next = MAMenuMissionBriefing::staticClassId();
        loadLevel();
    } else if (step == 3) {
        m_next = engine::kCommandGame;
        loadLevel();
    } else if (step == 4) {
        m_next = MACampaignMovie::staticClassId();
        MACampaignMovie::setMovieFile(profile1().file());
    }
    launch::store().remove("mi");
    return m_next;
}

} // namespace ma::game
