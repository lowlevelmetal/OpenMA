// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "core/Trace.h"

namespace ma::trace {

namespace {
Sink g_sink = nullptr;
}

void setSink(Sink sink) { g_sink = sink; }
bool active() { return g_sink != nullptr; }
void note(std::string_view what) {
    if (g_sink)
        g_sink(what);
}

} // namespace ma::trace
