#pragma once

// The port of the original's static initialisation (local/re/port/PLAN.md
// 4.9): MA 0x0001b6be _cinit, which runs the 379 slots of the initialiser
// table 0x33c850 before main, registering every class and constructing the
// process-lifetime objects.

#include "engine/bootstrap/Registry.h"

namespace ma::game {

// Calls every unit's registration function, in the order of the units' ids.
// Generated at configure time (RegisterAll.gen.cpp) from the <UnitId>.regunit
// files under src/engine, src/nal and src/game: each holds one line, the
// qualified name of the unit's `void (ma::engine::Registry&)` function. A
// unit adds its file next to its sources; no list is edited.
void registerUnits(engine::Registry& registry);

// Resets the registry (every class registered, in slot order), runs
// registerUnits (factories and static initialisers), then the static
// initialisers in slot order. Run at start, and again where the original
// relaunches its executable.
void registerAll(engine::Registry& registry = engine::registry());

} // namespace ma::game
