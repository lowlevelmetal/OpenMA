// Unit E04's registration (named in E04.regunit). The texture, mesh and
// vertex and index data classes are neither RuntimeClass nor MoeClassInfo
// classes: there is nothing to attach. The unit's one static initialiser
// slot, MA 0x00234520 (the vertex buffer pool at 0x367918, constructed by MA
// 0x00046b90), goes with the pool's methods to unit E05 (see
// docs/parity/E04-textures-meshes.md).
#include "engine/bootstrap/Registry.h"

namespace ma::engine {

void registerE04(Registry& registry) {
    (void)registry;
}

} // namespace ma::engine
