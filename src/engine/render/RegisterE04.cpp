// Unit E04's registration (named in E04.regunit). The texture, mesh and
// vertex and index data classes are neither RuntimeClass nor MoeClassInfo
// classes: there is nothing to attach. The unit's one static initialiser
// slot (33), MA 0x00234520, constructs the vertex buffer pool at 0x367918
// (MA 0x00046b90).
#include "engine/bootstrap/Registry.h"
#include "engine/render/VertexBufferPool.h"

namespace ma::engine {

void registerE04(Registry& registry) {
    // MA 0x00234520 StaticInit_Object_367918
    registry.addStaticInitialiser(33, 0x00234520, "vertex buffer pool (0x367918)",
                                  &VertexBufferPool::constructGlobal);
}

} // namespace ma::engine
