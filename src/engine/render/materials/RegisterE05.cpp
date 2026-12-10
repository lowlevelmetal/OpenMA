// Unit E05's registration (named in E05.regunit). The materials and the
// lights are neither RuntimeClass nor MoeClassInfo classes and the unit has
// no static initialiser slot: there is nothing to attach. The material
// manager and the lights are made by the renderer.
#include "engine/bootstrap/Registry.h"

namespace ma::engine {

void registerE05(Registry& registry) {
    (void)registry;
}

} // namespace ma::engine
