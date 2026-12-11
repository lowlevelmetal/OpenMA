// Unit G11's registration (named in G11.regunit): the factory of the path
// database. The class registration itself (MA 0x002359f0
// StaticInit_Register_MAPathDB: EntityType::RegisterThunk(info 0x0034cb90),
// then the class id global 0x00388e0c) is the registry's, in its slot (200).
// The brains and the path graphs are not registered classes: the units make
// their brains (MAMech embeds one at +0x5a0) and MAPathDB its graphs.
#include "engine/bootstrap/Registry.h"
#include "game/ai/MAPathDB.h"

namespace ma::game {

void registerG11(engine::Registry& registry) {
    registry.setFactory(engine::classId("MAPathDB"), &MAPathDB::create);
}

} // namespace ma::game
