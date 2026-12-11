// Unit G09's registration (named in G09.regunit): the factory of
// MAProjectile. The class registration itself (MA 0x00235910
// StaticInit_Register_MAProjectile: EntityType::RegisterThunk(info
// 0x0034ca78), then the class id global 0x00388db8) is the registry's, in its
// slot (193). The decals, the decal manager and BlastDamage are not
// registered classes.
#include "engine/bootstrap/Registry.h"
#include "game/weapons/MAProjectile.h"

namespace ma::game {

void registerG09(engine::Registry& registry) {
    registry.setFactory(engine::classId("MAProjectile"), &MAProjectile::create);
}

} // namespace ma::game
