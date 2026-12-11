#pragma once

// Calls of unit G02 into original functions that are not ported yet
// (local/re/port/PLAN.md 4.7). Each stub logs once (MA_PENDING) and returns a
// neutral value; the unit that ports the target replaces the stub's callers
// and deletes the stub (search for "MA_PENDING(0x<address>").
//
// G02 is the game's integrator: the World and the Game reach into almost
// every other system. Where the original reads or writes a field of an object
// whose class is not ported yet, the stub is an accessor named after the
// class and the field, and cites the class's constructor (or its singleton
// getter), so that the unit porting the class finds it with the same search.
// Entities are passed as engine::MoeEntity (every MA entity class is one);
// other objects of unported classes are opaque pointers of forward-declared
// classes.

#include "core/Vector.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ma::engine {
class MoeEntity;
class MoeEntityLibrary;
class DBNodeDB;
class SceneNode;
class SDS;
class mgD3DRenderer;
class SoundMgr;
class TextManager;
class TextTable;
class FontManager;
class mgFont;
class TextWriter;
class Sprite2DMgr;
class mgMesh;
namespace mgfx {
class Manager;
class Module;
class ParticleModule;
class StdCtrlModule;
} // namespace mgfx
} // namespace ma::engine

namespace ma::game {

class LoadingScreen;
class ResourceCache;
class PlayerController;

class MAAIBrain; // G11
class MechArmor; // G07
class MAPlayerHUD;

namespace g02_pending {

using engine::MoeEntity;

// --- vfs: the content cache (files.md: not in the vfs foundation yet) ------------------
// MA 0x00024590 FileManager::SetContentCacheEnabled, MA 0x00025d30
// ContentCache::Clear.
void FileManager_SetContentCacheEnabled(bool on);
void ContentCache_Clear();

// --- E10 scene node types ---------------------------------------------------------------

// --- G33: the profile blocks 0x386260 / 0x3849f0 (+0x95: the extra mechs
// unlocked) and the current difficulty 0x386394 (MA 0x00089ac0
// MACampaignManager::CreateDefaultProfile sets their defaults) ---------------------
bool Profile_ExtraMechsUnlocked(int profile);
std::int32_t Profile_CurrentDifficulty();
// --- G14: the player's HUD (MA 0x00185190 MAPlayerHUD::MAPlayerHUD), slot 7
// (+0x1c, MA 0x00186c80): its draw, which RenderPlayerHUDs calls.
void MAPlayerHUD_Draw(MAPlayerHUD* hud);

// --- G05, G08, G11: MACorporal's subclasses, weapons, brains --------------------------------------
// MA 0x000c6c90 (G08): MACorporal +0x9c bit 19.
void MACorporal_SetFlag19(MoeEntity* corporal, bool on);
// MAAIBrain +0x188 (constructor MA 0x0018a230, unit G11): the radius
// IsNearActiveCamera widens to (the brain is MAMover's slot 42).
float MAAIBrain_Radius(const MAAIBrain* brain);
// MAMech slot 58 (+0xe8).
bool MAMech_Slot58(MoeEntity* mech);
// MAMech (MA 0x000f3cd0 MAMech::MAMech): the armour (+0x1e4; null while
// pending) and the destroyed-arm bytes (+0x8a4, +0x8a5) cleared.
MechArmor* MAMech_Armor(MoeEntity* mech);
void MAMech_ClearArmFlags(MoeEntity* mech);
void* Terrain_RenderObject();
// MATerrain +0x98 is its engine::TerrainSceneNode: the light goes to
// TerrainSceneNode::setShadowLight (+0x168, unit E13).
void Terrain_SetShadowLight(engine::SceneNode* light); // (+0x98)->+0x168

// --- G08 weapons ---------------------------------------------------------------------------------
// MA 0x00109b30 (G08): stops the player's weapons before a vehicle swap.
void Weapons_StopPlayer(int playerIndex);
// MAWpnGrpRef (MA 0x00127c60): its group template UID +0x74 and the values
// +0x78/+0x7c/+0x80 copied to the MAWpnGrp (MA 0x001132f0: +0xac, +0xa8,
// +0xb0); MAWpnGrp +0xa0, the barrel template.
std::uint32_t MAWpnGrpRef_GroupTemplate(MoeEntity* ref);
void MAWpnGrp_CopyFromRef(MoeEntity* group, MoeEntity* ref);
std::uint32_t MAWpnGrp_BarrelTemplate(MoeEntity* group);

// --- G09 decals ------------------------------------------------------------------------------------
// The DecalMgr (0x387c30): MA 0x000cc060 DecalMgr::Get, 0x00182470
// DeleteAll, 0x00182520 ~DecalMgr.
void DecalMgr_DeleteAll();
void DecalMgr_Destroy();

// --- G13 roads ---------------------------------------------------------------------------------
// MA 0x0011d7d0 (the road setup after activation) and MA 0x0011d1c0 (an
// MARoad's light).
void Roads_Setup(MoeEntity* root);
void* MARoad_11d1c0(MoeEntity* road);
// MA 0x001206c0 (filed under G13 by the plan; GameRandom's destructor, ported here).


// --- G18 weather ------------------------------------------------------------------------------------
// MA 0x000d4ee0 MAEnvironment::Get: whether there is one with blob shadows
// enabled (+0x160 != +0x164).
bool MAEnvironment_HasShadowCasters();
// MAEnvironment's flag 0x387d0c.
bool MAEnvironment_EffectsFlag();

// --- G21 effects --------------------------------------------------------------------------------------
void MAPowerUp_EnforceActiveLimit();          // MA 0x000cf780
void MACorporalDestroyed_EnforceWreckLimit(); // MA 0x0017b1c0

// --- G35 menus ------------------------------------------------------------------------------------------
// (The MP mission table's string helpers MA 0x000aad90 / 0x000aae40 and
// 0x00092010 / 0x000923d0 are STLport's wstring assignments: std::u16string.)

} // namespace g02_pending
} // namespace ma::game
