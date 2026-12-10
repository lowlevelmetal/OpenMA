#pragma once

// The dynamic music (audio map 5.2): a 0x40-byte object embedded in the Game
// at +0x88, updated at the start of every Game::Update. Each mission plays
// one of three music themes ("A", "W" or "G", the mission root's MusicType)
// at one of three levels: the music events "<theme>Level1".."Level3" of the
// Music*.cbx databases. The level follows the threat around the player:
// every so often (the hold time of the level playing) the hostile units
// within 400 m whose AI is alerted are weighed (a 'Mech 50, a tank 3, a flyer
// 2, another armed unit 1): none gives level 1, up to 49 level 2, more level
// 3. A new piece plays only after the current one has played its minimum
// time (5, 7 or 30 s by level). The crossfade is the streams' 0.5 s fades.
//
// In multiplayer games, and once a trigger's sound action stopped it for
// the level (SetEnabled), the music is stopped and stays off.

#include <cstdint>
#include <vector>

namespace ma::engine {
class MoeEntity;
}

namespace ma::game {

class MusicController {
public:
    // MA 0x00181480 MusicController::MusicController: radius 400, hold times
    // {0.5, 1, 10} s, thresholds {0, 49, INT_MAX}, dynamic and enabled, fixed
    // level 0, never evaluated, level 0, no theme (-1) and theme to read
    // (-1), no event, never switched, no minimum.
    MusicController();

    // MA 0x001814e0 MusicController::GatherNearbyObjects: the spatial
    // database's sphere query (its slot 5) around the first local player's
    // vehicle, of the radius, into `out`; 0 without a game (GameOptions
    // +0x124), in multiplayer, or without the database, player or vehicle.
    int gatherNearbyObjects(std::vector<void*>& out) const;
    // MA 0x00181570 MusicController::SetEnabled
    void setEnabled(bool enabled) { m_enabled = enabled; }
    // MA 0x00181580 MusicController::ThreatWeight(object, vehicle): the
    // weight of a scene object (a node) the query found, by its owner entity:
    // 0 unless it is an MAMover other than the vehicle, of another nation
    // than the vehicle's and not 0 or 6, whose AI brain (its slot 42) exists
    // and is alerted (+0x84); then MATank 3, MAFlyer 2, MAMech 50, else 1 when
    // it has a weapon loadout (+0xb8) and 0 without.
    static std::int32_t threatWeight(void* object, engine::MoeEntity* vehicle);
    // MA 0x00181670 MusicController::SwitchTo(level, theme): nothing when the
    // level and theme play already or the piece has not played its minimum;
    // otherwise the event playing stopped and "%cLevel%d" (A for theme 1, W
    // for 2, G otherwise; level + 1) played, the minimum time of the level
    // (0x0034da34: 5000, 7000, 30000 ms) and the game time in ms noted.
    bool switchTo(std::int32_t level, std::int32_t theme);
    // MA 0x00181730 MusicController::ComputeThreatLevel: the weights of the
    // objects summed (0 without the first local player or its vehicle); the
    // first level whose threshold the sum does not pass.
    std::int32_t computeThreatLevel(const std::vector<void*>& objects) const;
    // MA 0x001817c0 MusicController::Update
    void update();

    float radius() const { return m_radius; }
    bool dynamic() const { return m_dynamic; }
    void setDynamic(bool dynamic) { m_dynamic = dynamic; }
    bool enabled() const { return m_enabled; }
    std::int32_t fixedLevel() const { return m_fixedLevel; }
    void setFixedLevel(std::int32_t level) { m_fixedLevel = level; }
    float lastEvaluation() const { return m_lastEvaluation; }
    std::int32_t level() const { return m_level; }
    std::int32_t currentTheme() const { return m_currentTheme; }
    std::int32_t theme() const { return m_theme; }
    void setTheme(std::int32_t theme) { m_theme = theme; }
    std::uint32_t handle() const { return m_handle; }
    std::uint32_t switchTimeMs() const { return m_switchTimeMs; }
    std::uint32_t minimumPlayMs() const { return m_minimumPlayMs; }

private:
    float m_radius = 400.0f;                            // +0x00
    float m_holdSeconds[3] = {0.5f, 1.0f, 10.0f};       // +0x04 by the level playing
    std::int32_t m_thresholds[3] = {0, 49, 0x7fffffff}; // +0x10
    bool m_dynamic = true;                              // +0x1c
    bool m_enabled = true;                              // +0x1d
    std::int32_t m_fixedLevel = 0;                      // +0x20 the level when not dynamic
    float m_lastEvaluation = 0.0f;                      // +0x24 game time (s)
    std::int32_t m_level = 0;                           // +0x28
    std::int32_t m_currentTheme = -1;                   // +0x2c
    std::int32_t m_theme = -1;                          // +0x30 (-1: read the mission root's MusicType)
    std::uint32_t m_handle = 0;                         // +0x34 the ChatterBox handle playing
    std::uint32_t m_switchTimeMs = 0;                   // +0x38
    std::uint32_t m_minimumPlayMs = 0;                  // +0x3c
};

} // namespace ma::game
