#include "game/mission/MissionState.h"

#include "game/world/World.h"

#include <algorithm>
#include <format>

namespace ma::game {

namespace {

// The byte an objective's variable slot reads: slot values of 30 and more
// are skipped by the caller, -1 too. OpenMA: another negative slot reads 0
// (the original reads the byte that far before the variables, the padding
// after the names or a name's characters).
std::uint8_t slotByte(const std::array<std::uint8_t, MissionState::kVariableCount>& variables,
                      std::int32_t slot) {
    return slot >= 0 ? variables[static_cast<std::size_t>(slot)] : 0;
}

} // namespace

// MA 0x00235440 StaticInit_Array_388690
MissionState& MissionState::get() {
    static MissionState state;
    return state;
}

// MA 0x000fc440 MissionState::Reset
void MissionState::reset() {
    for (int i = 0; i < kVariableCount; ++i) {
        m_variables[static_cast<std::size_t>(i)] = 1;
        setVariableName(i, std::format("Variable {}", i));
    }
    for (int i = 0; i < kObjectiveCount; ++i) {
        MissionObjective& o = m_objectives[static_cast<std::size_t>(i)];
        o.editorName = std::format("Objective {}", i);
        o.enabled = false;
        o.descId = 0;
        o.textId = 0;
        o.soundEvent.clear();
        o.image.clear();
        o.complete = false;
        o.unknown59 = 1;
        o.variables.fill(-1);
        o.objects.clear();
    }
    m_current = 0;
}

// MA 0x000fc210 MissionObjectives::Update
void MissionState::updateObjectives() {
    World::get().trackItPlayerStats(); // MA 0x000c8790
    for (int i = 0; i < kObjectiveCount; ++i) {
        MissionObjective& o = m_objectives[static_cast<std::size_t>(i)];
        if (o.complete || !o.enabled)
            continue;
        std::uint8_t all = 1;
        bool any = false;
        for (std::size_t k = 0; k < static_cast<std::size_t>(MissionObjective::kVariableCount); ++k) {
            const std::int32_t slot = o.variables[k];
            if (slot == -1 || slot >= kVariableCount)
                continue;
            // The first slot ANDs with 1, the others with the running value.
            all = k == 0 ? static_cast<std::uint8_t>(slotByte(m_variables, slot) & 1)
                         : static_cast<std::uint8_t>(all & slotByte(m_variables, slot));
            any = true;
        }
        if (all != 0 && any) {
            o.complete = true;
            if (i == m_current)
                advanceCurrent();
        }
    }
    bool anyEnabled = false;
    for (const MissionObjective& o : m_objectives) {
        if (!o.enabled)
            continue;
        if (!o.complete)
            return;
        anyEnabled = true;
    }
    if (anyEnabled)
        m_variables[kAllObjectivesCompleteVariable] = 1;
}

// MA 0x000fc1a0 MissionObjectives::AdvanceCurrent
void MissionState::advanceCurrent() {
    ++m_current;
    if (m_current > 9)
        m_current = 9;
    for (std::int32_t k = m_current; k < kObjectiveCount; ++k) {
        const MissionObjective& o = m_objectives[static_cast<std::size_t>(k)];
        if (!o.complete || !o.enabled)
            break;
        ++m_current;
    }
}

// MA 0x000c8790 (the objective part; the rest is World::trackItPlayerStats)
void MissionState::trackItVehicle(std::uint32_t vehicleUid) {
    MissionObjective& o = m_objectives[0];
    o.variables.fill(kVariableCount);
    m_current = 0;
    o.complete = false;
    o.enabled = true;
    o.descId = 0;
    o.textId = 0;
    o.soundEvent.clear();
    o.image.clear();
    o.objects.clear();
    o.editorName.clear();
    o.objects.push_back(vehicleUid);
}

std::uint8_t MissionState::variable(int index) const {
    if (index < 0 || index >= kVariableCount)
        return 0;
    return m_variables[static_cast<std::size_t>(index)];
}

void MissionState::setVariable(int index, std::uint8_t value) {
    if (index < 0 || index >= kVariableCount)
        return;
    m_variables[static_cast<std::size_t>(index)] = value;
}

std::string_view MissionState::variableName(int index) const {
    if (index < 0 || index >= kVariableCount)
        return {};
    const auto& name = m_variableNames[static_cast<std::size_t>(index)];
    return {name.data(), static_cast<std::size_t>(std::find(name.begin(), name.end(), '\0') - name.begin())};
}

// strncpy(name, text, 0x3c): at most 0x3c characters, the rest of those
// 0x3c bytes zeroed; the buffer's last five bytes are never written.
void MissionState::setVariableName(int index, std::string_view text) {
    if (index < 0 || index >= kVariableCount)
        return;
    auto& name = m_variableNames[static_cast<std::size_t>(index)];
    const std::size_t n =
        std::min(text.find('\0') == std::string_view::npos ? text.size() : text.find('\0'), kNameMax);
    std::copy_n(text.data(), n, name.begin());
    std::fill(name.begin() + static_cast<std::ptrdiff_t>(n),
              name.begin() + static_cast<std::ptrdiff_t>(kNameMax), '\0');
}

} // namespace ma::game
