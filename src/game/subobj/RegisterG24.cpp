// Unit G24's registration (named in G24.regunit): the factories of the
// elevator, diffuse, position and rotation recoil, position snap, heat sink
// and alpha falloff modifiers. The class registrations themselves (MA
// 0x00235d30 StaticInit_Register_MAModSubObjectElevator, 0x00235d50
// _MAModSubObjectDiffuse, 0x00235d70 _MAModSubObjPosRecoil, 0x00235d90
// _MAModSubObjRotRecoil, 0x00235db0 _MAModSubObjPosSnap, 0x00235dd0
// _MAModMechHeatSink, 0x00235df0 _MAModSubObjectAlphaFalloff:
// EntityType::RegisterThunk(info), then the class id global) are the
// registry's, in their slots.
#include "engine/bootstrap/Registry.h"
#include "game/subobj/MAModMechHeatSink.h"
#include "game/subobj/MAModSubObjPosRecoil.h"
#include "game/subobj/MAModSubObjPosSnap.h"
#include "game/subobj/MAModSubObjRotRecoil.h"
#include "game/subobj/MAModSubObjectAlphaFalloff.h"
#include "game/subobj/MAModSubObjectDiffuse.h"
#include "game/subobj/MAModSubObjectElevator.h"

namespace ma::game {

void registerG24(engine::Registry& registry) {
    using engine::classId;
    registry.setFactory(classId("MAModSubObjectElevator"), &MAModSubObjectElevator::create);
    registry.setFactory(classId("MAModSubObjectDiffuse"), &MAModSubObjectDiffuse::create);
    registry.setFactory(classId("MAModSubObjPosRecoil"), &MAModSubObjPosRecoil::create);
    registry.setFactory(classId("MAModSubObjRotRecoil"), &MAModSubObjRotRecoil::create);
    registry.setFactory(classId("MAModSubObjPosSnap"), &MAModSubObjPosSnap::create);
    registry.setFactory(classId("MAModMechHeatSink"), &MAModMechHeatSink::create);
    registry.setFactory(classId("MAModSubObjectAlphaFalloff"), &MAModSubObjectAlphaFalloff::create);
}

} // namespace ma::game
