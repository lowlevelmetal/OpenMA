// Unit G12's registration (named in G12.regunit). The AI states are not
// registered classes: the brains' constructors (unit G11) build them with
// new (MoeAIState::operator new, the "Moe\AIState" heap) and add them to
// their state machines. Nothing to attach.
#include "engine/bootstrap/Registry.h"

namespace ma::game {

void registerG12(engine::Registry& /*registry*/) {}

} // namespace ma::game
