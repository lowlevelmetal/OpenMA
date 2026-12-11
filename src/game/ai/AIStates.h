#pragma once

// How the brains add their states (unit G11): MoeAIStateMachine::AddSubState
// (MA 0x0021c140) with the behaviour class id the state serves as its key
// (0 for the states every brain runs on its own, attack, walking, driving).
// The states are units G12 and G42's; while a state's constructor is
// pending its stub answers null and the brain leaves the state out
// (OpenMA: the original only meets a null state when its heap is full).

#include "engine/ai/MoeAIStateMachine.h"

#include <cstdint>
#include <memory>
#include <utility>

namespace ma::game {

inline void addState(engine::MoeAIStateMachine& machine, std::unique_ptr<engine::MoeAIState> state,
                     std::uint32_t key) {
    if (state != nullptr)
        machine.addSubState(std::move(state), key); // MA 0x0021c140
}

} // namespace ma::game
