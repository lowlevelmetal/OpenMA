// Unit G13's registration (named in G13.regunit): the factories of the road
// pieces and their groups, the AI behaviours, events and groups, and the
// waypoints and their groups. The class registrations themselves (MA
// 0x002356d0 StaticInit_Register_MARoad, 0x00235710 _MARoadGroup, 0x002357d0
// _MAFollow, 0x002357f0 _MADefend, 0x00235810 _MAAttack, 0x00235830
// _MAPatrol, 0x00235850 _MAEvent, 0x00235870 _MABehavior, 0x00235890
// _MAAIGroup, 0x00236350 _MAWaypoint, 0x00236370 _MAWaypointGroup:
// EntityType::RegisterThunk(info), then the class id global) are the
// registry's, in their slots (175, 177, 183-189, 275, 276).
#include "engine/bootstrap/Registry.h"
#include "game/ai/MAAIGroup.h"
#include "game/ai/MAAttack.h"
#include "game/ai/MABehavior.h"
#include "game/ai/MADefend.h"
#include "game/ai/MAEvent.h"
#include "game/ai/MAFollow.h"
#include "game/ai/MAPatrol.h"
#include "game/ai/MAWaypoint.h"
#include "game/ai/MAWaypointGroup.h"
#include "game/world/roads/MARoad.h"
#include "game/world/roads/MARoadGroup.h"

namespace ma::game {

void registerG13(engine::Registry& registry) {
    using engine::classId;
    registry.setFactory(classId("MARoad"), &MARoad::create);
    registry.setFactory(classId("MARoadGroup"), &MARoadGroup::create);
    registry.setFactory(classId("MAFollow"), &MAFollow::create);
    registry.setFactory(classId("MADefend"), &MADefend::create);
    registry.setFactory(classId("MAAttack"), &MAAttack::create);
    registry.setFactory(classId("MAPatrol"), &MAPatrol::create);
    registry.setFactory(classId("MAEvent"), &MAEvent::create);
    registry.setFactory(classId("MABehavior"), &MABehavior::create);
    registry.setFactory(classId("MAAIGroup"), &MAAIGroup::create);
    registry.setFactory(classId("MAWaypoint"), &MAWaypoint::create);
    registry.setFactory(classId("MAWaypointGroup"), &MAWaypointGroup::create);
}

} // namespace ma::game
