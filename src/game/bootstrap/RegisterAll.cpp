#include "game/bootstrap/RegisterAll.h"

namespace ma::game {

void registerAll(engine::Registry& registry) {
    registry.reset();
    registerUnits(registry);
    registry.runStaticInitialisers();
}

} // namespace ma::game
