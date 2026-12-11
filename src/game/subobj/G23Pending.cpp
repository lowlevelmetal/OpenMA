// Unit G23's pending stubs (game/subobj/G23Pending.h). Field reads cite the
// constructor of the class that owns the field; vtable calls say which slot.
#include "game/subobj/G23Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG23 {

// --- G15 ---------------------------------------------------------------------------

CameraManager* CameraManager_Get() {
    MA_PENDING(0x00011820, "CameraManager::Get");
    return nullptr;
}

std::span<engine::MoeEntity* const> CameraManager_cameras(CameraManager* manager) {
    (void)manager;
    MA_PENDING(0x000dd470, "CameraManager +0x00 (the camera list)");
    return {};
}

bool MACamera_viewEnabled(const engine::MoeEntity& camera) {
    (void)camera;
    MA_PENDING(0x001409f0, "MACamera +0xba (view enabled)");
    return false;
}

engine::SceneNode* MACamera_node(const engine::MoeEntity& camera) {
    (void)camera;
    MA_PENDING(0x001409f0, "MACamera +0x9c (the node)");
    return nullptr;
}

engine::CameraNode* MACamera_cameraNode(const engine::MoeEntity& camera) {
    (void)camera;
    MA_PENDING(0x001409f0, "MACamera +0x9c (the camera node)");
    return nullptr;
}

bool CameraManager_findCameraByUid(CameraManager* manager, std::uint32_t uid, engine::MoeEntity** out) {
    (void)manager;
    (void)uid;
    (void)out;
    MA_PENDING(0x000dce70, "CameraManager::FindCameraByUID");
    return false;
}

// --- G33 ---------------------------------------------------------------------------

bool Profile_vibrationP1() {
    MA_PENDING(0x0038637d, "profile Vibration byte (player 1)");
    return false;
}

bool Profile_vibrationP2() {
    MA_PENDING(0x00384b0d, "profile Vibration byte (player 2)");
    return false;
}

// --- G08 ---------------------------------------------------------------------------

void MACorporal_setFlag19(engine::MoeEntity* corporal, bool on) {
    (void)corporal;
    (void)on;
    MA_PENDING(0x000c6c90, "MACorporal::SetFlag19");
}

// --- G21 ---------------------------------------------------------------------------

float MAEffectShield_strength(const engine::MoeEntity* shield) {
    (void)shield;
    MA_PENDING(0x001304a0, "MAEffectShield +0x238 (the strength)");
    return 0.0f;
}

void MAEffectShield_setStrength(engine::MoeEntity* shield, float strength) {
    (void)shield;
    (void)strength;
    MA_PENDING(0x001304a0, "MAEffectShield +0x238 (the strength, written)");
}

float MAEffectShield_hitCost(const engine::MoeEntity* shield) {
    (void)shield;
    MA_PENDING(0x001304a0, "MAEffectShield +0x23c (a hit's cost)");
    return 0.0f;
}

// --- G17 ---------------------------------------------------------------------------

engine::MoeEntity* MATerrain_instance() {
    MA_PENDING(0x000debc0, "MATerrain instance (0x387d34)");
    return nullptr;
}

X87 MATerrain_getHeightXZ(float x, float z) {
    (void)x;
    (void)z;
    MA_PENDING(0x000de970, "MATerrain::GetHeightXZ");
    return 0.0;
}

// --- G09 ---------------------------------------------------------------------------

void* DecalMgr_Get() {
    MA_PENDING(0x000cc060, "DecalMgr::Get");
    return nullptr;
}

ConformingTerrainDecal* DecalMgr_stampConforming(void* decalMgr, const Ray& ray, engine::MoeEntity* terrain,
                                                 engine::mgMaterialBase* material, float size, float angleDeg) {
    (void)decalMgr;
    (void)ray;
    (void)terrain;
    (void)material;
    (void)size;
    (void)angleDeg;
    MA_PENDING(0x00182c10, "DecalMgr::StampConforming");
    return nullptr;
}

void ConformingTerrainDecal_destroy(ConformingTerrainDecal* decal) {
    (void)decal;
    MA_PENDING(0x001967f0, "ConformingTerrainDecal slot 0 (deleting destructor)");
}

void ConformingTerrainDecal_setPosition(ConformingTerrainDecal* decal, const Vec3& position) {
    (void)decal;
    (void)position;
    MA_PENDING(0x00196610, "ConformingTerrainDecal slot 2 (position)");
}

void ConformingTerrainDecal_setSize(ConformingTerrainDecal* decal, float size) {
    (void)decal;
    (void)size;
    MA_PENDING(0x00196640, "ConformingTerrainDecal slot 3 (size)");
}

X87 ConformingTerrainDecal_size(ConformingTerrainDecal* decal) {
    (void)decal;
    MA_PENDING(0x00196670, "ConformingTerrainDecal slot 5 (size)");
    return 0.0;
}

// --- core --------------------------------------------------------------------------

Vec3 Vec3_rotateY(const Vec3& v, float radians) {
    (void)radians;
    MA_PENDING(0x00037d00, "Vec3::RotateY");
    return v;
}

} // namespace ma::game::pendingG23
