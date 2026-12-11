// Unit G34's pending stubs (game/gui/G34Pending.h). Field reads cite the
// constructor of the class that owns the field.
#include "game/gui/G34Pending.h"

#include "core/Pending.h"
#include "engine/bootstrap/Registry.h"
#include "game/gui/MAComponent.h"
#include "game/gui/MAComponentDebugText.h"
#include "game/gui/MAComponentMaskedImage.h"
#include "game/gui/MAComponentMovie.h"
#include "game/gui/MAComponentSprite.h"

namespace ma::game::pendingG34 {

// --- G41 ----------------------------------------------------------------------------------------

std::uint32_t ActivePortMask() {
    MA_PENDING(0x001a9ff0, "the active port mask 0x34e19c");
    return 0;
}

// --- G37 ----------------------------------------------------------------------------------------

std::unique_ptr<engine::RuntimeObj> MAComponentCompass_Create() {
    MA_PENDING(0x000be5f0, "MAComponentCompass::Create");
    return MAComponent::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentDamage_Create() {
    MA_PENDING(0x000c2ff0, "MAComponentDamage::Create");
    return MAComponent::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentDirecticator_Create() {
    MA_PENDING(0x000bcf90, "MAComponentDirecticator::Create");
    return MAComponent::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentHUDArrow_Create() {
    MA_PENDING(0x000c2700, "MAComponentHUDArrow::Create");
    return MAComponent::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentLink_Create() {
    MA_PENDING(0x000c34b0, "MAComponentLink::Create");
    return MAComponent::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentRadar_Create() {
    MA_PENDING(0x000bfe60, "MAComponentRadar::Create");
    return MAComponent::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentStatText_Create() {
    MA_PENDING(0x000b5ec0, "MAComponentStatText::Create");
    return MAComponent::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentTargetingModeIndicator_Create() {
    MA_PENDING(0x000b4a20, "MAComponentTargetingModeIndicator::Create");
    return MAComponent::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentWep_Create() {
    MA_PENDING(0x000b41d0, "MAComponentWep::Create");
    return MAComponent::create();
}

void registerPendingComponentClasses(engine::Registry& registry) {
    registry.setFactory(engine::classId("MAComponentCompass"), &MAComponentCompass_Create);
    registry.setFactory(engine::classId("MAComponentDamage"), &MAComponentDamage_Create);
    registry.setFactory(engine::classId("MAComponentDirecticator"), &MAComponentDirecticator_Create);
    registry.setFactory(engine::classId("MAComponentHUDArrow"), &MAComponentHUDArrow_Create);
    registry.setFactory(engine::classId("MAComponentLink"), &MAComponentLink_Create);
    registry.setFactory(engine::classId("MAComponentRadar"), &MAComponentRadar_Create);
    registry.setFactory(engine::classId("MAComponentStatText"), &MAComponentStatText_Create);
    registry.setFactory(engine::classId("MAComponentTargetingModeIndicator"),
                        &MAComponentTargetingModeIndicator_Create);
    registry.setFactory(engine::classId("MAComponentWep"), &MAComponentWep_Create);
}

} // namespace ma::game::pendingG34
