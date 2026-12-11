// Unit G26's registration (named in G26.regunit): the factories of the
// physics (collapse piece), blink, orient, rotate and sound modifiers. The
// class registrations themselves (MA 0x00235ef0
// StaticInit_Register_MAModSubObjectPhysics, 0x00235f10 _MAModSubObjectBlink,
// 0x00235f30 _MAModSubObjectOrient, 0x00235f50 _MAModSubObjectRotate,
// 0x00235f70 _MAModSubObjectSound: EntityType::RegisterThunk(info), then the
// class id global) are the registry's, in their slots (240-244).
#include "engine/bootstrap/Registry.h"
#include "game/subobj/MAModSubObjectBlink.h"
#include "game/subobj/MAModSubObjectOrient.h"
#include "game/subobj/MAModSubObjectPhysics.h"
#include "game/subobj/MAModSubObjectRotate.h"
#include "game/subobj/MAModSubObjectSound.h"

namespace ma::game {

void registerG26(engine::Registry& registry) {
    using engine::classId;
    registry.setFactory(classId("MAModSubObjectPhysics"), &MAModSubObjectPhysics::create);
    registry.setFactory(classId("MAModSubObjectBlink"), &MAModSubObjectBlink::create);
    registry.setFactory(classId("MAModSubObjectOrient"), &MAModSubObjectOrient::create);
    registry.setFactory(classId("MAModSubObjectRotate"), &MAModSubObjectRotate::create);
    registry.setFactory(classId("MAModSubObjectSound"), &MAModSubObjectSound::create);
}

} // namespace ma::game
