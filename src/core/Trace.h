// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

// OpenMA debugging aid (not in MA): notes of work that can make a frame
// slow (a texture loaded, a pipeline made), for the app's hitch log
// (app/FrameTiming.h, OPENMA_DEBUG_HITCHES). Without a sink set, notes cost
// a branch; build the text only when active() says so.

#include <chrono>
#include <string_view>

namespace ma::trace {

using Sink = void (*)(std::string_view);

// Where the notes go (null: nowhere).
void setSink(Sink sink);
bool active();
void note(std::string_view what);

// Milliseconds since `start`, for the notes.
inline double msSince(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

} // namespace ma::trace
