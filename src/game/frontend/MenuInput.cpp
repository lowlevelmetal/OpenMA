#include "game/frontend/MenuInput.h"

#include "game/world/World.h"
#include "input/InputLayer.h"

namespace ma::game::menu_input {

namespace {

// What a handle points at without an input layer: never pressed.
const input::ChannelState kIdle{};

} // namespace

input::ChannelTable* channels() {
    input::InputLayer* layer = World::inputLayer();
    return layer != nullptr ? &layer->channels() : nullptr;
}

// MA 0x0001c460 InputBinding::Bind, MA 0x0001c440 Input::GetButtonState
const input::ChannelState* bind(int channel, int device) {
    if (const input::ChannelTable* table = channels()) {
        if (const input::ChannelState* state = table->get(channel, device))
            return state;
    }
    return &kIdle;
}

std::uint32_t previousStamp() {
    const input::ChannelTable* table = channels();
    return table != nullptr ? table->previousStamp() : 0;
}

} // namespace ma::game::menu_input
