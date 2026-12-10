// Unit G03's registration (named in G03.regunit): the factories of MAPlayer,
// MAInput and MechAssaultSettings, and the input action names' static
// initialiser. The class registrations themselves (EntityType::
// RegisterThunk(info), then the class id global) are the registry's, in
// their slots (145, 211, 266):
//   MA 0x00235300 StaticInit_Register_MAPlayer
//   MA 0x00235b50 StaticInit_Register_MAInput
//   MA 0x00236230 StaticInit_Register_MechAssaultSettings
#include "engine/bootstrap/Registry.h"
#include "game/player/ControlMap.h"
#include "game/player/MAInput.h"
#include "game/player/MAPlayer.h"
#include "game/player/MechAssaultSettings.h"

namespace ma::game {

void registerG03(engine::Registry& registry) {
    registry.setFactory(engine::classId("MAPlayer"), &MAPlayer::create);
    registry.setFactory(engine::classId("MAInput"), &MAInput::create);
    registry.setFactory(engine::classId("MechAssaultSettings"), &MechAssaultSettings::create);
    registry.addStaticInitialiser(300, 0x00236670, "input action names", &constructInputActionNames);
}

} // namespace ma::game
