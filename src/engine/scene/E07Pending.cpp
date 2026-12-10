// Unit E07's pending stubs (engine/scene/E07Pending.h). Calls through a
// vtable cite the implementation the game uses (mgD3DRenderer,
// mgD3DDirectionalLight) and say which slot.
#include "engine/scene/E07Pending.h"

#include "core/Pending.h"

namespace ma::engine::pending {

// --- E05 -----------------------------------------------------------------------------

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

bool cameraNodeIsActive(SceneNode* camera) {
    (void)camera;
    MA_PENDING(0x00056c90, "CameraNode +0x16c (active)");
    return false;
}

// --- core -----------------------------------------------------------------------------

void obbVolumeCorners(const OBBVolume& obb, Vec3 (&corners)[8]) {
    (void)obb;
    (void)corners;
    MA_PENDING(0x001f71e0, "OBB corner points (box vtable slot 0)");
}

} // namespace ma::engine::pending
