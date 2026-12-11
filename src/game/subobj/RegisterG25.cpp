// Unit G25's registration (named in G25.regunit): the factories of the tree
// rustle, terrain hit, position, kill entity, blend, state and scale
// modifiers. The class registrations themselves (MA 0x00235e10
// StaticInit_Register_MAModSubObjectTreeRustle, 0x00235e30 _TerrainHit,
// 0x00235e50 _Position, 0x00235e70 _KillEntity, 0x00235e90 _Blend,
// 0x00235eb0 _State, 0x00235ed0 _Scale: EntityType::RegisterThunk(info), then
// the class id global) are the registry's, in their slots (233-239).
#include "engine/bootstrap/Registry.h"
#include "game/subobj/MAModSubObjectBlend.h"
#include "game/subobj/MAModSubObjectKillEntity.h"
#include "game/subobj/MAModSubObjectPosition.h"
#include "game/subobj/MAModSubObjectScale.h"
#include "game/subobj/MAModSubObjectState.h"
#include "game/subobj/MAModSubObjectTerrainHit.h"
#include "game/subobj/MAModSubObjectTreeRustle.h"

namespace ma::game {

void registerG25(engine::Registry& registry) {
    using engine::classId;
    registry.setFactory(classId("MAModSubObjectTreeRustle"), &MAModSubObjectTreeRustle::create);
    registry.setFactory(classId("MAModSubObjectTerrainHit"), &MAModSubObjectTerrainHit::create);
    registry.setFactory(classId("MAModSubObjectPosition"), &MAModSubObjectPosition::create);
    registry.setFactory(classId("MAModSubObjectKillEntity"), &MAModSubObjectKillEntity::create);
    registry.setFactory(classId("MAModSubObjectBlend"), &MAModSubObjectBlend::create);
    registry.setFactory(classId("MAModSubObjectState"), &MAModSubObjectState::create);
    registry.setFactory(classId("MAModSubObjectScale"), &MAModSubObjectScale::create);
}

} // namespace ma::game
