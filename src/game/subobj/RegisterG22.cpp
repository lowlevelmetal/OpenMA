// Unit G22's registration (named in G22.regunit): the factories of the
// sub-object modifier base, the effect modifier, the four respond classes and
// the model replacement. The class registrations themselves (MA 0x00235730
// StaticInit_Register_MAModSubObjectEffect, 0x00235770 _MAModSubObject,
// 0x00235b70 _MASubObjRespondEffect, 0x00235b90 _MASubObjRespondSound,
// 0x00235bb0 _MASubObjRespondRotate, 0x00235bd0 _MASubObjRespondTranslate,
// 0x00235f90 _MAModModelReplace: EntityType::RegisterThunk(info), then the
// class id global) are the registry's, in their slots (178, 180, 212-215,
// 245).
#include "engine/bootstrap/Registry.h"
#include "game/subobj/MAModModelReplace.h"
#include "game/subobj/MAModSubObject.h"
#include "game/subobj/MAModSubObjectEffect.h"
#include "game/subobj/MASubObjRespondEffect.h"
#include "game/subobj/MASubObjRespondRotate.h"
#include "game/subobj/MASubObjRespondSound.h"
#include "game/subobj/MASubObjRespondTranslate.h"

namespace ma::game {

void registerG22(engine::Registry& registry) {
    using engine::classId;
    registry.setFactory(classId("MAModSubObjectEffect"), &MAModSubObjectEffect::create);
    registry.setFactory(classId("MAModSubObject"), &MAModSubObject::create);
    registry.setFactory(classId("MASubObjRespondEffect"), &MASubObjRespondEffect::create);
    registry.setFactory(classId("MASubObjRespondSound"), &MASubObjRespondSound::create);
    registry.setFactory(classId("MASubObjRespondRotate"), &MASubObjRespondRotate::create);
    registry.setFactory(classId("MASubObjRespondTranslate"), &MASubObjRespondTranslate::create);
    registry.setFactory(classId("MAModModelReplace"), &MAModModelReplace::create);
}

} // namespace ma::game
