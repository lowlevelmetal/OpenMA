#pragma once

// GameOptions (0x134 bytes, the singleton 0x00387d68 of MA 0x000e5620
// GameOptions::Get; unit G03): what the game, the front end and the network
// code keep between screens: the mission's paths and briefing, the network
// switch, the controller overrides of T:\gameopt.ini, the players' mech and
// loadout choices, the mission-end request, the settings entity, the current
// game and the mechs the mission allows. About 130 functions read it.
//
// Fields whose meaning is not known keep their offset as their name. The
// string setters MA 0x000e5640, 0x000e5670, 0x000e56a0 and 0x000e56d0 are
// STLport assign instantiations the plan files as library code; they are
// written here with the class. The text setters MA 0x000e50e0 and
// 0x000e50f0 are unit G15's.

#include "engine/moe/MoeEntity.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ma::engine {
class MoeEntityLibrary;
} // namespace ma::engine

namespace ma::game {

class Game;
class MAEntityLibrary;

class GameOptions {
public:
    static constexpr int kPlayers = 4;
    static constexpr int kBriefingSounds = 5;

    // MA 0x000e52d0 GameOptions::GameOptions: the strings empty; not a
    // network game, +0x85 1, invert Y, vibration and foot vibration on, the
    // layouts 0; +0x9c-+0xa4 0; the player choices (MA 0x000e5710: a new
    // MAEntityLibrary, every UID 0); the request, the settings entity, the
    // game and the allowed mechs 0.
    GameOptions();
    // MA 0x000e53e0 (the destructor): the allowed mechs, the player choices'
    // library (MA 0x000e57a0), the strings.
    ~GameOptions();
    GameOptions(const GameOptions&) = delete;
    GameOptions& operator=(const GameOptions&) = delete;

    // MA 0x000e5620 GameOptions::Get: the singleton, created on first use.
    static GameOptions& get();
    // MA 0x000e5590 GameOptions::Create: any old instance destroyed, a new
    // one made. Answers whether there is one.
    static bool create();
    // OpenMA: the instance destroyed (a test, or the end of the process).
    static void destroy();

    // MA 0x000e5100 GameOptions::LoadGameOptIni: when T:\gameopt.ini exists,
    // its [Controller] section's StickConfig and ButtonConfig ("%d") and
    // InvertYAxis, Vibration and FootVibration (IniFile::GetBool) override
    // +0x8c, +0x90, +0x87, +0x88 and +0x89. Answers whether the file loaded.
    // Nothing in the retail game writes the file and nothing reads the five
    // fields (input.md 8). OpenMA has no T: drive: the file is what
    // setGameOptIniSource provides (none by default).
    bool loadGameOptIni();
    // The same over the file's bytes (for tests and a source).
    bool loadGameOptIni(std::span<const std::byte> file);
    using GameOptIniSource = std::optional<std::vector<std::byte>> (*)();
    static void setGameOptIniSource(GameOptIniSource source);

    // MA 0x000e54a0 (unnamed; OpenMA: SettingsEntity): the MechAssaultSettings
    // child of the global library's root, found once by class name; without a
    // global library, a root or such a child, a default instance (the static
    // 0x00387d70, constructed on first use).
    engine::MoeEntity* settingsEntity();
    // MA 0x000e5260 (unnamed; OpenMA: LevelMissionType): the MissionType
    // (+0x114) of the level library's root, an MARoot (the IsExactly test
    // before it is unused). OpenMA: 0 without a root or when it is none.
    static std::uint32_t levelMissionType();
    // MA 0x000e5290 (unnamed; named by unit G02 GameOptions_RefreshHeader):
    // the allowed mechs cleared.
    void clearAllowedMechs() { m_allowedMechs.clear(); }

    // --- the player choices (+0xa8, 0x74 bytes; MA 0x000e5710 their
    // constructor, MA 0x000e57a0 the library's release) ---------------------------
    // MA 0x000e57c0 (unnamed; OpenMA: SetPlayerMechUid(i, uid)): false for an
    // index outside 0-3.
    bool setPlayerMechUid(int player, std::uint32_t uid);
    // MA 0x000e57e0 GameOptions::GetPlayerMechUID: 0 outside 0-3.
    std::uint32_t playerMechUid(int player) const;
    // MA 0x000e5800 (unnamed; OpenMA: PlayerLoadout(i)): the entity of the
    // player's loadout UID (FindByUID through the UID map) when it is an
    // MAWeaponLoadout.
    engine::MoeEntity* playerLoadout(int player) const;
    std::uint32_t playerLoadoutUid(int player) const;
    void setPlayerLoadoutUid(int player, std::uint32_t uid);
    MAEntityLibrary* playerLibrary() const { return m_playerLibrary.get(); }

