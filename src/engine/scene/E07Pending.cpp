// Unit E07's pending stubs (engine/scene/E07Pending.h). Calls through a
// vtable cite the implementation the game uses (mgD3DRenderer,
// mgD3DDirectionalLight, LQTSDS, SphereVolume) and say which slot.
#include "engine/scene/E07Pending.h"

#include "core/Pending.h"

namespace ma::engine::pending {

// --- E01 -------------------------------------------------------------------------

MemHeap* memCreateHeap(std::uint32_t maxSize, const char* name, std::uint32_t flags) {
    (void)maxSize;
    (void)name;
    (void)flags;
    MA_PENDING(0x0001e220, "Mem::CreateHeap");
    return nullptr;
}

void frameHashTableGet() {
    MA_PENDING(0x00021f40, "FrameHashTable::Get");
}

// --- E03/E05 -----------------------------------------------------------------------

bool rendererCreateDirectionalLight(mgD3DRenderer* renderer, D3DLight** light) {
    (void)renderer;
    (void)light;
    MA_PENDING(0x000339a0, "mgD3DRenderer slot +0x98 (CreateDirectionalLight)");
    return false;
}

void rendererDestroyLight(mgD3DRenderer* renderer, D3DLight* light) {
    (void)renderer;
    (void)light;
    MA_PENDING(0x000339e0, "mgD3DRenderer slot +0xac (DestroyLight)");
}

void rendererSetWorldMatrix(mgD3DRenderer* renderer, const Mat44& world) {
    (void)renderer;
    (void)world;
    MA_PENDING(0x00034280, "mgD3DRenderer::SetWorldMatrix");
}

void rendererSetFogEnable(mgD3DRenderer* renderer, bool enable) {
    (void)renderer;
    (void)enable;
    MA_PENDING(0x00034d30, "mgD3DRenderer::SetFogEnable");
}

void rendererSetFog(mgD3DRenderer* renderer, const std::uint32_t* color, float start, float end) {
    (void)renderer;
    (void)color;
    (void)start;
    (void)end;
    MA_PENDING(0x00034d50, "mgD3DRenderer::SetFog");
}

void lightEnable(D3DLight* light, bool enable) {
    (void)light;
    (void)enable;
    MA_PENDING(0x0003db20, "mgD3DDirectionalLight slot +0x08 (Enable)");
}

void lightSetColor(D3DLight* light, const std::uint32_t* color) {
    (void)light;
    (void)color;
    MA_PENDING(0x0003db30, "mgD3DDirectionalLight slot +0x10 (SetColor)");
}

void lightGetColor(D3DLight* light, std::uint32_t* color) {
    (void)light;
    (void)color;
    MA_PENDING(0x0003d910, "mgD3DDirectionalLight slot +0x14 (GetColor)");
}

void materialRenderStateConstruct(MaterialRenderState& state) {
    (void)state;
    MA_PENDING(0x0003d530, "MaterialRenderState::MaterialRenderState");
}

void materialRenderStateMerge(MaterialRenderState& state, const MaterialRenderState& own) {
    (void)state;
    (void)own;
    MA_PENDING(0x0003d570, "MaterialRenderState::Merge");
}

// --- E06/G01 -----------------------------------------------------------------------

void* spriteBatchGet() {
    MA_PENDING(0x000111d0, "SpriteBatch::Get");
    return nullptr;
}

void spriteBatchAttach(void* batch, mgD3DRenderer* renderer) {
    (void)batch;
    (void)renderer;
    MA_PENDING(0x00048bf0, "SpriteBatch (attach renderer)");
}

void spriteBatchDetach(void* batch) {
    (void)batch;
    MA_PENDING(0x00048e50, "SpriteBatch (detach renderer)");
}

// --- E08 -----------------------------------------------------------------------------

SceneRenderer* sceneRendererCreate(SceneMgr* sceneMgr, mgD3DRenderer* renderer) {
    (void)sceneMgr;
    (void)renderer;
    MA_PENDING(0x0004f8e0, "SceneRenderer::SceneRenderer");
    return nullptr;
}

void sceneRendererDestroy(SceneRenderer* renderer) {
    (void)renderer;
    MA_PENDING(0x0004f9b0, "SceneRenderer::~SceneRenderer");
}

void sceneRendererSetShadowsEnabled(SceneRenderer* renderer, bool enabled) {
    (void)renderer;
    (void)enabled;
    MA_PENDING(0x0004ebc0, "SceneRenderer::SetShadowsEnabled");
}

bool sceneRendererSetShadowMode(SceneRenderer* renderer, std::int32_t mode, bool flag) {
    (void)renderer;
    (void)mode;
    (void)flag;
    MA_PENDING(0x0004ebd0, "SceneRenderer::SetShadowMode");
    return false;
}

bool sceneRendererSetShadowDistances(SceneRenderer* renderer, float a, float b) {
    (void)renderer;
    (void)a;
    (void)b;
    MA_PENDING(0x0004ec10, "SceneRenderer::SetShadowDistances");
    return false;
}

bool sceneRendererSetShadowColor(SceneRenderer* renderer, const std::uint8_t* rgba) {
    (void)renderer;
    (void)rgba;
    MA_PENDING(0x0004f050, "SceneRenderer::SetShadowColor");
    return false;
}

bool sceneRendererAreShadowsActive(SceneRenderer* renderer) {
    (void)renderer;
    MA_PENDING(0x0004f030, "SceneRenderer::AreShadowsActive");
    return false;
}

void sceneRendererSetLightmapPassEnabled(SceneRenderer* renderer, bool enabled) {
    (void)renderer;
    (void)enabled;
    MA_PENDING(0x0004ec30, "SceneRenderer::SetLightmapPassEnabled");
}

void sceneRendererSetHelper(SceneRenderer* renderer, void* helper) {
    (void)renderer;
    (void)helper;
    MA_PENDING(0x0004ec40, "SceneRenderer::SetHelper");
}

bool setFloatAt20(SceneRenderer* renderer, float value) {
    (void)renderer;
    (void)value;
    MA_PENDING(0x0021b390, "FUN_0021b390 (setter of +0x20)");
    return false;
}

void sceneRendererRenderView(SceneRenderer* renderer, SceneNode* root, Sds* sds, SceneNode* camera) {
    (void)renderer;
    (void)root;
    (void)sds;
    (void)camera;
    MA_PENDING(0x00050080, "SceneRenderer::RenderView");
}

SceneCollisionQuery* sceneCollisionQueryCreate(Sds* sds, SceneNode* root) {
    (void)sds;
    (void)root;
    MA_PENDING(0x000516a0, "SceneRayQuery::SceneRayQuery (SceneMgr +0x18)");
    return nullptr;
}

SceneRayQuery* sceneRayQueryCreate(Sds* sds, SceneNode* root) {
    (void)sds;
    (void)root;
    MA_PENDING(0x00051e00, "SceneSphereQuery::SceneSphereQuery (SceneMgr +0x1c)");
    return nullptr;
}

void sceneCollisionQueryDestroy(SceneCollisionQuery* query) {
    (void)query;
    MA_PENDING(0x0004bb10, "scene query destructor (SceneMgr +0x18)");
}

void sceneRayQueryDestroy(SceneRayQuery* query) {
    (void)query;
    MA_PENDING(0x0004bb10, "scene query destructor (SceneMgr +0x1c)");
}

std::int32_t sceneCollisionQueryRunA(SceneCollisionQuery* query, void* a, void* b) {
    (void)query;
    (void)a;
    (void)b;
    MA_PENDING(0x00051c00, "FUN_00051c00 (SceneMgr +0x18)");
    return 0;
}

void sceneCollisionQueryRunB(SceneCollisionQuery* query, void* a, void* b) {
    (void)query;
    (void)a;
    (void)b;
    MA_PENDING(0x00051bb0, "FUN_00051bb0 (SceneMgr +0x18)");
}

bool sceneRayQueryRun(SceneRayQuery* query, const SceneQuery& q, SceneQueryResult& result) {
    (void)query;
    (void)q;
    (void)result;
    MA_PENDING(0x00051cf0, "SceneRayQuery::Run");
    return false;
}

bool sceneRayQueryRunAll(SceneRayQuery* query, const SceneQuery& q, std::list<SceneQueryResult>& results) {
    (void)query;
    (void)q;
    (void)results;
    MA_PENDING(0x00051ec0, "SceneSphereQuery::Run");
    return false;
}

void sceneQueryInitRay(SceneQuery& query, const Vec3 (&ray)[2], float length) {
    (void)query;
    (void)ray;
    (void)length;
    MA_PENDING(0x00051f70, "SceneQuery::InitRay");
}

SceneNode* object3DCreate(mgD3DRenderer* renderer) {
    (void)renderer;
    MA_PENDING(0x00054eb0, "Object3D::Object3D");
    return nullptr;
}

bool object3DAddMesh(SceneNode* node, void* mesh, bool flag) {
    (void)node;
    (void)mesh;
    (void)flag;
    MA_PENDING(0x00055450, "Object3D::AddMesh");
    return false;
}

// --- E10 -----------------------------------------------------------------------------

AnimationMgr* animationMgrCreate() {
    MA_PENDING(0x00050f50, "AnimationMgr::AnimationMgr");
    return nullptr;
}

bool animationMgrInitGranny(AnimationMgr* mgr) {
    (void)mgr;
    MA_PENDING(0x00051330, "AnimationMgr::InitGranny");
    return false;
}

void animationMgrShutdownGranny(AnimationMgr* mgr) {
    (void)mgr;
    MA_PENDING(0x00051370, "AnimationMgr::ShutdownGranny");
}

void animationMgrDestroy(AnimationMgr* mgr) {
    (void)mgr;
    MA_PENDING(0x00051310, "AnimationMgr::`scalar deleting dtor'");
}

SceneNode* animNodeCreate(AnimationMgr* mgr) {
    (void)mgr;
    MA_PENDING(0x00053150, "AnimNode::AnimNode");
    return nullptr;
}

SceneNode* cameraNodeCreate(mgD3DRenderer* renderer) {
    (void)renderer;
    MA_PENDING(0x00056c90, "CameraNode::CameraNode");
    return nullptr;
}

SceneNode* directionalLightNodeCreate(mgD3DRenderer* renderer) {
    (void)renderer;
    MA_PENDING(0x00056f80, "DirectionalLightNode::DirectionalLightNode");
    return nullptr;
}

SceneNode* pointLightNodeCreate(mgD3DRenderer* renderer) {
    (void)renderer;
    MA_PENDING(0x000572b0, "PointLightNode::PointLightNode");
    return nullptr;
}

SceneNode* spotLightNodeCreate(mgD3DRenderer* renderer) {
    (void)renderer;
    MA_PENDING(0x00057690, "SpotLightNode::SpotLightNode");
    return nullptr;
}

SceneNode* fakeLightNodeCreate(mgD3DRenderer* renderer) {
    (void)renderer;
    MA_PENDING(0x00057880, "FakeLightNode::FakeLightNode");
    return nullptr;
}

SceneNode* switchLodNodeCreate() {
    MA_PENDING(0x00057de0, "SwitchLODNode::SwitchLODNode");
    return nullptr;
}

SceneNode* switchNodeCreate() {
    MA_PENDING(0x000581b0, "SwitchNode::SwitchNode");
    return nullptr;
}

SceneNode* facingNodeCreate(mgD3DRenderer* renderer) {
    (void)renderer;
    MA_PENDING(0x000582e0, "FacingNode::FacingNode");
    return nullptr;
}

bool cameraNodeIsActive(SceneNode* camera) {
    (void)camera;
    MA_PENDING(0x00056c90, "CameraNode +0x16c (active)");
    return false;
}

bool lightNodeCreateLight(SceneNode* light) {
    (void)light;
    MA_PENDING(0x00057150, "LightNode slot 49 (PointLightNode::CreateLight and the others)");
    return false;
}

// --- E18 -----------------------------------------------------------------------------

void sphereVolumeConstructDefault(NodeSphereVolume& volume) {
    (void)volume;
    MA_PENDING(0x001fa8d0, "SphereVolume::SphereVolumeDefault");
}

void sphereVolumeMerge(NodeSphereVolume& volume, const NodeSphereVolume& other) {
    (void)volume;
    (void)other;
    MA_PENDING(0x001fa7a0, "SphereVolume merge (Sphere::Merge)");
}

void sphereSet(BoundingSphere& sphere, const Vec3& center, float radius) {
    (void)sphere;
    (void)center;
    (void)radius;
    MA_PENDING(0x001fac70, "Sphere::Set");
}

std::int32_t raySphereIntersect(const Vec3 (&ray)[2], const BoundingSphere& sphere, float* t, Vec3* normal) {
    (void)ray;
    (void)sphere;
    (void)t;
    (void)normal;
    MA_PENDING(0x001f8f00, "FUN_001f8f00 (ray against sphere)");
    return 0;
}

std::int32_t frustumClassifySphere(const Frustum& frustum, const BoundingSphere& sphere) {
    (void)frustum;
    (void)sphere;
    MA_PENDING(0x001f9490, "Frustum::ClassifySphere");
    return 0;
}

Volume* sphereVolumeCreate(const BoundingSphere& sphere) {
    (void)sphere;
    MA_PENDING(0x001fa7c0, "SphereVolume::SphereVolume");
    return nullptr;
}

Volume* obbVolumeCreate(const Obb& box) {
    (void)box;
    MA_PENDING(0x001fb320, "OBBVolume::OBBVolume");
    return nullptr;
}

Volume* compoundVolumeCreate() {
    MA_PENDING(0x001f8a80, "CompoundVolume::CompoundVolume");
    return nullptr;
}

void compoundVolumeAdd(Volume* compound, Volume* part) {
    (void)compound;
    (void)part;
    MA_PENDING(0x001f8bd0, "CompoundVolume::Add");
}

Volume* compoundVolumePart(Volume* compound, std::int32_t index) {
    (void)compound;
    (void)index;
    MA_PENDING(0x001f8830, "FUN_001f8830 (CompoundVolume part)");
    return nullptr;
}

std::int32_t compoundVolumePartCount(Volume* compound) {
    (void)compound;
    MA_PENDING(0x001f8a80, "CompoundVolume part count (+0x14..+0x18)");
    return 0;
}

void volumeDestroy(Volume* volume) {
    (void)volume;
    MA_PENDING(0x001fa810, "Volume slot 0 (scalar deleting destructor)");
}

Volume* volumeClone(Volume* volume, std::int32_t arg) {
    (void)volume;
    (void)arg;
    MA_PENDING(0x001fa830, "Volume slot 1 (Clone)");
    return nullptr;
}

void volumeTransform(Volume* volume, const Mat44& world) {
    (void)volume;
    (void)world;
    MA_PENDING(0x001fa740, "Volume slot 2 (Transform)");
}

BoundingSphere volumeSphere(Volume* volume) {
    (void)volume;
    MA_PENDING(0x001fa7c0, "Volume bounding sphere (+0x04)");
    return {};
}

VolumeKind volumeKind(Volume* volume) {
    (void)volume;
    MA_PENDING(0x001fae00, "Volume slot 3 (kind)");
    return VolumeKind::Sphere;
}

std::int32_t volumeIntersect(Volume* volume, const Vec3 (&ray)[2], float* t, Vec3* point) {
    (void)volume;
    (void)ray;
    (void)t;
    (void)point;
    MA_PENDING(0x001fa780, "Volume slot 5 (Intersect)");
    return 0;
}

void obbVolumeCorners(Volume* obb, Vec3 (&corners)[8]) {
    (void)obb;
    (void)corners;
    MA_PENDING(0x001f71e0, "FUN_001f71e0 (OBB corners)");
}

Sds* dummySdsCreate() {
    MA_PENDING(0x002032e0, "DummySDS::DummySDS");
    return nullptr;
}

void sdsDestroy(Sds* sds) {
    (void)sds;
    MA_PENDING(0x00203900, "Sds slot 0 (scalar deleting destructor)");
}

SdsHandle sdsInsert(Sds* sds, SceneNode* node, const Vec3& center, float radius, std::uint32_t flags) {
    (void)sds;
    (void)node;
    (void)center;
    (void)radius;
    (void)flags;
    MA_PENDING(0x00203920, "Sds slot 1 (LQTSDS::Insert)");
    return nullptr;
}

bool sdsRemove(Sds* sds, SdsHandle handle) {
    (void)sds;
    (void)handle;
    MA_PENDING(0x00203590, "Sds slot 2 (LQTSDS::Remove)");
    return false;
}

bool sdsUpdate(Sds* sds, SdsHandle handle, const Vec3& center, float radius) {
    (void)sds;
    (void)handle;
    (void)center;
    (void)radius;
    MA_PENDING(0x002039e0, "Sds slot 3 (LQTSDS::Update)");
    return false;
}

} // namespace ma::engine::pending
