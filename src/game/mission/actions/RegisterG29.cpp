// Unit G29's registration (named in G29.regunit): the factories of MAAction
// and its 19 action classes. The class registrations themselves (MA
// 0x00235510 StaticInit_Register_MAActionNationWin, 0x00235fb0
// _MAActionSwitchModel, 0x00235fd0 _MAActionBroadcast, 0x00235ff0
// _MAActionStatInc, 0x00236010 _MAActionDropShip, 0x00236030
// _MAActionNation, 0x00236050 _MAActionPopupMenu, 0x00236070
// _MAActionMissionVariableSet, 0x00236090 _MAActionRemoveEntity, 0x002360b0
// _MAActionMoeEFX, 0x002360d0 _MAActionCamera, 0x002360f0 _MAActionAI,
// 0x00236110 _MAActionResponse, 0x00236130 _MAActionGameCondition,
// 0x00236150 _MAActionLights, 0x00236170 _MAActionSound, 0x002361b0
// _MAActionMovie, 0x002361d0 _MAActionNewZone, 0x002361f0
// _MAActionAttribute, 0x00236210 _MAAction: EntityType::RegisterThunk(info),
// then the class id global) are the registry's, in their slots (161,
// 246-260, 262-265).
#include "engine/bootstrap/Registry.h"
#include "game/mission/actions/MAAction.h"
#include "game/mission/actions/MAActionAI.h"
#include "game/mission/actions/MAActionAttribute.h"
#include "game/mission/actions/MAActionBroadcast.h"
#include "game/mission/actions/MAActionCamera.h"
#include "game/mission/actions/MAActionDropShip.h"
#include "game/mission/actions/MAActionGameCondition.h"
#include "game/mission/actions/MAActionLights.h"
#include "game/mission/actions/MAActionMissionVariableSet.h"
#include "game/mission/actions/MAActionMoeEFX.h"
#include "game/mission/actions/MAActionMovie.h"
#include "game/mission/actions/MAActionNation.h"
#include "game/mission/actions/MAActionNationWin.h"
#include "game/mission/actions/MAActionNewZone.h"
#include "game/mission/actions/MAActionPopupMenu.h"
#include "game/mission/actions/MAActionRemoveEntity.h"
#include "game/mission/actions/MAActionResponse.h"
#include "game/mission/actions/MAActionSound.h"
#include "game/mission/actions/MAActionStatInc.h"
#include "game/mission/actions/MAActionSwitchModel.h"

namespace ma::game {

void registerG29(engine::Registry& registry) {
    using engine::classId;
    registry.setFactory(classId("MAActionNationWin"), &MAActionNationWin::create);
    registry.setFactory(classId("MAActionSwitchModel"), &MAActionSwitchModel::create);
    registry.setFactory(classId("MAActionBroadcast"), &MAActionBroadcast::create);
    registry.setFactory(classId("MAActionStatInc"), &MAActionStatInc::create);
    registry.setFactory(classId("MAActionDropShip"), &MAActionDropShip::create);
    registry.setFactory(classId("MAActionNation"), &MAActionNation::create);
    registry.setFactory(classId("MAActionPopupMenu"), &MAActionPopupMenu::create);
    registry.setFactory(classId("MAActionMissionVariableSet"), &MAActionMissionVariableSet::create);
    registry.setFactory(classId("MAActionRemoveEntity"), &MAActionRemoveEntity::create);
    registry.setFactory(classId("MAActionMoeEFX"), &MAActionMoeEFX::create);
    registry.setFactory(classId("MAActionCamera"), &MAActionCamera::create);
    registry.setFactory(classId("MAActionAI"), &MAActionAI::create);
    registry.setFactory(classId("MAActionResponse"), &MAActionResponse::create);
    registry.setFactory(classId("MAActionGameCondition"), &MAActionGameCondition::create);
    registry.setFactory(classId("MAActionLights"), &MAActionLights::create);
    registry.setFactory(classId("MAActionSound"), &MAActionSound::create);
    registry.setFactory(classId("MAActionMovie"), &MAActionMovie::create);
    registry.setFactory(classId("MAActionNewZone"), &MAActionNewZone::create);
    registry.setFactory(classId("MAActionAttribute"), &MAActionAttribute::create);
    registry.setFactory(classId("MAAction"), &MAAction::create);
}

} // namespace ma::game
