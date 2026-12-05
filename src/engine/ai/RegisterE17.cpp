// Unit E17's registration (named in E17.regunit). Its classes are plain
// engine classes, in neither of the original's class registries; its one
// static initialiser constructs MoePathGraph's query scratch vector.
#include "engine/ai/MoePathGraph.h"
#include "engine/bootstrap/Registry.h"

namespace ma::engine {

void registerE17(Registry& registry) {
    // MA 0x00237da0 StaticInit_Object_5254b8 (slot 376)
    registry.addStaticInitialiser(376, 0x00237da0, "path graph query scratch",
                                  &MoePathGraph::constructQueryScratch);
}

} // namespace ma::engine
