#pragma once

// Unit G03's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's callers
// with the real call and deletes the stub; search for "MA_PENDING(0x<address>".
//
// Reads and writes of other units' objects' fields go through stubs too,
// cited with the owning class's constructor (or the function the field
// belongs to) and the offset. Virtual calls into classes that are not ported
// yet (MAMover, MAFlyer and MAMech slots 43-58, the HUD's slots) are stubs
// named after the slot's implementation in the class that introduces it.

#include "core/Math.h"

#include <cstdint>
#include <string_view>

namespace ma::engine {
class MoeEntity;
class MoeEntityLibrary;
class MoeMsg;
class SceneMgr;
class SceneNode;
} // namespace ma::engine

namespace ma::game {

// Unit G14: the player's HUD (MA 0x00185190 MAPlayerHUD::MAPlayerHUD, 0x268
// bytes, vtable 0x00311590; base PlayerTargeting), MAPlayer +0xf4 and the
// controllers' aim object (+0x10).
class MAPlayerHUD;
// Unit G43: the target list MAPlayer embeds at +0xf8 (0x9c bytes).
class TargetList;

namespace g03_pending {

// --- G33: the player profiles (0x00386260 player 1, 0x003849f0 player 2) ---------------------
// The profile blocks are the campaign manager's (MA 0x00089ac0
// MACampaignManager::CreateDefaultProfile sets their defaults). While they
// are pending the stubs answer a new profile's values: invert Y on (+0x11c),
// the default thumbstick (+0x120) and button (+0x124) layouts.
bool Profile_invertY(int profile);
std::int32_t Profile_stickScheme(int profile);
std::int32_t Profile_buttonScheme(int profile);

// --- G27: MARoot (MA 0x000fe5c0 MARoot::MARoot) ------------------------------------------
// MARoot +0x114.
std::uint32_t MARoot_field114(const engine::MoeEntity* root);

// --- G15: cameras -------------------------------------------------------------------------
// MA 0x00011820 CameraManager::Get, then MA 0x000dce10
// CameraManager::GetPlayerSlot(playerIndex).
std::int32_t CameraManager_getPlayerSlot(std::int32_t playerIndex);
// MA 0x000dd5a0 CameraManager::GetNextPlayerCamera(playerIndex)
engine::MoeEntity* CameraManager_getNextPlayerCamera(std::int32_t playerIndex);
// MA 0x000dd200 CameraManager::ActivateCamera(camera, slot)
void CameraManager_activateCamera(engine::MoeEntity* camera, std::int32_t slot);
// MACamera +0x9c (MA 0x001409f0 MACamera::MACamera): the camera's node.
engine::SceneNode* MACamera_node(engine::MoeEntity* camera);
// MA 0x0013ed40 MACameraFree::Move(forward, lateral, pitch, a, b, c)
void MACameraFree_move(engine::MoeEntity* camera, float a, float b, float c, float d, float e, float f);
// MA 0x000e2f80 MACameraThird::AddUserPitch(value)
void MACameraThird_addUserPitch(engine::MoeEntity* camera, float value);
// MA 0x000e2570 MACameraThird::UndoHeadingOffset
void MACameraThird_undoHeadingOffset(engine::MoeEntity* camera);
// MA 0x000e3000 MACameraThird::AddHeadingOffset(direction)
void MACameraThird_addHeadingOffset(engine::MoeEntity* camera, float direction);
// The camera message (type 0x68; MA 0x00192610
// MACameraActiveMsg::MACameraActiveMsg, 0x1c bytes): its byte +0x18, the
// camera became active.
bool MACameraActiveMsg_isActive(const engine::MoeMsg& msg);

// --- G14: the HUD -------------------------------------------------------------------------
// MA 0x00185190 MAPlayerHUD::MAPlayerHUD (operator new 0x268): null while
// pending.
MAPlayerHUD* MAPlayerHUD_create();
// slot 0 (MA 0x00186eb0, the deleting destructor)
void MAPlayerHUD_destroy(MAPlayerHUD* hud);
// slot 1 (MA 0x00185360): Init(library, sceneMgr, cameraUid, vehicle)
void MAPlayerHUD_init(MAPlayerHUD* hud, engine::MoeEntityLibrary* library, engine::SceneMgr* scene,
                      std::uint32_t cameraUid, engine::MoeEntity* vehicle);
// slot 3 (MA 0x001850d0): the active camera's UID
void MAPlayerHUD_setCamera(MAPlayerHUD* hud, std::uint32_t cameraUid);
// slot 4 (MA 0x001995f0): the selected weapon group
void MAPlayerHUD_selectWeaponGroup(MAPlayerHUD* hud, std::int32_t group);
// slot 6 (MA 0x00186bb0): whether the selected group is in range
void MAPlayerHUD_setGroupInRange(MAPlayerHUD* hud, bool inRange);
// slot 8 (MA 0x001850c0): the HUD markers' draw
void MAPlayerHUD_drawMarkers(MAPlayerHUD* hud, std::uint32_t arg);
// slot 17 (MA 0x00185350 MAPlayerHUD::GetInputScale): the scale of the
// twist and pitch input (camera.md 15); an x87 return.
X87 MAPlayerHUD_inputScale(MAPlayerHUD* hud);
// slot 22 (MA 0x00185300)
void MAPlayerHUD_slot22(MAPlayerHUD* hud, std::uint32_t value);
// slot 23 (MA 0x0005bf00): whether the player may fire
bool MAPlayerHUD_canFire(MAPlayerHUD* hud);
// +0xe4: the byte OnWeaponGroupSelected stores
void MAPlayerHUD_setWeaponGroupInfo(MAPlayerHUD* hud, std::uint8_t info);

// --- G43: the target list -------------------------------------------------------------------
// MA 0x00116640 TargetList::TargetList, MA 0x001166d0 TargetList::~TargetList
TargetList* TargetList_create();
void TargetList_destroy(TargetList* list);

// --- G30: ChatterBox ----------------------------------------------------------------------
// MA 0x000d2220 ChatterBox::Get, then MA 0x000d2060 ChatterBox::PlayEvent(name, 0, 0): the
// event instance's id.
std::uint32_t ChatterBox_playEvent(std::string_view name);
// MA 0x000d12f0 ChatterBox::IsEventPlaying(id)
bool ChatterBox_isEventPlaying(std::uint32_t id);

// --- G07: MAMover (MA 0x00105ca0 MAMover::MAMover) and the mech armour -------------------
// slot 43 (+0xac) MA 0x00107320 MAMover::DeactivateDefense(a, b) (MAMech
// MA 0x000ef4f0 ActivateSpecial)
void MAMover_deactivateDefense(engine::MoeEntity* mover, std::int32_t a, std::int32_t b);
// slot 44 (+0xb0) MA 0x001067d0: the twist input (value, released seconds)
void MAMover_slot44Twist(engine::MoeEntity* mover, float value, float releasedSeconds);
// slot 45 (+0xb4) MA 0x00106820: the throttle input
void MAMover_slot45Throttle(engine::MoeEntity* mover, float value);
// slot 46 (+0xb8) MA 0x00011b30 in MAMover (a no-op): the turn input
void MAMover_slot46Turn(engine::MoeEntity* mover, float value);
// MA 0x00104eb0 MechArmor::GetCurHP(location), MA 0x00104e70
// MechArmor::GetMaxHP(location) of the mech's armour (MAMech +0x1e4)
std::int32_t MechArmor_curHP(engine::MoeEntity* mech, std::int32_t location);
std::int32_t MechArmor_maxHP(engine::MoeEntity* mech, std::int32_t location);

// --- G10: MAFlyer, MAElemental --------------------------------------------------------------
// MAFlyer slot 47 (+0xbc) MA 0x00112270: the turn input
void MAFlyer_slot47Turn(engine::MoeEntity* flyer, float value);
// MAElemental +0x1e8 (MA 0x001379d0 MAElemental::MAElemental): the throttle
// scale of the debug drive.
float MAElemental_field1e8(const engine::MoeEntity* elemental);

// --- G05: MAMech (MA 0x000f3cd0 MAMech::MAMech) ----------------------------------------------
// slot 49 (+0xc4) MA 0x000f0ec0 MAMech::SetThrottle(magnitude)
void MAMech_setThrottle(engine::MoeEntity* mech, float magnitude);
// slot 50 (+0xc8) MA 0x000f0f60 MAMech::SetJumpThrottle(value)
void MAMech_setJumpThrottle(engine::MoeEntity* mech, float value);
// slot 52 (+0xd0) MA 0x000ef190 MAMech::SetAirLateralInput(value)
void MAMech_setAirLateralInput(engine::MoeEntity* mech, float value);
// slot 53 (+0xd4) MA 0x000f06d0 MAMech::SetBodyTurn(rate, flag)
void MAMech_setBodyTurn(engine::MoeEntity* mech, float rate, std::int32_t flag);
// slot 54 (+0xd8) MA 0x000f0fb0 MAMech::SetTorsoAim(rate, heading)
void MAMech_setTorsoAim(engine::MoeEntity* mech, float rate, float heading);
// slot 55 (+0xdc) MA 0x000f0d60 MAMech::SetJumpJets(on)
void MAMech_setJumpJets(engine::MoeEntity* mech, bool on);
// slot 56 (+0xe0) MA 0x000ef1a0
void MAMech_slot56(engine::MoeEntity* mech);
// slot 57 (+0xe4) MA 0x000f41b0: jump-jetting
bool MAMech_slot57(engine::MoeEntity* mech);
// slot 58 (+0xe8) MA 0x000f41c0: the special locomotion state
bool MAMech_slot58(engine::MoeEntity* mech);
// MA 0x000f0b40: Math::FastLength3 of the vector is not zero.
bool MAMech_hasMoveInput(engine::MoeEntity* mech, const Vec3& input);
// Fields: +0x228 the turn rate, +0x2c0 and +0x304 (cleared when the legs
// hold their heading), +0x23c the legs (present when +0x4b0 is non-zero)
// and their heading (+0x74), +0x4bc the mech type, +0x52c the move-input
// byte, +0x59c the heat, +0x8a6 a byte that stops the turn, +0x1e4 the
// armour.
float MAMech_turnRate(const engine::MoeEntity* mech);
void MAMech_clearTurnAims(engine::MoeEntity* mech);
bool MAMech_hasLegs(const engine::MoeEntity* mech);
float MAMech_legsHeading(const engine::MoeEntity* mech);
std::int32_t MAMech_type(const engine::MoeEntity* mech);
void MAMech_setMoveInput(engine::MoeEntity* mech, bool on);
std::int32_t MAMech_heat(const engine::MoeEntity* mech);
bool MAMech_turnBlocked(const engine::MoeEntity* mech);
bool MAMech_hasArmor(const engine::MoeEntity* mech);

} // namespace g03_pending
} // namespace ma::game
