// Unit G32's registration (named in G32.regunit): the factories of its seven
// RuntimeClass screens. The class registrations themselves (MA 0x002346a0
// StaticInit_Register_MASingleHUDScreen, MA 0x002346e0
// StaticInit_Register_MAMenuMain, MA 0x00234700
// StaticInit_Register_MAGoGuiDispatch, MA 0x00234720
// StaticInit_Register_MAMenuEndMission, MA 0x00234740
// StaticInit_Register_MAMenuMissionBriefing, MA 0x00234760
// StaticInit_Register_MAMenuTitle2, MA 0x00234820
// StaticInit_Register_MAMenuTitle: RuntimeClass::Register of the descriptor
// with its id global) are the registry's, in their slots.
#include "engine/bootstrap/Registry.h"
#include "game/frontend/MAGoGuiDispatch.h"
#include "game/frontend/MAMenuEndMission.h"
#include "game/frontend/MAMenuMain.h"
#include "game/frontend/MAMenuMissionBriefing.h"
#include "game/frontend/MAMenuTitle.h"
#include "game/frontend/MASingleHUDScreen.h"

namespace ma::game {

void registerG32(engine::Registry& registry) {
    registry.setFactory(MASingleHUDScreen::staticClassId(), &MASingleHUDScreen::create);         // id 0x00383858
    registry.setFactory(MAMenuMain::staticClassId(), &MAMenuMain::create);                       // id 0x00383874
    registry.setFactory(MAGoGuiDispatch::staticClassId(), &MAGoGuiDispatch::create);             // id 0x003838f0
    registry.setFactory(MAMenuEndMission::staticClassId(), &MAMenuEndMission::create);           // id 0x00383904
    registry.setFactory(MAMenuMissionBriefing::staticClassId(), &MAMenuMissionBriefing::create); // id 0x0038390c
    registry.setFactory(MAMenuTitle2::staticClassId(), &MAMenuTitle2::create);                   // id 0x00383918
    registry.setFactory(MAMenuTitle::staticClassId(), &MAMenuTitle::create);                     // id 0x00383b44
}

} // namespace ma::game
