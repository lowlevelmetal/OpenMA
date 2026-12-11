// Unit G43's registration (named in G43.regunit): the factories of MAWpnGrp
// and MAWpnGrpRef. The class registrations themselves (MA 0x002355b0
// StaticInit_Register_MAWpnGrp, 0x002358f0 StaticInit_Register_MAWpnGrpRef:
// EntityType::RegisterThunk(info), then the class id global 0x00388b98,
// 0x00388dac) are the registry's, in their slots (166, 192).
#include "engine/bootstrap/Registry.h"
#include "game/weapons/MAWpnGrp.h"
#include "game/weapons/MAWpnGrpRef.h"

namespace ma::game {

void registerG43(engine::Registry& registry) {
    registry.setFactory(engine::classId("MAWpnGrp"), &MAWpnGrp::create);
    registry.setFactory(engine::classId("MAWpnGrpRef"), &MAWpnGrpRef::create);
}

} // namespace ma::game
