// Unit G18's registration (named in G18.regunit): the factories of the
// environment and the environment transition. The class registrations
// themselves (MA 0x00235340 StaticInit_Register_MAEnvironment, 0x00235a30
// StaticInit_Register_MAEnvState: EntityType::RegisterThunk(info), then the
// class id global 0x00387d08 / 0x00388e38) are the registry's, in their slots
// (147, 202).
#include "engine/bootstrap/Registry.h"
#include "game/world/environment/MAEnvState.h"
#include "game/world/environment/MAEnvironment.h"

namespace ma::game {

void registerG18(engine::Registry& registry) {
    registry.setFactory(engine::classId("MAEnvironment"), &MAEnvironment::create);
    registry.setFactory(engine::classId("MAEnvState"), &MAEnvState::create);
}

} // namespace ma::game
