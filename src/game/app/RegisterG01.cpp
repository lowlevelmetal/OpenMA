// Unit G01's registration (named in G01.regunit): the debug options menu's
// two classes and the App's static initialisers.
#include "engine/bootstrap/Registry.h"
#include "game/app/App.h"
#include "game/app/AppSingletons.h"
#include "game/app/DebugOpt.h"

namespace ma::game {

void registerG01(engine::Registry& registry) {
    // MA 0x00234130 StaticInit_Register_DebugOptMenu (slot 1): RuntimeClass::Register
    // of the descriptor 0x33cea0 (factory MA 0x000110f0), id to 0x00351284.
    registry.setFactory(DebugOptMenu::staticClassId(), &DebugOptMenu::create);
    // MA 0x00234150 StaticInit_Register_DebugOptOption (slot 2): the descriptor
    // 0x33ceb8 (factory MA 0x00011130), id to 0x00351280.
    registry.setFactory(DebugOptOption::staticClassId(), &DebugOptOption::create);
    // MA 0x00234170 StaticInit_App (slot 3): App::App on 0x00351298.
    registry.addStaticInitialiser(3, 0x00234170, "App", &App::constructInstance);
    // MA 0x00234190 StaticInit_Object_352434 (slot 4): MA 0x00011260 on the
    // controller picture 0x00352434.
    registry.addStaticInitialiser(4, 0x00234190, "controller picture", &ControllerPicture::construct);
    // MA 0x002341d0 StaticInit_Object_35246c (slot 6) with MA 0x00013dd0: the
    // -loadorder logger's map (a 100-bucket hash_map, through the STLport
    // constructor MA 0x00013d50), which only the logger MA 0x00013c20 uses;
    // OpenMA has no logger (AppSession.cpp), so nothing is constructed.
    // MA 0x002356f0 StaticInit_Object_388c20 (slot 176) with MA 0x00120240:
    // RoadDef::GetCached's cache (MA 0x00120270, unit G13), a 100-bucket
    // hash_map through MA 0x0011e200; G13's own object, constructed empty
    // with its owner.
}

} // namespace ma::game
