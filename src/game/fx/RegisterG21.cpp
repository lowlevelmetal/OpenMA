// Unit G21's registration (named in G21.regunit): the factories of the effect
// entities (MAEffect, MAEffectCluster, MAEffectShield, MARubble), the wrecks
// (MACorporalDestroyed) and the pickups (MAPowerUp, MAPowerupDrop,
// MACrateGenerator), and the static initialisers of the power-ups' HUD icon
// table (MA 0x002352c0 StaticInit_Object_387c40, slot 143), the active
// power-ups' deque (MA 0x002352e0 StaticInit_Object_387c4c, slot 144) and the
// wrecks' deque (MA 0x00236490 StaticInit_Object_389290, slot 285). The class
// registrations themselves (MA 0x002352a0 StaticInit_Register_MAPowerUp,
// 0x002357b0 _MAEffectCluster, 0x00235950 _MARubble, 0x00235970
// _MAEffectShield, 0x00235990 _MAEffect, 0x00236410 _MACrateGenerator,
// 0x00236470 _MACorporalDestroyed, 0x00236630 _MAPowerupDrop:
// EntityType::RegisterThunk(info), then the class id global) are the
// registry's, in their slots (142, 182, 195, 196, 197, 281, 284, 298).
#include "engine/bootstrap/Registry.h"
#include "game/fx/MACorporalDestroyed.h"
#include "game/fx/MAEffect.h"
#include "game/fx/MAEffectCluster.h"
#include "game/fx/MAEffectShield.h"
#include "game/fx/MARubble.h"
#include "game/pickups/MACrateGenerator.h"
#include "game/pickups/MAPowerUp.h"
#include "game/pickups/MAPowerupDrop.h"

namespace ma::game {

void registerG21(engine::Registry& registry) {
    using engine::classId;
    registry.setFactory(classId("MAPowerUp"), &MAPowerUp::create);
    registry.setFactory(classId("MAEffectCluster"), &MAEffectCluster::create);
    registry.setFactory(classId("MARubble"), &MARubble::create);
    registry.setFactory(classId("MAEffectShield"), &MAEffectShield::create);
    registry.setFactory(classId("MAEffect"), &MAEffect::create);
    registry.setFactory(classId("MACrateGenerator"), &MACrateGenerator::create);
    registry.setFactory(classId("MACorporalDestroyed"), &MACorporalDestroyed::create);
    registry.setFactory(classId("MAPowerupDrop"), &MAPowerupDrop::create);
    registry.addStaticInitialiser(143, 0x002352c0, "power-up HUD icons", &MAPowerUp::constructHudIcons);
    registry.addStaticInitialiser(144, 0x002352e0, "active power-ups", &MAPowerUp::constructActive);
    registry.addStaticInitialiser(285, 0x00236490, "wrecks", &MACorporalDestroyed::constructWrecks);
}

} // namespace ma::game
