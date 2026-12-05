// Unit E02's registration (named in E02.regunit). The sound classes are
// plain engine classes, in neither of the original's class registries, and
// the unit has no static initialiser of its own: the five sound statistics
// stopwatches (slots 28-32) are unit B01's statics, and the sound globals
// (the heaps, the stream thread's lock and flag) are zero-initialised data.
#include "engine/bootstrap/Registry.h"

namespace ma::engine {

void registerE02(Registry&) {}

} // namespace ma::engine
