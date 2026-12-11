// Unit G42's registration (named in G42.regunit). Its classes, the AI
// states, are in neither of the original's class registries and have no
// static initialisers: the brains' constructors (unit G11) make them. So
// there is nothing to register.
#include "engine/bootstrap/Registry.h"

namespace ma::game {

void registerG42(engine::Registry& /*registry*/) {}

} // namespace ma::game
