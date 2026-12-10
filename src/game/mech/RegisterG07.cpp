// Unit G07's registration (named in G07.regunit): the factory of MAMover.
// The class registration itself (MA 0x00235530 StaticInit_Register_MAMover:
// EntityType::RegisterThunk(info 0x0034c51c), then the class id global
// 0x00388b2c) is the registry's, in its slot (162). The messages and the
// physics body are not registered classes.
#include "engine/bootstrap/Registry.h"
#include "game/mech/MAMover.h"

namespace ma::game {

void registerG07(engine::Registry& registry) {
    registry.setFactory(engine::classId("MAMover"), &MAMover::create);
}

} // namespace ma::game
