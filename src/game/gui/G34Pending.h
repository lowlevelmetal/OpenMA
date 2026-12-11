#pragma once

// Unit G34's calls into original functions other units port and that are not
// ported yet (local/re/port/PLAN.md 4.7). Each stub is named after its target,
// logs "pending: <address> <name>" once (core/Pending.h) and returns a neutral
// value its caller copes with. The unit that ports a target replaces the
// stub's callers with the real call and deletes the stub; search for
// "MA_PENDING(0x<address>".
//
// Reads of another unit's fields cite the constructor or getter of the class
// that owns them.
//
// What the neutral values leave working: the components load, initialise,
// update, walk their forms and draw through the 2D layer, the text writer and
// the movies (unit E06), with the players, GameOptions (G03), MechArmor (G07)
// and ChatterBox (G30) called directly. Without MAMech (G05) and the weapon
// loadout (G08) the HUD bars read nothing; without the powerups (G21) the
// powerup icon has no texture; without the active port mask (G41) the
// controller monitor's network check finds no active port. Without units G35
// to G37 their component classes are made as their nearest ported ancestor.

#include <cstdint>
#include <memory>

namespace ma::engine {
class MoeEntity;
class Registry;
class RuntimeObj;
class mgTexture;
} // namespace ma::engine

namespace ma::game {

class MechArmor; // G07

namespace pendingG34 {

using engine::MoeEntity;

// --- G41: the active ports ------------------------------------------------------------------------
// The bit mask of the active controller ports (0x0034e19c, set by MA
// 0x001a9ff0). Neutral: none.
std::uint32_t ActivePortMask();

// --- G21: the powerups' HUD icons ---------------------------------------------------------------
// MA 0x000cf000 (unnamed): the texture of HUD icon `index` (the table
// 0x387c40), with a reference added (its slot 9). Neutral: none.
engine::mgTexture* PowerupIcons_Texture(std::int32_t index);

// --- G05 / G08: the vehicle's state for the HUD bars -----------------------------------------------
// MAMech fields (MA 0x000f3cd0, the class's constructor): +0x1e4 the armour
// (MechArmor, called directly), +0x50c and +0x514 the jump jets' charge and
// capacity, +0x590 and +0x598 the heat values the heat bar divides. Neutral:
// none, 0.
MechArmor* MAMech_Armor(MoeEntity& mech);
float MAMech_Float50c(MoeEntity& mech);
float MAMech_Float514(MoeEntity& mech);
float MAMech_Float590(MoeEntity& mech);
float MAMech_Float598(MoeEntity& mech);
// MA 0x000c5c90, MA 0x000c5d30 (unnamed): the weapon loadout's current and
// maximum ammunition of weapon type `type` (0 primary ... 3 defensive).
// Neutral: 0.
std::int32_t MAWeaponLoadout_CurrentAmmo(MoeEntity* loadout, std::int32_t type);
std::int32_t MAWeaponLoadout_MaxAmmo(MoeEntity* loadout, std::int32_t type);

// --- G35 / G36 / G37: the other component classes -------------------------------------------------
// The create functions (the RuntimeClass descriptors' factories) of the
// component classes units G35, G36 and G37 port. The forms (.ggf) hold them
// (the main menu's MAComponentSound, the campaign's MAComponentCycle, the
// HUD's MAComponentRadar, ...) and a form with a class the registry cannot
// make does not load (MA 0x0002c1f0). Neutral: an object of the class's
// nearest ancestor this unit ports (MAComponent, MAComponentDebugText,
// MAComponentSprite, MAComponentMaskedImage, MAComponentMovie), which loads
// the attributes they share, so the rest of the form loads and draws.
std::unique_ptr<engine::RuntimeObj> MAComponentCheck_Create();        // G35, stand-in MAComponentDebugText
std::unique_ptr<engine::RuntimeObj> MAComponentCycle_Create();        // G35, stand-in MAComponent
std::unique_ptr<engine::RuntimeObj> MAComponentCycleArrow_Create();   // G35, stand-in MAComponentSprite
std::unique_ptr<engine::RuntimeObj> MAComponentCycleMechs_Create();   // G35, stand-in MAComponent
std::unique_ptr<engine::RuntimeObj> MAComponentCycleMission_Create(); // G35, stand-in MAComponent
std::unique_ptr<engine::RuntimeObj> MAComponentCycleSelectionMovie_Create(); // G35, stand-in MAComponentMovie
std::unique_ptr<engine::RuntimeObj>
MAComponentCycleSelectionSprite_Create(); // G35, stand-in MAComponentSprite
std::unique_ptr<engine::RuntimeObj>
MAComponentCycleSelectionText_Create();                       // G35, stand-in MAComponentDebugText
std::unique_ptr<engine::RuntimeObj> MAComponentList_Create(); // G35, stand-in MAComponent
std::unique_ptr<engine::RuntimeObj>
MAComponentMechSelectionProfile_Create();                            // G35, stand-in MAComponentSprite
std::unique_ptr<engine::RuntimeObj> MAComponentSlider_Create();      // G35, stand-in MAComponentMaskedImage
std::unique_ptr<engine::RuntimeObj> MAComponentSliderArrow_Create(); // G35, stand-in MAComponentSprite
std::unique_ptr<engine::RuntimeObj> MAComponent3D_Create();          // G36, stand-in MAComponent
std::unique_ptr<engine::RuntimeObj> MAComponentFrameRateGraph_Create(); // G36, stand-in MAComponent
std::unique_ptr<engine::RuntimeObj> MAComponentMsnImage_Create();       // G36, stand-in MAComponent
std::unique_ptr<engine::RuntimeObj> MAComponentMsnMovie_Create();       // G36, stand-in MAComponent
std::unique_ptr<engine::RuntimeObj> MAComponentMsnSound_Create();       // G36, stand-in MAComponent
std::unique_ptr<engine::RuntimeObj> MAComponentRHUD_Create();           // G36, stand-in MAComponent
std::unique_ptr<engine::RuntimeObj> MAComponentSound_Create();          // G36, stand-in MAComponent
std::unique_ptr<engine::RuntimeObj> MAComponentSpriteStat_Create();     // G36, stand-in MAComponentSprite
std::unique_ptr<engine::RuntimeObj> MAComponentStatSwipe_Create();      // G36, stand-in MAComponentSprite
std::unique_ptr<engine::RuntimeObj> MAComponentCompass_Create();        // G37, stand-in MAComponent
std::unique_ptr<engine::RuntimeObj> MAComponentDamage_Create();         // G37, stand-in MAComponent
std::unique_ptr<engine::RuntimeObj> MAComponentDirecticator_Create();   // G37, stand-in MAComponent
std::unique_ptr<engine::RuntimeObj> MAComponentHUDArrow_Create();       // G37, stand-in MAComponent
std::unique_ptr<engine::RuntimeObj> MAComponentLink_Create();           // G37, stand-in MAComponent
std::unique_ptr<engine::RuntimeObj> MAComponentRadar_Create();          // G37, stand-in MAComponent
std::unique_ptr<engine::RuntimeObj> MAComponentStatText_Create();       // G37, stand-in MAComponentDebugText
std::unique_ptr<engine::RuntimeObj> MAComponentTargetingModeIndicator_Create(); // G37, stand-in MAComponent
std::unique_ptr<engine::RuntimeObj> MAComponentWep_Create(); // G37, stand-in MAComponentDebugText

// Attaches the stand-ins above as the classes' factories (registerG34). The
// unit that ports a class deletes its stub and its line here.
void registerPendingComponentClasses(engine::Registry& registry);

} // namespace pendingG34
} // namespace ma::game
