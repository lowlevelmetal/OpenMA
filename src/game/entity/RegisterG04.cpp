// Unit G04's registration (named in G04.regunit): the factories of MAEntity,
// MACorporal and MADummyObj. The class registrations themselves (MA
// 0x002354f0 StaticInit_Register_MAEntity, 0x00235400
// StaticInit_Register_MACorporal, 0x002364f0 StaticInit_Register_MADummyObj:
// EntityType::RegisterThunk(info), then the class id global) are the
// registry's, in their slots (160, 153, 288).
#include "engine/bootstrap/Registry.h"
#include "game/entity/MACorporal.h"
#include "game/entity/MADummyObj.h"
#include "game/entity/MAEntity.h"

namespace ma::game {

void registerG04(engine::Registry& registry) {
    registry.setFactory(engine::classId("MAEntity"), &MAEntity::create);
    registry.setFactory(engine::classId("MACorporal"), &MACorporal::create);
    registry.setFactory(engine::classId("MADummyObj"), &MADummyObj::create);
}

} // namespace ma::game
