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

// --- G21 ----------------------------------------------------------------------------------------

engine::mgTexture* PowerupIcons_Texture(std::int32_t /*index*/) {
    MA_PENDING(0x000cf000, "powerup HUD icon texture");
    return nullptr;
}

// --- G05 / G08 ------------------------------------------------------------------------------------

MechArmor* MAMech_Armor(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x1e4 (the armour)");
    return nullptr;
}

float MAMech_Float50c(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x50c (the jump jets' charge)");
    return 0.0f;
}

float MAMech_Float514(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x514 (the jump jets' capacity)");
    return 0.0f;
}

float MAMech_Float590(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x590 (heat)");
    return 0.0f;
}

float MAMech_Float598(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x598 (heat)");
    return 0.0f;
}

std::int32_t MAWeaponLoadout_CurrentAmmo(MoeEntity* /*loadout*/, std::int32_t /*type*/) {
    MA_PENDING(0x000c5c90, "MAWeaponLoadout current ammunition");
    return 0;
}

std::int32_t MAWeaponLoadout_MaxAmmo(MoeEntity* /*loadout*/, std::int32_t /*type*/) {
    MA_PENDING(0x000c5d30, "MAWeaponLoadout maximum ammunition");
    return 0;
}

// --- G35 / G36 / G37 ------------------------------------------------------------------------------

std::unique_ptr<engine::RuntimeObj> MAComponentCheck_Create() {
    MA_PENDING(0x000acc60, "MAComponentCheck::Create");
    return MAComponentDebugText::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentCycle_Create() {
    MA_PENDING(0x000b9fc0, "MAComponentCycle::Create");
    return MAComponent::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentCycleArrow_Create() {
    MA_PENDING(0x000ad7e0, "MAComponentCycleArrow::Create");
    return MAComponentSprite::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentCycleMechs_Create() {
    MA_PENDING(0x000b7710, "MAComponentCycleMechs::Create");
    return MAComponent::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentCycleMission_Create() {
    MA_PENDING(0x000b7db0, "MAComponentCycleMission::Create");
    return MAComponent::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentCycleSelectionMovie_Create() {
    MA_PENDING(0x000a73d0, "MAComponentCycleSelectionMovie::Create");
    return MAComponentMovie::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentCycleSelectionSprite_Create() {
    MA_PENDING(0x000a7b90, "MAComponentCycleSelectionSprite::Create");
    return MAComponentSprite::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentCycleSelectionText_Create() {
    MA_PENDING(0x000a6e80, "MAComponentCycleSelectionText::Create");
    return MAComponentDebugText::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentList_Create() {
    MA_PENDING(0x000ac430, "MAComponentList::Create");
    return MAComponent::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentMechSelectionProfile_Create() {
    MA_PENDING(0x000b72a0, "MAComponentMechSelectionProfile::Create");
    return MAComponentSprite::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentSlider_Create() {
    MA_PENDING(0x000a8e60, "MAComponentSlider::Create");
    return MAComponentMaskedImage::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentSliderArrow_Create() {
    MA_PENDING(0x000a80c0, "MAComponentSliderArrow::Create");
    return MAComponentSprite::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponent3D_Create() {
    MA_PENDING(0x000b2d00, "MAComponent3D::Create");
    return MAComponent::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentFrameRateGraph_Create() {
    MA_PENDING(0x000b3e10, "MAComponentFrameRateGraph::Create");
    return MAComponent::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentMsnImage_Create() {
    MA_PENDING(0x000ae350, "MAComponentMsnImage::Create");
    return MAComponent::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentMsnMovie_Create() {
    MA_PENDING(0x000adf90, "MAComponentMsnMovie::Create");
    return MAComponent::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentMsnSound_Create() {
    MA_PENDING(0x000add10, "MAComponentMsnSound::Create");
    return MAComponent::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentRHUD_Create() {
    MA_PENDING(0x000b22c0, "MAComponentRHUD::Create");
    return MAComponent::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentSound_Create() {
    MA_PENDING(0x000bcaf0, "MAComponentSound::Create");
    return MAComponent::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentSpriteStat_Create() {
    MA_PENDING(0x000afa20, "MAComponentSpriteStat::Create");
    return MAComponentSprite::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentStatSwipe_Create() {
    MA_PENDING(0x000aef00, "MAComponentStatSwipe::Create");
    return MAComponentSprite::create();
}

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
    return MAComponentDebugText::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentTargetingModeIndicator_Create() {
    MA_PENDING(0x000b4a20, "MAComponentTargetingModeIndicator::Create");
    return MAComponent::create();
}

std::unique_ptr<engine::RuntimeObj> MAComponentWep_Create() {
    MA_PENDING(0x000b41d0, "MAComponentWep::Create");
    return MAComponentDebugText::create();
}

void registerPendingComponentClasses(engine::Registry& registry) {
    registry.setFactory(engine::classId("MAComponentCheck"), &MAComponentCheck_Create);
    registry.setFactory(engine::classId("MAComponentCycle"), &MAComponentCycle_Create);
    registry.setFactory(engine::classId("MAComponentCycleArrow"), &MAComponentCycleArrow_Create);
    registry.setFactory(engine::classId("MAComponentCycleMechs"), &MAComponentCycleMechs_Create);
    registry.setFactory(engine::classId("MAComponentCycleMission"), &MAComponentCycleMission_Create);
    registry.setFactory(engine::classId("MAComponentCycleSelectionMovie"),
                        &MAComponentCycleSelectionMovie_Create);
    registry.setFactory(engine::classId("MAComponentCycleSelectionSprite"),
                        &MAComponentCycleSelectionSprite_Create);
    registry.setFactory(engine::classId("MAComponentCycleSelectionText"),
                        &MAComponentCycleSelectionText_Create);
    registry.setFactory(engine::classId("MAComponentList"), &MAComponentList_Create);
    registry.setFactory(engine::classId("MAComponentMechSelectionProfile"),
                        &MAComponentMechSelectionProfile_Create);
    registry.setFactory(engine::classId("MAComponentSlider"), &MAComponentSlider_Create);
    registry.setFactory(engine::classId("MAComponentSliderArrow"), &MAComponentSliderArrow_Create);
    registry.setFactory(engine::classId("MAComponent3D"), &MAComponent3D_Create);
    registry.setFactory(engine::classId("MAComponentFrameRateGraph"), &MAComponentFrameRateGraph_Create);
    registry.setFactory(engine::classId("MAComponentMsnImage"), &MAComponentMsnImage_Create);
    registry.setFactory(engine::classId("MAComponentMsnMovie"), &MAComponentMsnMovie_Create);
    registry.setFactory(engine::classId("MAComponentMsnSound"), &MAComponentMsnSound_Create);
    registry.setFactory(engine::classId("MAComponentRHUD"), &MAComponentRHUD_Create);
    registry.setFactory(engine::classId("MAComponentSound"), &MAComponentSound_Create);
    registry.setFactory(engine::classId("MAComponentSpriteStat"), &MAComponentSpriteStat_Create);
    registry.setFactory(engine::classId("MAComponentStatSwipe"), &MAComponentStatSwipe_Create);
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
