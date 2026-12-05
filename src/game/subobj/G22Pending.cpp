// Unit G22's pending stubs (game/subobj/G22Pending.h). Field reads cite the
// constructor of the class that owns the field; vtable calls say which slot.
#include "game/subobj/G22Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG22 {

// --- vfs ---------------------------------------------------------------------------

vfs::FileManager* FileManager_Get() {
    MA_PENDING(0x00026790, "FileManager::Get");
    return nullptr;
}

// --- G02 ---------------------------------------------------------------------------

World* World_Get() {
    MA_PENDING(0x000cb000, "World::Get");
    return nullptr;
}

ResourceCache* World_resourceCache(World* world) {
    (void)world;
    MA_PENDING(0x000c8b90, "World +0x58 (the ResourceCache)");
    return nullptr;
}

engine::SceneMgr* World_sceneMgr(World* world) {
    (void)world;
    MA_PENDING(0x000c8b90, "World +0x14 (the scene manager)");
    return nullptr;
}

MTRandom& GameRandom_Get() {
    MA_PENDING(0x000c74a0, "GameRandom::Get");
    static MTRandom standIn;
    return standIn;
}

bool Game_unloading() {
    MA_PENDING(0x000ccec0, "Game::UnloadLevel (the unloading flag 0x387ad8)");
    return false;
}

// --- G27 ---------------------------------------------------------------------------

engine::SceneNode* ResourceCache_InstantiateEffect(ResourceCache* cache, const std::string& file) {
    (void)cache;
    (void)file;
    MA_PENDING(0x000fc680, "ResourceCache::InstantiateEffect");
    return nullptr;
}

bool ResourceCache_PreloadEffect(ResourceCache* cache, const std::string& file) {
    (void)cache;
    (void)file;
    MA_PENDING(0x000fcc10, "ResourceCache::PreloadEffect");
    return true;
}

// --- G04 ---------------------------------------------------------------------------

std::uint32_t MAEntity_flags(const engine::MoeEntity& entity) {
    (void)entity;
    MA_PENDING(0x00103400, "MAEntity +0x9c (the entity flags)");
    return 0;
}

std::int32_t MAEntity_healthPercent(const engine::MoeEntity& entity) {
    (void)entity;
    MA_PENDING(0x00103400, "MAEntity +0x8c (the health percent)");
    return 100;
}

std::int32_t MACorporal_warningLevel(engine::MoeEntity& entity) {
    (void)entity;
    MA_PENDING(0x000eb280, "MACorporal slot 26 (+0x68, the warning level)");
    return 0;
}

engine::SceneNode* MACorporal_model(const engine::MoeEntity& entity) {
    (void)entity;
    MA_PENDING(0x000eb280, "MACorporal +0xa8 (the model)");
    return nullptr;
}

// --- G05 ---------------------------------------------------------------------------

bool MAMech_resourceActive(engine::MoeEntity& mech, std::int32_t type) {
    (void)mech;
    (void)type;
    MA_PENDING(0x000ef020, "MAMech resource in use (+0x4c0 + type)");
    return false;
}

std::int32_t MAMech_heatPercent(const engine::MoeEntity& mech) {
    (void)mech;
    MA_PENDING(0x000f3cd0, "MAMech +0x59c (the heat percent)");
    return 0;
}

MechArmor* MAMech_armor(const engine::MoeEntity& mech) {
    (void)mech;
    MA_PENDING(0x000f3cd0, "MAMech +0x1e4 (the location armour)");
    return nullptr;
}

// --- G07 ---------------------------------------------------------------------------

std::int32_t MechArmor_GetPercent(MechArmor* armor, std::int32_t location) {
    (void)armor;
    (void)location;
    MA_PENDING(0x00104e90, "MechArmor::GetPercent");
    return 0;
}

std::int32_t MechArmor_LocationFromHitNode(MechArmor* armor, engine::SceneNode* node) {
    (void)armor;
    (void)node;
    MA_PENDING(0x00104f30, "MechArmor::LocationFromHitNode");
    return -1;
}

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

Vec3 MACamera_position(const engine::MoeEntity& camera) {
    (void)camera;
    MA_PENDING(0x001409f0, "MACamera +0xa0 (the position)");
    return {};
}

float MACamera_farPlane(const engine::MoeEntity& camera) {
    (void)camera;
    MA_PENDING(0x001409f0, "MACamera +0xb0 (the far plane)");
    return 0.0f;
}

// --- G18 ---------------------------------------------------------------------------

bool MAEnvironment_precipEnabled() {
    MA_PENDING(0x000d4e60, "MAEnvironment::SetPrecipEnabled (g_precipEnabled 0x387d0d)");
    return false;
}

float MAEnvironment_precipIntensity() {
    MA_PENDING(0x000d4e30, "MAEnvironment::SetPrecipIntensity (g_precipIntensity 0x387d10)");
    return 0.0f;
}

bool MAEnvironment_rainEffect() {
    MA_PENDING(0x000da690, "MAEnvironment::LoadProperties (g_rainEffect 0x387d0c)");
    return false;
}

MAEnvironment* MAEnvironment_Get() {
    MA_PENDING(0x000d4ee0, "MAEnvironment::Get");
    return nullptr;
}

std::array<float, 4> MAEnvironment_GetDirectionalColor(MAEnvironment* environment) {
    (void)environment;
    MA_PENDING(0x000d4e00, "MAEnvironment::GetDirectionalColor");
    return {};
}

// --- G34 ---------------------------------------------------------------------------

std::uint32_t ColorF_ToPackedARGB(const std::array<float, 4>& colour) {
    (void)colour;
    MA_PENDING(0x000d4ef0, "ColorF::ToPackedARGB");
    return 0;
}

