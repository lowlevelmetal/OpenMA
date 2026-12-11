// Unit G05's registration (named in G05.regunit): the factory of MAMech.
// The class registration itself (MA 0x00235420 StaticInit_Register_MAMech:
// EntityType::RegisterThunk(info 0x0034c33c), then the class id global
// 0x00387e8c) is the registry's, in its slot (154).
#include "engine/bootstrap/Registry.h"
#include "game/mech/MAMech.h"

namespace ma::game {

void registerG05(engine::Registry& registry) {
    registry.setFactory(engine::classId("MAMech"), &MAMech::create);
}

} // namespace ma::game
