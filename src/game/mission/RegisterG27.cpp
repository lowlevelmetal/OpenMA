// Unit G27's registration (named in G27.regunit): the factories of the
// mission root, the group, the objective tag, the resource zone, the start
// and level-change points, the template marker, the marker list and the art
// test marker. The class registrations themselves (MA 0x00235490
// StaticInit_Register_ArtTestEntity, 0x002354b0 _MARoot, 0x00235750
// _MAGroup, 0x00236390 _MAObjectiveType, 0x002363f0 _MAResourceUpdate,
// 0x00236450 _MALevelStart, 0x002364b0 _MALevelChange, 0x002364d0
// _MATemplate, 0x00236510 _MarkerInfo: EntityType::RegisterThunk(info), then
// the class id global) are the registry's, in their slots (157, 158, 179,
// 277, 280, 283, 286, 287, 289). Slot 155 (MA 0x00235440
// StaticInit_Array_388690, the objective records) is MissionState::get.
#include "engine/bootstrap/Registry.h"
#include "game/mission/ArtTestEntity.h"
#include "game/mission/MAGroup.h"
#include "game/mission/MALevelChange.h"
#include "game/mission/MALevelStart.h"
#include "game/mission/MAObjectiveType.h"
#include "game/mission/MAResourceUpdate.h"
#include "game/mission/MARoot.h"
#include "game/mission/MATemplate.h"
#include "game/mission/MarkerInfo.h"

namespace ma::game {

void registerG27(engine::Registry& registry) {
    using engine::classId;
    registry.setFactory(classId("ArtTestEntity"), &ArtTestEntity::create);
    registry.setFactory(classId("MARoot"), &MARoot::create);
    registry.setFactory(classId("MAGroup"), &MAGroup::create);
    registry.setFactory(classId("MAObjectiveType"), &MAObjectiveType::create);
    registry.setFactory(classId("MAResourceUpdate"), &MAResourceUpdate::create);
    registry.setFactory(classId("MALevelStart"), &MALevelStart::create);
    registry.setFactory(classId("MALevelChange"), &MALevelChange::create);
    registry.setFactory(classId("MATemplate"), &MATemplate::create);
    registry.setFactory(classId("MarkerInfo"), &MarkerInfo::create);
}

} // namespace ma::game
