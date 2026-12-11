#include "game/player/GameOptions.h"

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "fmt/IniFile.h"
#include "game/mission/MARoot.h"
#include "game/player/G03Pending.h"
#include "game/player/MechAssaultSettings.h"
#include "game/world/MAEntityLibrary.h"
#include "game/world/World.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
namespace pending = g03_pending;

namespace {

// 0x00387d68
std::unique_ptr<GameOptions>& instance() {
    static std::unique_ptr<GameOptions> options;
    return options;
}

GameOptions::GameOptIniSource g_gameOptIniSource = nullptr;

// The static default settings (0x00387d70, constructed by MA 0x0016f570 on
// first use under the guard bit 0x00387dec, destroyed at exit by MA
// 0x00238110).
MechAssaultSettings& defaultSettings() {
    static MechAssaultSettings settings;
    return settings;
}

} // namespace

// MA 0x000e52d0 GameOptions::GameOptions, with MA 0x000e5710 (the player
// choices' constructor).
GameOptions::GameOptions() : m_playerLibrary(std::make_unique<MAEntityLibrary>()) {}

// MA 0x000e53e0 (the destructor), MA 0x000e57a0 (the player choices'
// library released through its slot 3)
GameOptions::~GameOptions() = default;

// MA 0x000e5620 GameOptions::Get
GameOptions& GameOptions::get() {
    if (!instance())
        create();
    return *instance();
}

// MA 0x000e5590 GameOptions::Create
bool GameOptions::create() {
    instance().reset();
    instance() = std::make_unique<GameOptions>();
    return instance() != nullptr;
}

void GameOptions::destroy() {
    instance().reset();
}

void GameOptions::setGameOptIniSource(GameOptIniSource source) {
    g_gameOptIniSource = source;
}

// MA 0x000e5100 GameOptions::LoadGameOptIni ("t:\gameopt.ini": File::Exists,
// then IniFile::Load).
bool GameOptions::loadGameOptIni() {
    if (g_gameOptIniSource == nullptr)
        return false;
    const std::optional<std::vector<std::byte>> file = g_gameOptIniSource();
    if (!file)
        return false;
    return loadGameOptIni(*file);
}

bool GameOptions::loadGameOptIni(std::span<const std::byte> file) {
    fmt::IniFile ini;
    ini.parse(file);
    if (ini.findSection("[Controller]")) {
        std::int32_t value = 0;
        if (ini.scan("StickConfig", "%d", &value) != 0)
            m_stickConfig = value;
        if (ini.scan("ButtonConfig", "%d", &value) != 0)
            m_buttonConfig = value;
        bool flag = false;
        if (ini.getBool("InvertYAxis", flag))
            m_invertY = flag;
        if (ini.getBool("Vibration", flag))
            m_vibration = flag;
        if (ini.getBool("FootVibration", flag))
            m_footVibration = flag;
    }
    return true;
}

// MA 0x000e54a0
MoeEntity* GameOptions::settingsEntity() {
    if (m_settings != nullptr)
        return m_settings;
    MechAssaultSettings& fallback = defaultSettings();
    // World::Get (OpenMA: the World is not made here when there is none yet).
    if (World::instance() != nullptr) {
        if (engine::MoeEntityLibrary* global = World::get().globalLibrary()) {
            if (MoeEntity* root = global->root())
                m_settings = root->findChildByClassName("MechAssaultSettings");
        }
    }
    if (m_settings == nullptr)
        m_settings = &fallback;
    return m_settings;
}

// MA 0x000e5260
std::uint32_t GameOptions::levelMissionType() {
    engine::MoeEntityLibrary* level = World::get().levelLibrary();
    // OpenMA: the original reads +0x114 of whatever the root is, a null one
    // included.
    const MARoot* root = MARoot::from(level != nullptr ? level->root() : nullptr);
    return root != nullptr ? static_cast<std::uint32_t>(root->missionType()) : 0;
}

// MA 0x000e57c0
bool GameOptions::setPlayerMechUid(int player, std::uint32_t uid) {
    if (player < 0 || player >= kPlayers)
        return false;
    m_playerMechs[static_cast<std::size_t>(player)] = uid;
    return true;
}

// MA 0x000e57e0 GameOptions::GetPlayerMechUID
std::uint32_t GameOptions::playerMechUid(int player) const {
    if (player < 0 || player >= kPlayers)
        return 0;
    return m_playerMechs[static_cast<std::size_t>(player)];
}

// MA 0x000e5800
MoeEntity* GameOptions::playerLoadout(int player) const {
    if (player < 0 || player >= kPlayers || !m_playerLibrary)
        return nullptr;
    MoeEntity* loadout = m_playerLibrary->findByUid(m_playerLoadouts[static_cast<std::size_t>(player)], true);
    if (loadout == nullptr || !loadout->isKindOf(classId("MAWeaponLoadout")))
        return nullptr;
    return loadout;
}

std::uint32_t GameOptions::playerLoadoutUid(int player) const {
    if (player < 0 || player >= kPlayers)
        return 0;
    return m_playerLoadouts[static_cast<std::size_t>(player)];
}

void GameOptions::setPlayerLoadoutUid(int player, std::uint32_t uid) {
    if (player >= 0 && player < kPlayers)
        m_playerLoadouts[static_cast<std::size_t>(player)] = uid;
}

const std::string& GameOptions::briefingSound(int index) const {
    static const std::string none;
    if (index < 0 || index >= kBriefingSounds)
        return none;
    return m_briefingSounds[static_cast<std::size_t>(index)];
}

// MA 0x000e56d0
void GameOptions::setBriefingSound(std::string_view path, int index) {
    if (index >= 0 && index < kBriefingSounds)
        m_briefingSounds[static_cast<std::size_t>(index)] = path;
}

} // namespace ma::game