// --- G13 ---------------------------------------------------------------------------

moe::Variant Variant_fromTransform(const Transform& transform) {
    (void)transform;
    MA_PENDING(0x0011d640, "Variant::Variant(Transform)");
    return {};
}

Transform Variant_asTransform(const moe::Variant& value) {
    (void)value;
    MA_PENDING(0x0011eff0, "Variant::AsTransform");
    Transform t;
    t.setIdentityEuler();
    return t;
}

// --- E02 ---------------------------------------------------------------------------

void SoundVoice_Play(engine::SoundVoice* voice) {
    (void)voice;
    MA_PENDING(0x00030130, "SoundVoice::Play");
}

bool SoundVoice_IsPlaying(engine::SoundVoice* voice) {
    (void)voice;
    MA_PENDING(0x00030240, "SoundVoice::IsPlaying");
    return false;
}

void SoundVoice_SetPosition(engine::SoundVoice* voice, const Vec3& position) {
    (void)voice;
    (void)position;
    MA_PENDING(0x00030900, "SoundVoice::SetPosition");
}

void SoundVoice_Release(engine::SoundVoice* voice, std::int32_t mode) {
    (void)voice;
    (void)mode;
    MA_PENDING(0x00030340, "SoundVoice::Release");
}

// --- E11/E12 -----------------------------------------------------------------------

void FxNode_SetEmissionRate(engine::SceneNode* effect, float rate) {
    (void)effect;
    (void)rate;
    MA_PENDING(0x0020e440, "mgFX::SceneNode::SetEmissionRate");
}

X87 FxNode_GetEmissionRate(engine::SceneNode* effect) {
    (void)effect;
    MA_PENDING(0x0020e4a0, "mgFX::SceneNode::GetEmissionRate");
    return 0.0;
}

void FxNode_SetDriftVelocity(engine::SceneNode* effect, const Vec3& velocity) {
    (void)effect;
    (void)velocity;
    MA_PENDING(0x0020e3f0, "mgFX::SceneNode::SetDriftVelocity");
}

void FxNode_MarkStopped(engine::SceneNode* effect) {
    (void)effect;
    MA_PENDING(0x0020e500, "mgFX::SceneNode::MarkStopped");
}

bool FxNode_IsFinished(engine::SceneNode* effect) {
    (void)effect;
    MA_PENDING(0x0020e510, "mgFX::SceneNode::IsFinished");
    return false;
}

void FxNode_Start(engine::SceneNode* effect) {
    (void)effect;
    MA_PENDING(0x0020e340, "mgFX::SceneNode::Start");
}

void FxNode_TriggerEvent(engine::SceneNode* effect, std::int32_t event) {
    (void)effect;
    (void)event;
    MA_PENDING(0x0020e330, "mgFX::SceneNode::TriggerEvent");
}

FxSequencer* FxNode_sequencer(engine::SceneNode* effect) {
    (void)effect;
    MA_PENDING(0x0020ea10, "mgFX::SceneNode +0x16c (the sequencer)");
    return nullptr;
}

void FxNode_setRainIntensity(engine::SceneNode* effect, float intensity) {
    (void)effect;
    (void)intensity;
    MA_PENDING(0x0020ea10, "mgFX::SceneNode +0x190 (the rain intensity)");
}

FxEmitter* FxSequencer_GetEmitter(FxSequencer* sequencer, std::int32_t index) {
    (void)sequencer;
    (void)index;
    MA_PENDING(0x0005cf90, "mgFX::Sequencer::GetEmitter");
    return nullptr;
}

void FxEmitter_SetAlphaOverride(FxEmitter* emitter, float alpha) {
    (void)emitter;
    (void)alpha;
    MA_PENDING(0x002105b0, "mgFX::Emitter::SetAlphaOverride");
}

// --- E08/E04/E05 -------------------------------------------------------------------

std::int32_t Object3D_meshCount(engine::SceneNode* node) {
    (void)node;
    MA_PENDING(0x00054eb0, "Object3D +0x168 (the mesh list)");
    return 0;
}

MeshResource* Object3D_GetMesh(engine::SceneNode* node, std::int32_t index) {
    (void)node;
    (void)index;
    MA_PENDING(0x00054310, "Object3D::GetMesh");
    return nullptr;
}

MeshPart* Mesh_part(MeshResource* mesh) {
    (void)mesh;
    MA_PENDING(0x00041360, "mgMesh slot 8 (+0x20)");
    return nullptr;
}

void Mesh_SetVertexShader(MeshResource* mesh, VertexShaderRef* shader) {
    (void)mesh;
    (void)shader;
    MA_PENDING(0x000415a0, "mgMesh slot 7 (+0x1c, SetVertexShader)");
}

void MeshPart_Release(MeshPart* part) {
    (void)part;
    MA_PENDING(0x00041360, "mgMesh +0x2c resource slot 9 (+0x24, Release)");
}

Material* Mesh_material(MeshResource* mesh) {
    (void)mesh;
    MA_PENDING(0x000413c0, "mgMesh slot 10 (+0x28, the material)");
    return nullptr;
}

std::array<std::uint8_t, 4> Material_diffuse(Material* material) {
    (void)material;
    MA_PENDING(0x0003c840, "mgMaterial slot 9 (+0x24, the diffuse colour)");
    return {0, 0, 0, 0xff};
}

void Material_Release(Material* material) {
    (void)material;
    MA_PENDING(0x0003c500, "mgMaterial slot 14 (+0x38, Release)");
}

void Mesh_Release(MeshResource* mesh) {
    (void)mesh;
    MA_PENDING(0x0003c500, "mgMesh slot 29 (+0x74, Release)");
}

} // namespace ma::game::pendingG22
