// Unit G34's registration (named in G34.regunit): the factories of its ten
// RuntimeClass component classes. The class registrations themselves (the
// StaticInit_Register_* stubs: RuntimeClass::Register of the descriptor,
// then the class id global) are the registry's, in their slots.
#include "engine/bootstrap/Registry.h"
#include "game/gui/G34Pending.h"
#include "game/gui/MAComponent.h"
#include "game/gui/MAComponentColorOverlay.h"
#include "game/gui/MAComponentConditionalImage.h"
#include "game/gui/MAComponentDebugText.h"
#include "game/gui/MAComponentHealth.h"
#include "game/gui/MAComponentImage.h"
#include "game/gui/MAComponentMaskedImage.h"
#include "game/gui/MAComponentMovie.h"
#include "game/gui/MAComponentPowerupIcon.h"
#include "game/gui/MAComponentSprite.h"

namespace ma::game {

void registerG34(engine::Registry& registry) {
    // MA 0x00234780 StaticInit_Register_MAComponentMovie (descriptor 0x34aea0, id 0x00383920)
    registry.setFactory(MAComponentMovie::staticClassId(), &MAComponentMovie::create);
    // MA 0x002347c0 StaticInit_Register_MAComponentHealth (0x34aedc, 0x00383a78)
    registry.setFactory(MAComponentHealth::staticClassId(), &MAComponentHealth::create);
    // MA 0x002347e0 StaticInit_Register_MAComponentDebugText (0x34aef4, 0x00383a80)
    registry.setFactory(MAComponentDebugText::staticClassId(), &MAComponentDebugText::create);
    // MA 0x00234800 StaticInit_Register_MAComponentImage (0x34af0c, 0x00383a88)
    registry.setFactory(MAComponentImage::staticClassId(), &MAComponentImage::create);
    // MA 0x00234d20 StaticInit_Register_MAComponentPowerupIcon (0x34b908, 0x00384200)
    registry.setFactory(MAComponentPowerupIcon::staticClassId(), &MAComponentPowerupIcon::create);
    // MA 0x00234d40 StaticInit_Register_MAComponentColorOverlay (0x34b920, 0x00384208)
    registry.setFactory(MAComponentColorOverlay::staticClassId(), &MAComponentColorOverlay::create);
    // MA 0x00234d60 StaticInit_Register_MAComponentConditionalImage (0x34b938, 0x00384210)
    registry.setFactory(MAComponentConditionalImage::staticClassId(), &MAComponentConditionalImage::create);
    // MA 0x00234f20 StaticInit_Register_MAComponentSprite (0x34ba88, 0x0038459c)
    registry.setFactory(MAComponentSprite::staticClassId(), &MAComponentSprite::create);
    // MA 0x002351a0 StaticInit_Register_MAComponent (0x34bca0, 0x00384958)
    registry.setFactory(MAComponent::staticClassId(), &MAComponent::create);
    // MA 0x002351c0 StaticInit_Register_MAComponentMaskedImage (0x34bcb8, 0x00384960)
    registry.setFactory(MAComponentMaskedImage::staticClassId(), &MAComponentMaskedImage::create);
    // The component classes of units G36 and G37 as their nearest ancestor here
    // until those units land (PLAN 4.7).
    pendingG34::registerPendingComponentClasses(registry);
}

} // namespace ma::game
