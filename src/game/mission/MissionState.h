#pragma once

// The mission's scripting state (unit G27; local/re/maps/ai.md 3.1,
// gameobj.md 5): thirty mission variables with their editor names, ten
// objectives and the current one. The original keeps them in globals
// (0x00387ec8 the current objective, 0x00387ed0 the names, 0x00388670 the
// variables, 0x00388690 the objectives); here they are one process-wide
// object, as statically initialised as the original's.
//
// MARoot's LoadProperties fills them from the level's root (the variables'
// initial states and names, the objectives' texts, the variables each one
// waits for and the entities it points at); MATrigger and the triggers read
// the variables, MAActionMissionVariableSet writes them (units G28, G29), and
// MissionObjectives::Update completes the objectives at the end of each frame
// (GameSession::Frame, after the sound statistics). The HUD and the menus
// read the objectives.

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ma::game {

// One objective record (0x68 bytes; the ten records sit at 0x00388690 +
// 0x68 * i).
struct MissionObjective {
    // The variables slots an objective waits for: -1 is none, an index of 30
    // or more is ignored.
    static constexpr int kVariableCount = 10;

    std::string editorName;   // +0x00 ObjectiveEditorName%d
    bool enabled = false;     // +0x0c ObjectiveEnabledBool%d
    std::uint32_t textId = 0; // +0x10 ObjectiveItemText%d
    std::uint32_t descId = 0; // +0x14 ObjectiveItemDesc%d
    std::string image;        // +0x18 ObjectiveImage%d
    std::string soundEvent;   // +0x24 SoundEvent%d
    // +0x30 ob%dvar%d. The static construction leaves them 0 (the original's
    // zeroed data) until MissionState::Reset sets them to -1.
    std::array<std::int32_t, kVariableCount> variables{};
    bool complete = false; // +0x58
    // +0x59: set to 1 by MissionState::Reset; no reader found.
    std::uint8_t unknown59 = 0;
    std::vector<std::uint32_t> objects; // +0x5c ob%dobj%d: the UIDs the HUD's carat points at
};

class MissionState {
public:
    static constexpr int kVariableCount = 30;
    static constexpr int kObjectiveCount = 10;
    // The editor names' buffers (0x41 bytes each); names are copied with
    // strncpy and at most this many characters.
    static constexpr std::size_t kNameBuffer = 0x41;
    static constexpr std::size_t kNameMax = 0x3c;
    // MissionObjectives::Update sets this variable (0x0038868d) once every
    // enabled objective is complete.
    static constexpr int kAllObjectivesCompleteVariable = 29;

    // MA 0x00235440 StaticInit_Array_388690 (the objective records
    // constructed, MA 0x000fc370 each, their destructor 0x000fc3d0 registered
    // with atexit through MA 0x00238170): the process-wide state, its data
    // zero.
    static MissionState& get();

    // MA 0x000fc440 MissionState::Reset: every variable true and named
    // "Variable %d"; every objective named "Objective %d", disabled, its texts
    // 0, image and sound empty, incomplete, byte +0x59 set, no variables (-1)
    // and no objects; the current objective 0.
    void reset();

    // MA 0x000fc210 MissionObjectives::Update: first the World's "it" player
    // (MA 0x000c8790, World::trackItPlayerStats). Then every enabled,
    // incomplete objective that names at least one variable completes when
    // all the variables it names are set (bytes ANDed; slots -1 and 30 or
    // more are skipped); completing the current one advances it. Finally,
    // when there is an enabled objective and all enabled objectives are
    // complete, variable 29 is set.
    void updateObjectives();
    // MA 0x000fc1a0 MissionObjectives::AdvanceCurrent: the current objective
    // goes to the next one (at most 9), then on past every objective that is
    // enabled and complete (up to 10).
    void advanceCurrent();

    // The part of MA 0x000c8790 (World::TrackItPlayerStats) that writes the
    // objectives: objective 0 becomes the "it" player's vehicle (variables 30,
    // current 0, enabled, incomplete, texts 0, sound, image and name empty,
    // the one object `vehicleUid`).
    void trackItVehicle(std::uint32_t vehicleUid);

    std::int32_t currentObjective() const { return m_current; }
    void setCurrentObjective(std::int32_t index) { m_current = index; }

    // The variables (bytes; LoadProperties and Reset store 0 or 1, the
    // actions any byte). Out of range: 0 and nothing (OpenMA).
    std::uint8_t variable(int index) const;
    void setVariable(int index, std::uint8_t value);
    // The editor names (0x41-byte buffers, NUL-terminated by construction).
    std::string_view variableName(int index) const;
    // strncpy(name, text, 0x3c) into the buffer.
    void setVariableName(int index, std::string_view text);

    MissionObjective& objective(int index) { return m_objectives[static_cast<std::size_t>(index)]; }
    const MissionObjective& objective(int index) const {
        return m_objectives[static_cast<std::size_t>(index)];
    }

private:
    std::int32_t m_current = 0;                                                  // 0x00387ec8
    std::array<std::array<char, kNameBuffer>, kVariableCount> m_variableNames{}; // 0x00387ed0
    std::array<std::uint8_t, kVariableCount> m_variables{};                      // 0x00388670
    std::array<MissionObjective, kObjectiveCount> m_objectives;                  // 0x00388690
};

} // namespace ma::game
