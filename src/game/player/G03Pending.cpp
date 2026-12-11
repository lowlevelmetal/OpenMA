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
    MA_PENDING(0x00185190, "MAPlayerHUD slot 23 (may fire, MA 0x0005bf00)");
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

// --- G10 -----------------------------------------------------------------------------------------

void MAFlyer_slot47Turn(MoeEntity* /*flyer*/, float /*value*/) {
    MA_PENDING(0x00112270, "MAFlyer slot 47 (the turn input)");
}

float MAElemental_field1e8(const MoeEntity* /*elemental*/) {
    MA_PENDING(0x001379d0, "MAElemental +0x1e8");
    return 0.0f;
}

} // namespace ma::game::g03_pending
