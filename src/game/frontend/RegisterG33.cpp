// Unit G33's registration (named in G33.regunit): the factories of its
// RuntimeClass screens. The class registrations themselves (the
// StaticInit_Register_* stubs: RuntimeClass::Register of the descriptor with
// its id global) are the registry's, in their slots.
//
// It also gives the unit's process state its value at a process's start:
// the profiles, their names, the campaign's and the screens' globals are
// zero-initialised (or statically initialised) data in the original, which
// a relaunch starts again with (the save games on U: and the utility
// drive's files outlive it).
#include "engine/bootstrap/Registry.h"
#include "game/frontend/MACampaignManager.h"
#include "game/frontend/MACampaignMovie.h"
#include "game/frontend/MAGenericLoadingScreen.h"
#include "game/frontend/MAMenuConfirm.h"
#include "game/frontend/MAMenuCredits.h"
#include "game/frontend/MAMenuOptions.h"
#include "game/frontend/MAMenuPause.h"
#include "game/frontend/MAMenuSelect.h"
#include "game/frontend/MAMenuSettings.h"
#include "game/frontend/MAPlayerProfileSelect.h"
#include "game/frontend/MAPlayerSetup.h"
#include "game/frontend/OpenMAMenus.h"
#include "game/frontend/PlayerProfile.h"

namespace ma::game {

void resetG33ProcessState() {
    profiles::reset();
    campaign::reset();
    MACampaignMovie::setMovieFile("");
    MAPlayerProfileCampaignSelect::resetProcessState();
    MAPlayerProfileSelect::resetProcessState();
    MAMenuObjectives::resetProcessState();
    MAMenuMechStats::resetProcessState();
    MAMenuCredits::setCarryFraction(true); // 0x0034b18c's static value
}

void registerG33(engine::Registry& registry) {
    resetG33ProcessState();
    // OpenMA: its own option screens in the Options and pause menus (not in the original's registry).
    openma_menus::registerScreens();
    // MA 0x002347a0 StaticInit_Register_MACampaignManager (descriptor 0x34aec0, id 0x003839e8)
    registry.setFactory(MACampaignManager::staticClassId(), &MACampaignManager::create);
    // MA 0x002348e0 StaticInit_Register_MAPlayerProfileCampaignSelect (0x34b0cc, 0x00383b80)
    registry.setFactory(MAPlayerProfileCampaignSelect::staticClassId(),
                        &MAPlayerProfileCampaignSelect::create);
    // MA 0x00234920 StaticInit_Register_MAMenuMechStats (0x34b0fc, 0x00383d98)
    registry.setFactory(MAMenuMechStats::staticClassId(), &MAMenuMechStats::create);
    // MA 0x00234940 StaticInit_Register_MAMenuConfirmRestart (0x34b114, 0x00383ea4)
    registry.setFactory(MAMenuConfirmRestart::staticClassId(), &MAMenuConfirmRestart::create);
    // MA 0x00234960 StaticInit_Register_MAMenuConfirmQuit (0x34b12c, 0x00383eac)
    registry.setFactory(MAMenuConfirmQuit::staticClassId(), &MAMenuConfirmQuit::create);
    // MA 0x00234980 StaticInit_Register_MAMenuInGameControllerOptions (0x34b144, 0x00383eb4)
    registry.setFactory(MAMenuInGameControllerOptions::staticClassId(),
                        &MAMenuInGameControllerOptions::create);
    // MA 0x002349a0 StaticInit_Register_MAMenuInGameVolume (0x34b15c, 0x00383ebc)
    registry.setFactory(MAMenuInGameVolume::staticClassId(), &MAMenuInGameVolume::create);
    // MA 0x002349c0 StaticInit_Register_MAMenuCredits (0x34b174, 0x00383ec4)
    registry.setFactory(MAMenuCredits::staticClassId(), &MAMenuCredits::create);
    // MA 0x002349e0 StaticInit_Register_MACampaignMovie (0x34b190, 0x00383ed0)
    registry.setFactory(MACampaignMovie::staticClassId(), &MACampaignMovie::create);
    // MA 0x00234a00 StaticInit_Register_MAPlayerSetupEdit (0x34b1ac, 0x00383fe0)
    registry.setFactory(MAPlayerSetupEdit::staticClassId(), &MAPlayerSetupEdit::create);
    // MA 0x00234a20 StaticInit_Register_MAPlayerDifficultySelect (0x34b1c4, 0x00383fe8)
    registry.setFactory(MAPlayerDifficultySelect::staticClassId(), &MAPlayerDifficultySelect::create);
    // MA 0x00234a40 StaticInit_Register_MAKeyboardNameEntry (0x34b600, 0x00383ff0)
    registry.setFactory(MAKeyboardNameEntry::staticClassId(), &MAKeyboardNameEntry::create);
    // MA 0x00234a60 StaticInit_Register_MAPlayerProfileSelect (0x34b638, 0x003840fc)
    registry.setFactory(MAPlayerProfileSelect::staticClassId(), &MAPlayerProfileSelect::create);
    // MA 0x00234a80 StaticInit_Register_MACampaignMenuMain (0x34b654, 0x00384104)
    registry.setFactory(MACampaignMenuMain::staticClassId(), &MACampaignMenuMain::create);
    // MA 0x00234bc0 StaticInit_Register_MAMenuPause (0x34b800, 0x003841a0)
    registry.setFactory(MAMenuPause::staticClassId(), &MAMenuPause::create);
    // MA 0x00234be0 StaticInit_Register_MAMenuObjectives (0x34b818, 0x003841ac)
    registry.setFactory(MAMenuObjectives::staticClassId(), &MAMenuObjectives::create);
    // MA 0x00234c00 StaticInit_Register_MAGenericLoadingScreen (0x34b830, 0x003841b8)
    registry.setFactory(MAGenericLoadingScreen::staticClassId(), &MAGenericLoadingScreen::create);
    // MA 0x00234c40 StaticInit_Register_MAMenuConfirmMechSelection (0x34b860, 0x003841c8)
    registry.setFactory(MAMenuConfirmMechSelection::staticClassId(), &MAMenuConfirmMechSelection::create);
    // MA 0x00234c60 StaticInit_Register_MAMenuVolume (0x34b878, 0x003841d0)
    registry.setFactory(MAMenuVolume::staticClassId(), &MAMenuVolume::create);
    // MA 0x00234c80 StaticInit_Register_MAMenuControllerConfig (0x34b890, 0x003841d8)
    registry.setFactory(MAMenuControllerConfig::staticClassId(), &MAMenuControllerConfig::create);
    // MA 0x00234ca0 StaticInit_Register_MAMenuControllerOptions (0x34b8a8, 0x003841e0)
    registry.setFactory(MAMenuControllerOptions::staticClassId(), &MAMenuControllerOptions::create);
    // MA 0x00234cc0 StaticInit_Register_MAMenuOptions (0x34b8c0, 0x003841e8)
    registry.setFactory(MAMenuOptions::staticClassId(), &MAMenuOptions::create);
    // MA 0x00234ce0 StaticInit_Register_MAMenuMechSelect (0x34b8d8, 0x003841f0)
    registry.setFactory(MAMenuMechSelect::staticClassId(), &MAMenuMechSelect::create);
    // MA 0x00234d00 StaticInit_Register_MAMenuNewMission (0x34b8f0, 0x003841f8)
    registry.setFactory(MAMenuNewMission::staticClassId(), &MAMenuNewMission::create);
}

} // namespace ma::game
