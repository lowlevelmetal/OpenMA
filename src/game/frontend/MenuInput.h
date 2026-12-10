#pragma once

// The front end's reads of the input layer (unit G32): the button handles
// the screens keep and the edge tests the original writes inline against
// the previous input stamp (g_PrevInputStamp 0x0035662c).

#include "input/Channels.h"

#include <cstdint>

namespace ma::input {
class ChannelTable;
} // namespace ma::input

namespace ma::game::menu_input {

// The channel table of the process's input layer (World::inputLayer), null
// without one.
input::ChannelTable* channels();

// MA 0x0001c460 InputBinding::Bind and MA 0x0001c440 Input::GetButtonState:
// the snapshot entry of a channel of a device (0 = any pad, 1-4 = ports).
// OpenMA: without an input layer (or out of range), an entry that is never
// pressed.
const input::ChannelState* bind(int channel, int device);

// g_PrevInputStamp (0x0035662c); 0 without an input layer.
std::uint32_t previousStamp();

// Pressed this frame: the previous stamp below the entry's press stamp.
inline bool pressed(const input::ChannelState* state) {
    return previousStamp() < state->pressStamp;
}
// Released this frame: likewise with the release stamp.
inline bool released(const input::ChannelState* state) {
    return previousStamp() < state->releaseStamp;
}

} // namespace ma::game::menu_input
