// Unit G17's registration (named in G17.regunit): the factories of the
// terrain entity and the zone layers' entity. The class registrations
// themselves (MA 0x00235360 StaticInit_Register_MATerrain and 0x00235ad0
// StaticInit_Register_MATerrainInfo: EntityType::RegisterThunk(info), then the
// class id globals 0x00387d30 and 0x00388e7c) are the registry's, in their
// slots (148, 207).
#include "engine/bootstrap/Registry.h"
#include "game/world/terrain/MATerrain.h"
#include "game/world/terrain/MATerrainInfo.h"

namespace ma::game {

void registerG17(engine::Registry& registry) {
    using engine::classId;
    registry.setFactory(classId("MATerrain"), &MATerrain::create);
    registry.setFactory(classId("MATerrainInfo"), &MATerrainInfo::create);
}

} // namespace ma::game
