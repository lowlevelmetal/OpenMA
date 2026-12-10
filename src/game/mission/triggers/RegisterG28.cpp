// Unit G28's registration (named in G28.regunit): the factories of the nine
// trigger classes. The class registrations themselves (MA 0x002354d0
// StaticInit_Register_MATriggerTimer, 0x00236250 _MATriggerStatCompare,
// 0x00236270 _MATriggerNationRadius, 0x00236290 _MATriggerGameTime,
// 0x002362b0 _MATriggerHeight, 0x002362d0 _MATriggerDestroyed, 0x002362f0
// _MATriggerRadius, 0x00236310 _MATriggerPoint, 0x00236330 _MATrigger:
// EntityType::RegisterThunk(info), then the class id global) are the
// registry's, in their slots (159, 267-274).
#include "engine/bootstrap/Registry.h"
#include "game/mission/triggers/MATrigger.h"
#include "game/mission/triggers/MATriggerDestroyed.h"
#include "game/mission/triggers/MATriggerGameTime.h"
#include "game/mission/triggers/MATriggerHeight.h"
#include "game/mission/triggers/MATriggerNationRadius.h"
#include "game/mission/triggers/MATriggerPoint.h"
#include "game/mission/triggers/MATriggerRadius.h"
#include "game/mission/triggers/MATriggerStatCompare.h"
#include "game/mission/triggers/MATriggerTimer.h"

namespace ma::game {

void registerG28(engine::Registry& registry) {
    using engine::classId;
    registry.setFactory(classId("MATriggerTimer"), &MATriggerTimer::create);
    registry.setFactory(classId("MATriggerStatCompare"), &MATriggerStatCompare::create);
    registry.setFactory(classId("MATriggerNationRadius"), &MATriggerNationRadius::create);
    registry.setFactory(classId("MATriggerGameTime"), &MATriggerGameTime::create);
    registry.setFactory(classId("MATriggerHeight"), &MATriggerHeight::create);
    registry.setFactory(classId("MATriggerDestroyed"), &MATriggerDestroyed::create);
    registry.setFactory(classId("MATriggerRadius"), &MATriggerRadius::create);
    registry.setFactory(classId("MATriggerPoint"), &MATriggerPoint::create);
    registry.setFactory(classId("MATrigger"), &MATrigger::create);
}

} // namespace ma::game
