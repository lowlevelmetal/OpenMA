// Unit B01's registration (named in B01.regunit): the static initialisers of
// the process objects in StaticObjects.h. B01 has no classes; every unit
// attaches its own classes' factories.
#include "engine/bootstrap/Registry.h"
#include "engine/bootstrap/StaticObjects.h"

namespace ma::engine {

void registerB01(Registry& registry) {
    statics::addStaticInitialisers(registry);
}

} // namespace ma::engine
