// Unit E07's pending stubs (engine/scene/E07Pending.h). Calls through a
// vtable cite the implementation the game uses (mgD3DRenderer,
// mgD3DDirectionalLight) and say which slot.
#include "engine/scene/E07Pending.h"

#include "core/Pending.h"

namespace ma::engine::pending {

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

// --- core -----------------------------------------------------------------------------

void obbVolumeCorners(const OBBVolume& obb, Vec3 (&corners)[8]) {
    (void)obb;
    (void)corners;
    MA_PENDING(0x001f71e0, "OBB corner points (box vtable slot 0)");
}

} // namespace ma::engine::pending
