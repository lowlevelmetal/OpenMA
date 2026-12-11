// Unit G37's registration (named in G37.regunit): the factories of its nine
// RuntimeClass component classes, the HUD's instruments. The class
// registrations themselves (the StaticInit_Register_* stubs: RuntimeClass::
// Register of the descriptor, then the class id global) are the registry's,
// in their slots.
#include "engine/bootstrap/Registry.h"
#include "game/gui/MAComponentCompass.h"
#include "game/gui/MAComponentDamage.h"
#include "game/gui/MAComponentDirecticator.h"
#include "game/gui/MAComponentHUDArrow.h"
#include "game/gui/MAComponentLink.h"
#include "game/gui/MAComponentRadar.h"
#include "game/gui/MAComponentStatText.h"
#include "game/gui/MAComponentTargetingModeIndicator.h"
#include "game/gui/MAComponentWep.h"

namespace ma::game {

void registerG37(engine::Registry& registry) {
    // MA 0x00234fa0 StaticInit_Register_MAComponentWep (descriptor 0x34bae8, id 0x003845bc)
    registry.setFactory(MAComponentWep::staticClassId(), &MAComponentWep::create);
    // MA 0x00234fc0 StaticInit_Register_MAComponentTargetingModeIndicator (0x34bb00, 0x003845c4)
    registry.setFactory(MAComponentTargetingModeIndicator::staticClassId(),
                        &MAComponentTargetingModeIndicator::create);
    // MA 0x00234fe0 StaticInit_Register_MAComponentStatText (0x34bb18, 0x003845cc)
    registry.setFactory(MAComponentStatText::staticClassId(), &MAComponentStatText::create);
    // MA 0x002350c0 StaticInit_Register_MAComponentDirecticator (0x34bbac, 0x00384918)
    registry.setFactory(MAComponentDirecticator::staticClassId(), &MAComponentDirecticator::create);
    // MA 0x002350e0 StaticInit_Register_MAComponentCompass (0x34bbc4, 0x00384920)
    registry.setFactory(MAComponentCompass::staticClassId(), &MAComponentCompass::create);
    // MA 0x00235100 StaticInit_Register_MAComponentRadar (0x34bbdc, 0x00384928)
    registry.setFactory(MAComponentRadar::staticClassId(), &MAComponentRadar::create);
    // MA 0x00235140 StaticInit_Register_MAComponentHUDArrow (0x34bbf4, 0x0038493c)
    registry.setFactory(MAComponentHUDArrow::staticClassId(), &MAComponentHUDArrow::create);
    // MA 0x00235160 StaticInit_Register_MAComponentDamage (0x34bc10, 0x00384944)
    registry.setFactory(MAComponentDamage::staticClassId(), &MAComponentDamage::create);
    // MA 0x00235180 StaticInit_Register_MAComponentLink (0x34bc88, 0x0038494c)
    registry.setFactory(MAComponentLink::staticClassId(), &MAComponentLink::create);
}

} // namespace ma::game
