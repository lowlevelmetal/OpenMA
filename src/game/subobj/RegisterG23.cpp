// Unit G23's registration (named in G23.regunit): the factories of the ten
// sub-object modifiers of the unit. The class registrations themselves (MA
// 0x00235bf0 StaticInit_Register_MAModSubObjectShield, 0x00235c10
// _MAModSubObjectUVAnimate, 0x00235c30 _MAModSubObjectDecalStamp, 0x00235c50
// _MAModSubObjectMoveFX, 0x00235c70 _MAModSubObjectCamShake, 0x00235c90
// _MAModSubObjectSpawn, 0x00235cb0 _MAModSubObjectMoeEFX, 0x00235cd0
// _MAModSubObjRotSnap, 0x00235cf0 _MAModSubObjectLensFilter, 0x00235d10
// _MAModSubObjectShow: EntityType::RegisterThunk(info), then the class id
// global) are the registry's, in their slots (216-225).
#include "engine/bootstrap/Registry.h"
#include "game/subobj/MAModSubObjRotSnap.h"
#include "game/subobj/MAModSubObjectCamShake.h"
#include "game/subobj/MAModSubObjectDecalStamp.h"
#include "game/subobj/MAModSubObjectLensFilter.h"
#include "game/subobj/MAModSubObjectMoeEFX.h"
#include "game/subobj/MAModSubObjectMoveFX.h"
#include "game/subobj/MAModSubObjectShield.h"
#include "game/subobj/MAModSubObjectShow.h"
#include "game/subobj/MAModSubObjectSpawn.h"
#include "game/subobj/MAModSubObjectUVAnimate.h"

namespace ma::game {

void registerG23(engine::Registry& registry) {
    using engine::classId;
    registry.setFactory(classId("MAModSubObjectShield"), &MAModSubObjectShield::create);
    registry.setFactory(classId("MAModSubObjectUVAnimate"), &MAModSubObjectUVAnimate::create);
    registry.setFactory(classId("MAModSubObjectDecalStamp"), &MAModSubObjectDecalStamp::create);
    registry.setFactory(classId("MAModSubObjectMoveFX"), &MAModSubObjectMoveFX::create);
    registry.setFactory(classId("MAModSubObjectCamShake"), &MAModSubObjectCamShake::create);
    registry.setFactory(classId("MAModSubObjectSpawn"), &MAModSubObjectSpawn::create);
    registry.setFactory(classId("MAModSubObjectMoeEFX"), &MAModSubObjectMoeEFX::create);
    registry.setFactory(classId("MAModSubObjRotSnap"), &MAModSubObjRotSnap::create);
    registry.setFactory(classId("MAModSubObjectLensFilter"), &MAModSubObjectLensFilter::create);
    registry.setFactory(classId("MAModSubObjectShow"), &MAModSubObjectShow::create);
}

} // namespace ma::game
