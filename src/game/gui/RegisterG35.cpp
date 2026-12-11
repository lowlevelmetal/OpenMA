// Unit G35's registration (named in G35.regunit): the factories of its twelve
// RuntimeClass component classes. The class registrations themselves (the
// StaticInit_Register_* stubs: RuntimeClass::Register of the descriptor,
// then the class id global) are the registry's, in their slots.
#include "engine/bootstrap/Registry.h"
#include "game/gui/MAComponentCheck.h"
#include "game/gui/MAComponentCycle.h"
#include "game/gui/MAComponentCycleArrow.h"
#include "game/gui/MAComponentCycleMechs.h"
#include "game/gui/MAComponentCycleSelection.h"
#include "game/gui/MAComponentList.h"
#include "game/gui/MAComponentSlider.h"

namespace ma::game {

void registerG35(engine::Registry& registry) {
    // MA 0x00234d80 StaticInit_Register_MAComponentCycleSelectionText (descriptor 0x34b950, id 0x00384218)
    registry.setFactory(MAComponentCycleSelectionText::staticClassId(),
                        &MAComponentCycleSelectionText::create);
    // MA 0x00234da0 StaticInit_Register_MAComponentCycleSelectionMovie (0x34b968, 0x00384220)
    registry.setFactory(MAComponentCycleSelectionMovie::staticClassId(),
                        &MAComponentCycleSelectionMovie::create);
    // MA 0x00234dc0 StaticInit_Register_MAComponentCycleSelectionSprite (0x34b980, 0x00384544)
    registry.setFactory(MAComponentCycleSelectionSprite::staticClassId(),
                        &MAComponentCycleSelectionSprite::create);
    // MA 0x00234de0 StaticInit_Register_MAComponentSliderArrow (0x34b998, 0x0038454c)
    registry.setFactory(MAComponentSliderArrow::staticClassId(), &MAComponentSliderArrow::create);
    // MA 0x00234e00 StaticInit_Register_MAComponentSlider (0x34b9b0, 0x00384554)
    registry.setFactory(MAComponentSlider::staticClassId(), &MAComponentSlider::create);
    // MA 0x00234e20 StaticInit_Register_MAComponentList (0x34b9c8, 0x0038455c)
    registry.setFactory(MAComponentList::staticClassId(), &MAComponentList::create);
    // MA 0x00234e40 StaticInit_Register_MAComponentCheck (0x34b9e0, 0x00384564)
    registry.setFactory(MAComponentCheck::staticClassId(), &MAComponentCheck::create);
    // MA 0x00234e60 StaticInit_Register_MAComponentCycleArrow (0x34b9f8, 0x0038456c)
    registry.setFactory(MAComponentCycleArrow::staticClassId(), &MAComponentCycleArrow::create);
    // MA 0x00235000 StaticInit_Register_MAComponentMechSelectionProfile (0x34bb30, 0x003845d4)
    registry.setFactory(MAComponentMechSelectionProfile::staticClassId(),
                        &MAComponentMechSelectionProfile::create);
    // MA 0x00235040 StaticInit_Register_MAComponentCycleMechs (0x34bb48, 0x003845dc)
    registry.setFactory(MAComponentCycleMechs::staticClassId(), &MAComponentCycleMechs::create);
    // MA 0x00235060 StaticInit_Register_MAComponentCycleMission (0x34bb60, 0x003845f0)
    registry.setFactory(MAComponentCycleMission::staticClassId(), &MAComponentCycleMission::create);
    // MA 0x00235080 StaticInit_Register_MAComponentCycle (0x34bb78, 0x003845f8)
    registry.setFactory(MAComponentCycle::staticClassId(), &MAComponentCycle::create);
}

} // namespace ma::game
