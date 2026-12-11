// Unit G08's registration (named in G08.regunit): the factories of the
// weapon loadout and the barrel. The class registrations themselves (MA
// 0x002351e0 StaticInit_Register_MAWeaponLoadout, 0x00235550
// StaticInit_Register_MABarrel: EntityType::RegisterThunk(info), then the
// class id global) are the registry's, in their slots (136, 163).
#include "engine/bootstrap/Registry.h"
#include "game/weapons/MABarrel.h"
#include "game/weapons/MAWeaponLoadout.h"

namespace ma::game {

void registerG08(engine::Registry& registry) {
    registry.setFactory(engine::classId("MAWeaponLoadout"), &MAWeaponLoadout::create);
    registry.setFactory(engine::classId("MABarrel"), &MABarrel::create);
}

} // namespace ma::game
