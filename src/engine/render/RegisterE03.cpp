// Unit E03's registration (named in E03.regunit). The renderer's classes are
// neither RuntimeClass nor MoeClassInfo classes and the unit has no static
// initialiser slot: there is nothing to attach. The renderer is made on
// first use (Renderer::Instance, MA 0x000335b0).
#include "engine/bootstrap/Registry.h"

namespace ma::engine {

void registerE03(Registry& registry) {
    (void)registry;
}

} // namespace ma::engine