    // --- fields -------------------------------------------------------------------------
    const std::string& string00() const { return m_string00; }
    void setString00(std::string_view s) { m_string00 = s; }
    const std::string& string0c() const { return m_string0c; }
    void setString0c(std::string_view s) { m_string0c = s; }
    const std::string& missionPath() const { return m_missionPath; }
    void setMissionPath(std::string_view path) { m_missionPath = path; }
    // MA 0x000e5640, 0x000e5670, 0x000e56a0: +0x24, +0x30, +0x3c.
    const std::string& missionImage() const { return m_missionImage; }
    void setMissionImage(std::string_view path) { m_missionImage = path; }
    const std::string& mapImage() const { return m_mapImage; }
    void setMapImage(std::string_view path) { m_mapImage = path; }
    const std::string& briefingMovie() const { return m_briefingMovie; }
    void setBriefingMovie(std::string_view path) { m_briefingMovie = path; }
    // MA 0x000e56d0: +0x48 + index * 0xc (OpenMA: an index outside 0-4 is
    // ignored).
    const std::string& briefingSound(int index) const;
    void setBriefingSound(std::string_view path, int index);
    bool isMultiplayer() const { return m_multiplayer; }
    void setMultiplayer(bool on) { m_multiplayer = on; }
    bool byte85() const { return m_byte85; }
    void setByte85(bool on) { m_byte85 = on; }
    bool byte86() const { return m_byte86; }
    void setByte86(bool on) { m_byte86 = on; }
    bool invertY() const { return m_invertY; }
    bool vibration() const { return m_vibration; }
    bool footVibration() const { return m_footVibration; }
    std::int32_t stickConfig() const { return m_stickConfig; }
    std::int32_t buttonConfig() const { return m_buttonConfig; }
    std::uint32_t missionNumber() const { return m_missionNumber; }
    void setMissionNumber(std::uint32_t n) { m_missionNumber = n; }
    std::uint32_t feObjectiveCount() const { return m_feObjectiveCount; }
    void setFeObjectiveCount(std::uint32_t n) { m_feObjectiveCount = n; }
    std::uint32_t briefingText() const { return m_briefingText; }
    // MA 0x000e50e0 (named GameOptions::SetBriefingText): the store of +0x9c.
    // MA 0x000e50f0 (named GameOptions::SetTitleText): the store of +0xa0, a
    // body /OPT:ICF shares with other classes' +0xa0 setters. Both sit in
    // the camera code's range (the plan gives them to unit G15); for
    // GameOptions they are these member stores.
    void setBriefingText(std::uint32_t textId) { m_briefingText = textId; }
    std::uint32_t titleText() const { return m_titleText; }
    void setTitleText(std::uint32_t textId) { m_titleText = textId; }
    std::uint32_t fieldA4() const { return m_fieldA4; }
    // The player choices' +0x10 and +0x20 words (zero; no reader found).
    std::uint32_t fieldB8(int player) const { return m_fieldB8[static_cast<std::size_t>(player & 3)]; }
    const std::array<std::uint32_t, 4>& fieldC8(int player) const {
        return m_fieldC8[static_cast<std::size_t>(player & 3)];
    }
    std::int32_t missionEndRequest() const { return m_missionEndRequest; }
    void setMissionEndRequest(std::int32_t value) { m_missionEndRequest = value; }
    Game* game() const { return m_game; }
    void setGame(Game* game) { m_game = game; }
    const std::vector<std::uint32_t>& allowedMechs() const { return m_allowedMechs; }
    // The STLport vector assignment MA 0x000e99c0 (library code).
    void setAllowedMechs(const std::vector<std::uint32_t>& mechs) { m_allowedMechs = mechs; }

private:
    std::string m_string00;                                         // +0x00
    std::string m_string0c;                                         // +0x0c
    std::string m_missionPath;                                      // +0x18
    std::string m_missionImage;                                     // +0x24
    std::string m_mapImage;                                         // +0x30
    std::string m_briefingMovie;                                    // +0x3c
    std::array<std::string, kBriefingSounds> m_briefingSounds;      // +0x48
    bool m_multiplayer = false;                                     // +0x84
    bool m_byte85 = true;                                           // +0x85
    bool m_byte86 = false;                                          // +0x86 (not set by the constructor)
    bool m_invertY = true;                                          // +0x87 gameopt.ini InvertYAxis
    bool m_vibration = true;                                        // +0x88 Vibration
    bool m_footVibration = true;                                    // +0x89 FootVibration
    std::int32_t m_stickConfig = 0;                                 // +0x8c StickConfig
    std::int32_t m_buttonConfig = 0;                                // +0x90 ButtonConfig
    std::uint32_t m_missionNumber = 0;                              // +0x94 (not set by the constructor)
    std::uint32_t m_feObjectiveCount = 0;                           // +0x98 (not set by the constructor)
    std::uint32_t m_briefingText = 0;                               // +0x9c
    std::uint32_t m_titleText = 0;                                  // +0xa0
    std::uint32_t m_fieldA4 = 0;                                    // +0xa4
    std::array<std::uint32_t, kPlayers> m_playerMechs{};            // +0xa8
    std::array<std::uint32_t, kPlayers> m_fieldB8{};                // +0xb8
    std::array<std::array<std::uint32_t, 4>, kPlayers> m_fieldC8{}; // +0xc8
    std::unique_ptr<MAEntityLibrary> m_playerLibrary;               // +0x108
    std::array<std::uint32_t, kPlayers> m_playerLoadouts{};         // +0x10c
    std::int32_t m_missionEndRequest = 0;                           // +0x11c
    engine::MoeEntity* m_settings = nullptr;                        // +0x120
    Game* m_game = nullptr;                                         // +0x124
    std::vector<std::uint32_t> m_allowedMechs;                      // +0x128
};

} // namespace ma::game
