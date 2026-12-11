// Unit G10's registration (named in G10.regunit): the factories of the unit
// classes. The class registrations themselves (MA 0x00235570
// StaticInit_Register_MAPerson, 0x00235590 StaticInit_Register_MAFlyer,
// 0x00235a50 StaticInit_Register_MAElemental, 0x00235a70
// StaticInit_Register_MATurret, 0x00235a90 StaticInit_Register_MATank,
// 0x00235ab0 StaticInit_Register_MAVehicle: EntityType::RegisterThunk of the
// class info, then the class id global) are the registry's, in their slots
// (164, 165, 203-206).
#include "engine/bootstrap/Registry.h"
#include "game/units/MAElemental.h"
#include "game/units/MAFlyer.h"
#include "game/units/MAPerson.h"
#include "game/units/MATank.h"
#include "game/units/MATurret.h"
#include "game/units/MAVehicle.h"

namespace ma::game {

void registerG10(engine::Registry& registry) {
    registry.setFactory(engine::classId("MAPerson"), &MAPerson::create);
    registry.setFactory(engine::classId("MAFlyer"), &MAFlyer::create);
    registry.setFactory(engine::classId("MAElemental"), &MAElemental::create);
    registry.setFactory(engine::classId("MATurret"), &MATurret::create);
    registry.setFactory(engine::classId("MATank"), &MATank::create);
    registry.setFactory(engine::classId("MAVehicle"), &MAVehicle::create);
}

} // namespace ma::game
