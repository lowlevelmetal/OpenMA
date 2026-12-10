// Generated from G02Pending.h (by a script under local/work/G02): each stub
// logs once (MA_PENDING) and returns a neutral value.
#include "game/world/G02Pending.h"

#include "core/Pending.h"
#include "engine/sprite/Sprite2DMgr.h"

namespace ma::game::g02_pending {

engine::Sprite2DMgr* SpriteBatch_Get() {
    MA_PENDING(0x000111d0, "SpriteBatch::Get");
    return engine::Sprite2DMgr::current();
}

void FileManager_SetContentCacheEnabled(bool /*on*/) {
    MA_PENDING(0x00024590, "FileManager::SetContentCacheEnabled");
}

void ContentCache_Clear() {
    MA_PENDING(0x00025d30, "ContentCache::Clear");
}



void GameOptions_SetBriefingText(std::uint32_t /*textId*/) {
    MA_PENDING(0x000e50e0, "GameOptions briefing text");
}

void GameOptions_SetTitleText(std::uint32_t /*textId*/) {
    MA_PENDING(0x000e50f0, "GameOptions title text");
}

bool Profile_ExtraMechsUnlocked(int /*profile*/) {
    MA_PENDING(0x00089ac0, "MACampaignManager::CreateDefaultProfile (the profile's +0x95)");
    return false;
}

std::int32_t Profile_CurrentDifficulty() {
    MA_PENDING(0x00089ac0, "MACampaignManager::CreateDefaultProfile (the difficulty 0x386394)");
    return {};
}

void MAPlayerHUD_Draw(MAPlayerHUD* /*hud*/) {
    MA_PENDING(0x00186c80, "MAPlayerHUD slot 7 (the draw)");
}

void MACorporal_SetFlag19(MoeEntity* /*corporal*/, bool /*on*/) {
    MA_PENDING(0x000c6c90, "MACorporal +0x9c bit 19 (0xc6c90)");
}

void* MAMover_Slot42(MoeEntity* /*mover*/) {
    MA_PENDING(0x00105ca0, "MAMover slot 42 (+0xa8)");
    return {};
}

float MAMover_Slot42Range(void* /*object*/) {
    MA_PENDING(0x00105ca0, "MAMover slot 42 object +0x188");
    return {};
}

bool MAMech_Slot58(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech slot 58 (+0xe8)");
    return false;
}

bool MAMech_HasArmor(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x1e4");
    return false;
}

void MAMech_RestoreArmor(MoeEntity* /*mech*/) {
    MA_PENDING(0x00104e30, "MechArmor::SetCurHP");
}

void MAMech_ClearArmFlagsIfArmsAlive(MoeEntity* /*mech*/) {
    MA_PENDING(0x00104eb0, "MechArmor::GetCurHP");
}

float MALevelStart_Orientation(MoeEntity* /*start*/) {
    MA_PENDING(0x0017a480, "MALevelStart +0xa4");
    return {};
}

float MALevelStart_RandomDistance(MoeEntity* /*start*/) {
    MA_PENDING(0x0017a480, "MALevelStart +0xa8");
    return {};
}

std::int32_t MALevelStart_TeamIndex(MoeEntity* /*start*/) {
    MA_PENDING(0x0017a480, "MALevelStart +0xac");
    return {};
}

std::vector<std::uint32_t> MALevelStart_SpawnPoints() {
    MA_PENDING(0x0017a480, "MALevelStart (the spawn points 0x389270)");
    return {};
}

MoeEntity* Terrain_Instance() {
    MA_PENDING(0x000debc0, "MATerrain (the instance 0x387d34)");
    return {};
}

void* Terrain_RenderObject() {
    MA_PENDING(0x000debc0, "MATerrain (0x387d38)");
    return {};
}

void Terrain_SetShadowLight(engine::SceneNode* /*light*/) {
    MA_PENDING(0x000debc0, "MATerrain (+0x98)->+0x168");
}

void Weapons_StopPlayer(int /*playerIndex*/) {
    MA_PENDING(0x00109b30, "G08 0x109b30");
}

std::uint32_t MAWpnGrpRef_GroupTemplate(MoeEntity* /*ref*/) {
    MA_PENDING(0x00127c60, "MAWpnGrpRef +0x74");
    return {};
}

void MAWpnGrp_CopyFromRef(MoeEntity* /*group*/, MoeEntity* /*ref*/) {
    MA_PENDING(0x001132f0, "MAWpnGrp +0xa8/+0xac/+0xb0");
}

std::uint32_t MAWpnGrp_BarrelTemplate(MoeEntity* /*group*/) {
    MA_PENDING(0x001132f0, "MAWpnGrp +0xa0");
    return {};
}

void DecalMgr_DeleteAll() {
    MA_PENDING(0x00182470, "DecalMgr::DeleteAll");
}

void DecalMgr_Destroy() {
    MA_PENDING(0x00182520, "DecalMgr::~DecalMgr");
}

void Roads_Setup(MoeEntity* /*root*/) {
    MA_PENDING(0x0011d7d0, "G13 0x11d7d0 (road setup)");
}

void* MARoad_11d1c0(MoeEntity* /*road*/) {
    MA_PENDING(0x0011d1c0, "G13 0x11d1c0");
    return {};
}

bool CameraManager_Exists() {
    MA_PENDING(0x00011820, "CameraManager::Get");
    return false;
}

void CameraManager_Reset() {
    MA_PENDING(0x000dd270, "CameraManager::Reset");
}

void CameraManager_InitPlayerCameras() {
    MA_PENDING(0x000dd6c0, "CameraManager::InitPlayerCameras");
}

void* CameraManager_FindDefaultCamera() {
    MA_PENDING(0x000dcfe0, "CameraManager::FindDefaultCamera");
    return {};
}

bool CameraNode_Detached(void* /*camera*/) {
    MA_PENDING(0x000dcfe0, "CameraManager::FindDefaultCamera (+0xb8)");
    return false;
}

Vec3 CameraNode_Position(void* /*camera*/) {
    MA_PENDING(0x000dcfe0, "CameraManager::FindDefaultCamera (SceneNode::GetPosition)");
    return {};
}

std::vector<void*> CameraManager_Cameras() {
    MA_PENDING(0x00011820, "CameraManager::Get (the camera vector)");
    return {};
}

int CameraManager_GetCameraCount() {
    MA_PENDING(0x000dce30, "CameraManager::GetCameraCount");
    return {};
}

void* CameraManager_GetCameraAt(int /*index*/) {
    MA_PENDING(0x000dce40, "CameraManager::GetCameraAt");
    return {};
}

bool Camera_Active(void* /*camera*/) {
    MA_PENDING(0x001409f0, "MACamera +0xba");
    return false;
}

Vec3 Camera_Position(void* /*camera*/) {
    MA_PENDING(0x001409f0, "MACamera +0xa0");
    return {};
}

float Camera_Range(void* /*camera*/) {
    MA_PENDING(0x001409f0, "MACamera +0xb0");
    return {};
}

engine::SceneNode* Camera_Node(void* /*camera*/) {
    MA_PENDING(0x001409f0, "MACamera +0x9c");
    return {};
}

void MACamera_Retarget(MoeEntity* /*camera*/) {
    MA_PENDING(0x001409f0, "MACamera slot 31 (+0x7c)");
}

void MACameraThird_ResetUserPitch(MoeEntity* /*camera*/) {
    MA_PENDING(0x000e2560, "MACameraThird::ResetUserPitch");
}

void LoadLog_Close() {
    MA_PENDING(0x000dd9f0, "G15 0xdd9f0");
}

bool MAEnvironment_HasShadowCasters() {
    MA_PENDING(0x000d4ee0, "MAEnvironment::Get (+0x160/+0x164)");
    return false;
}

bool MAEnvironment_EffectsFlag() {
    MA_PENDING(0x000d6e60, "MAEnvironment (0x387d0c)");
    return false;
}

void MAPowerUp_EnforceActiveLimit() {
    MA_PENDING(0x000cf780, "MAPowerUp::EnforceActiveLimit");
}

void MACorporalDestroyed_EnforceWreckLimit() {
    MA_PENDING(0x0017b1c0, "MACorporalDestroyed::EnforceWreckLimit");
}

MissionHeader MARoot_Header(MoeEntity* /*root*/) {
    MA_PENDING(0x000fe5c0, "MARoot mission fields");
    return {};
}

void MissionStats_ResetIt(std::uint32_t /*vehicleUid*/) {
    MA_PENDING(0x000fc210, "MissionObjectives::Update (the it statistics)");
}

ResourceCache* ResourceCache_Create() {
    MA_PENDING(0x000fcef0, "ResourceCache (World+0x58)");
    return {};
}

void ResourceCache_Destroy(ResourceCache* /*cache*/) {
    MA_PENDING(0x000fce50, "ResourceCache destructor");
}

void ResourceCache_Clear(ResourceCache* /*cache*/) {
    MA_PENDING(0x000fcb10, "ResourceCache::Clear");
}

ChatterBox* ChatterBox_Get() {
    MA_PENDING(0x000d2220, "ChatterBox::Get");
    return {};
}

engine::DBNodeDB* ChatterBox_Database(ChatterBox* /*chatter*/) {
    MA_PENDING(0x000d2220, "ChatterBox::Get (its database +0x24)");
    return {};
}

void ChatterBox_LocalizeWavPaths(ChatterBox* /*chatter*/, int /*language*/) {
    MA_PENDING(0x000d2310, "ChatterBox::LocalizeWavPaths");
}

void ChatterBox_BuildEventMap(ChatterBox* /*chatter*/) {
    MA_PENDING(0x000d2140, "ChatterBox::BuildEventMap");
}

void ChatterBox_StopAll(ChatterBox* /*chatter*/) {
    MA_PENDING(0x000d15d0, "ChatterBox::StopAll");
}

bool ChatterBox_IsEventPlaying(ChatterBox* /*chatter*/, std::uint32_t /*handle*/) {
    MA_PENDING(0x000d12f0, "ChatterBox::IsEventPlaying");
    return false;
}

std::uint32_t ChatterBox_PlayEvent(ChatterBox* /*chatter*/, std::string_view /*name*/, MoeEntity* /*owner*/,
                                   int /*flag*/) {
    MA_PENDING(0x000d2060, "ChatterBox::PlayEvent");
    return {};
}

MusicController* MusicController_Create() {
    MA_PENDING(0x00181480, "MusicController::MusicController");
    return {};
}

void MusicController_Destroy(MusicController* /*music*/) {
    MA_PENDING(0x00181480, "MusicController (its destructor)");
}

void MusicController_Update(MusicController* /*music*/) {
    MA_PENDING(0x001817c0, "MusicController::Update");
}

void* SceneRendererHelper_Create() {
    MA_PENDING(0x00116990, "G30 0x116990");
    return {};
}

} // namespace ma::game::g02_pending
