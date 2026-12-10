#include "game/player/G03Pending.h"

#include "core/Pending.h"

namespace ma::game::g03_pending {

using engine::MoeEntity;

// --- G33 -----------------------------------------------------------------------------------------

bool Profile_invertY(int /*profile*/) {
    MA_PENDING(0x00089ac0, "MACampaignManager::CreateDefaultProfile (the profile's +0x11c invert Y)");
    return true; // a new profile's value
}

std::int32_t Profile_stickScheme(int /*profile*/) {
    MA_PENDING(0x00089ac0, "MACampaignManager::CreateDefaultProfile (the profile's +0x120 thumbsticks)");
    return 0;
}

std::int32_t Profile_buttonScheme(int /*profile*/) {
    MA_PENDING(0x00089ac0, "MACampaignManager::CreateDefaultProfile (the profile's +0x124 buttons)");
    return 0;
}

// --- G27 -----------------------------------------------------------------------------------------

std::uint32_t MARoot_field114(const MoeEntity* /*root*/) {
    MA_PENDING(0x000fe5c0, "MARoot +0x114");
    return 0;
}

// --- G15 -----------------------------------------------------------------------------------------

std::int32_t CameraManager_getPlayerSlot(std::int32_t /*playerIndex*/) {
    MA_PENDING(0x000dce10, "CameraManager::GetPlayerSlot");
    return 0;
}

MoeEntity* CameraManager_getNextPlayerCamera(std::int32_t /*playerIndex*/) {
    MA_PENDING(0x000dd5a0, "CameraManager::GetNextPlayerCamera");
    return nullptr;
}

void CameraManager_activateCamera(MoeEntity* /*camera*/, std::int32_t /*slot*/) {
    MA_PENDING(0x000dd200, "CameraManager::ActivateCamera");
}

engine::SceneNode* MACamera_node(MoeEntity* /*camera*/) {
    MA_PENDING(0x001409f0, "MACamera +0x9c (the node)");
    return nullptr;
}

void MACameraFree_move(MoeEntity* /*camera*/, float /*a*/, float /*b*/, float /*c*/, float /*d*/, float /*e*/,
                       float /*f*/) {
    MA_PENDING(0x0013ed40, "MACameraFree::Move");
}

void MACameraThird_addUserPitch(MoeEntity* /*camera*/, float /*value*/) {
    MA_PENDING(0x000e2f80, "MACameraThird::AddUserPitch");
}

void MACameraThird_undoHeadingOffset(MoeEntity* /*camera*/) {
    MA_PENDING(0x000e2570, "MACameraThird::UndoHeadingOffset");
}

void MACameraThird_addHeadingOffset(MoeEntity* /*camera*/, float /*direction*/) {
    MA_PENDING(0x000e3000, "MACameraThird::AddHeadingOffset");
}

bool MACameraActiveMsg_isActive(const engine::MoeMsg& /*msg*/) {
    MA_PENDING(0x00192610, "MACameraActiveMsg +0x18 (active)");
    return false;
}

// --- G14 -----------------------------------------------------------------------------------------

MAPlayerHUD* MAPlayerHUD_create() {
    MA_PENDING(0x00185190, "MAPlayerHUD::MAPlayerHUD");
    return nullptr;
}

void MAPlayerHUD_destroy(MAPlayerHUD* /*hud*/) {
    MA_PENDING(0x00186eb0, "MAPlayerHUD (slot 0, the deleting destructor)");
}

void MAPlayerHUD_init(MAPlayerHUD* /*hud*/, engine::MoeEntityLibrary* /*library*/,
                      engine::SceneMgr* /*scene*/, std::uint32_t /*cameraUid*/, MoeEntity* /*vehicle*/) {
    MA_PENDING(0x00185360, "MAPlayerHUD slot 1 (Init)");
}

void MAPlayerHUD_setCamera(MAPlayerHUD* /*hud*/, std::uint32_t /*cameraUid*/) {
    MA_PENDING(0x001850d0, "MAPlayerHUD slot 3 (the camera)");
}

void MAPlayerHUD_selectWeaponGroup(MAPlayerHUD* /*hud*/, std::int32_t /*group*/) {
    MA_PENDING(0x001995f0, "MAPlayerHUD slot 4 (the weapon group)");
}

void MAPlayerHUD_setGroupInRange(MAPlayerHUD* /*hud*/, bool /*inRange*/) {
    MA_PENDING(0x00186bb0, "MAPlayerHUD slot 6 (the group in range)");
}

void MAPlayerHUD_drawMarkers(MAPlayerHUD* /*hud*/, std::uint32_t /*arg*/) {
    MA_PENDING(0x001850c0, "MAPlayerHUD slot 8 (the markers)");
}

X87 MAPlayerHUD_inputScale(MAPlayerHUD* /*hud*/) {
    MA_PENDING(0x00185350, "MAPlayerHUD::GetInputScale (slot 17)");
    return 1.0; // the unchanged input
}

void MAPlayerHUD_slot22(MAPlayerHUD* /*hud*/, std::uint32_t /*value*/) {
    MA_PENDING(0x00185300, "MAPlayerHUD slot 22");
}

bool MAPlayerHUD_canFire(MAPlayerHUD* /*hud*/) {
    MA_PENDING(0x0005bf00, "MAPlayerHUD slot 23 (may fire)");
    return false;
}

void MAPlayerHUD_setWeaponGroupInfo(MAPlayerHUD* /*hud*/, std::uint8_t /*info*/) {
    MA_PENDING(0x00185190, "MAPlayerHUD +0xe4");
}

// --- G43 -----------------------------------------------------------------------------------------

TargetList* TargetList_create() {
    MA_PENDING(0x00116640, "TargetList::TargetList");
    return nullptr;
}

void TargetList_destroy(TargetList* /*list*/) {
    MA_PENDING(0x001166d0, "TargetList::~TargetList");
}

// --- G30 -----------------------------------------------------------------------------------------

std::uint32_t ChatterBox_playEvent(std::string_view /*name*/) {
    MA_PENDING(0x000d2060, "ChatterBox::PlayEvent");
    return 0;
}

bool ChatterBox_isEventPlaying(std::uint32_t /*id*/) {
    MA_PENDING(0x000d12f0, "ChatterBox::IsEventPlaying");
    return false;
}

// --- G07 -----------------------------------------------------------------------------------------

void MAMover_deactivateDefense(MoeEntity* /*mover*/, std::int32_t /*a*/, std::int32_t /*b*/) {
    MA_PENDING(0x00107320, "MAMover::DeactivateDefense (slot 43)");
}

void MAMover_slot44Twist(MoeEntity* /*mover*/, float /*value*/, float /*releasedSeconds*/) {
    MA_PENDING(0x001067d0, "MAMover slot 44 (the twist input)");
}

void MAMover_slot45Throttle(MoeEntity* /*mover*/, float /*value*/) {
    MA_PENDING(0x00106820, "MAMover slot 45 (the throttle input)");
}

void MAMover_slot46Turn(MoeEntity* /*mover*/, float /*value*/) {
    MA_PENDING(0x00105ca0, "MAMover slot 46 (the turn input)");
}

std::int32_t MechArmor_curHP(MoeEntity* /*mech*/, std::int32_t /*location*/) {
    MA_PENDING(0x00104eb0, "MechArmor::GetCurHP");
    return 0;
}

std::int32_t MechArmor_maxHP(MoeEntity* /*mech*/, std::int32_t /*location*/) {
    MA_PENDING(0x00104e70, "MechArmor::GetMaxHP");
    return 0;
}

// --- G10 -----------------------------------------------------------------------------------------

void MAFlyer_slot47Turn(MoeEntity* /*flyer*/, float /*value*/) {
    MA_PENDING(0x00112270, "MAFlyer slot 47 (the turn input)");
}

float MAElemental_field1e8(const MoeEntity* /*elemental*/) {
    MA_PENDING(0x001379d0, "MAElemental +0x1e8");
    return 0.0f;
}

// --- G05 -----------------------------------------------------------------------------------------

void MAMech_setThrottle(MoeEntity* /*mech*/, float /*magnitude*/) {
    MA_PENDING(0x000f0ec0, "MAMech::SetThrottle (slot 49)");
}

void MAMech_setJumpThrottle(MoeEntity* /*mech*/, float /*value*/) {
    MA_PENDING(0x000f0f60, "MAMech::SetJumpThrottle (slot 50)");
}

void MAMech_setAirLateralInput(MoeEntity* /*mech*/, float /*value*/) {
    MA_PENDING(0x000ef190, "MAMech::SetAirLateralInput (slot 52)");
}

void MAMech_setBodyTurn(MoeEntity* /*mech*/, float /*rate*/, std::int32_t /*flag*/) {
    MA_PENDING(0x000f06d0, "MAMech::SetBodyTurn (slot 53)");
}

void MAMech_setTorsoAim(MoeEntity* /*mech*/, float /*rate*/, float /*heading*/) {
    MA_PENDING(0x000f0fb0, "MAMech::SetTorsoAim (slot 54)");
}

void MAMech_setJumpJets(MoeEntity* /*mech*/, bool /*on*/) {
    MA_PENDING(0x000f0d60, "MAMech::SetJumpJets (slot 55)");
}

void MAMech_slot56(MoeEntity* /*mech*/) {
    MA_PENDING(0x000ef1a0, "MAMech slot 56");
}

bool MAMech_slot57(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f41b0, "MAMech slot 57 (jump-jetting)");
    return false;
}

bool MAMech_slot58(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f41c0, "MAMech slot 58");
    return false;
}

bool MAMech_hasMoveInput(MoeEntity* /*mech*/, const Vec3& /*input*/) {
    MA_PENDING(0x000f0b40, "MAMech move input (Math::FastLength3 != 0)");
    return false;
}

float MAMech_turnRate(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x228 (the turn rate)");
    return 0.0f;
}

void MAMech_clearTurnAims(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x2c0 and +0x304");
}

bool MAMech_hasLegs(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x4b0 (the legs)");
    return false;
}

float MAMech_legsHeading(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x23c +0x74 (the legs' heading)");
    return 0.0f;
}

std::int32_t MAMech_type(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x4bc (the mech type)");
    return 0;
}

void MAMech_setMoveInput(MoeEntity* /*mech*/, bool /*on*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x52c (the move input)");
}

std::int32_t MAMech_heat(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x59c (the heat)");
    return 0;
}

bool MAMech_turnBlocked(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x8a6");
    return false;
}

bool MAMech_hasArmor(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x1e4 (the armour)");
    return false;
}

} // namespace ma::game::g03_pending
