#pragma once

// Unit E07's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's body (or
// its callers' calls) with the real call and deletes it; search for
// "MA_PENDING(0x<address>".
//
// Calls through other units' vtables (the renderer and its light) are
// stubbed the same way, cited with the slot.

#include "core/Math.h"
#include "engine/scene/SceneTypes.h"

#include <cstdint>

namespace ma::engine {

class OBBVolume;
class SceneNode;

namespace pending {

// --- E03/E05: the renderer and its lights ----------------------------------------------
// mgD3DRenderer slot +0x98: makes the global directional light.
bool rendererCreateDirectionalLight(mgD3DRenderer* renderer, D3DLight** light);
// mgD3DRenderer slot +0xac: frees a light.
void rendererDestroyLight(mgD3DRenderer* renderer, D3DLight* light);
// mgD3DRenderer slot +0x74: SetWorldMatrix.
void rendererSetWorldMatrix(mgD3DRenderer* renderer, const Mat44& world);
// mgD3DRenderer slots +0xc0 SetFogEnable and +0xc4 SetFog(colour, start, end).
void rendererSetFogEnable(mgD3DRenderer* renderer, bool enable);
void rendererSetFog(mgD3DRenderer* renderer, const std::uint32_t* color, float start, float end);
// The light's slots +0x08 Enable, +0x10 SetColor, +0x14 GetColor.
void lightEnable(D3DLight* light, bool enable);
void lightSetColor(D3DLight* light, const std::uint32_t* color);
void lightGetColor(D3DLight* light, std::uint32_t* color);
// MA 0x0003d530 MaterialRenderState::MaterialRenderState
void materialRenderStateConstruct(MaterialRenderState& state);
// MA 0x0003d570 MaterialRenderState::Merge: state takes over what `own`
// overrides.
void materialRenderStateMerge(MaterialRenderState& state, const MaterialRenderState& own);

// --- E06/G01: the sprite batch ---------------------------------------------------------
// MA 0x000111d0 SpriteBatch::Get
void* spriteBatchGet();
// MA 0x00048bf0 (the batch takes the renderer) and MA 0x00048e50 (lets it go)
void spriteBatchAttach(void* batch, mgD3DRenderer* renderer);
void spriteBatchDetach(void* batch);

// --- E10: the node types and the animation manager ------------------------------------
// MA 0x00050f50 AnimationMgr::AnimationMgr (0x68 bytes); nullptr while pending.
AnimationMgr* animationMgrCreate();
// MA 0x00051330 AnimationMgr::InitGranny, MA 0x00051370 ShutdownGranny.
bool animationMgrInitGranny(AnimationMgr* mgr);
void animationMgrShutdownGranny(AnimationMgr* mgr);
// AnimationMgr slot 0 with 1 (scalar deleting destructor).
void animationMgrDestroy(AnimationMgr* mgr);
// The node classes' constructors in their heap blocks (SceneNodeFactory);
// nullptr while pending.
SceneNode* animNodeCreate(AnimationMgr* mgr);                   // MA 0x00053150, 0x1a0 bytes
SceneNode* cameraNodeCreate(mgD3DRenderer* renderer);           // MA 0x00056c90, 0x180 bytes
SceneNode* directionalLightNodeCreate(mgD3DRenderer* renderer); // MA 0x00056f80, 0x190 bytes
SceneNode* pointLightNodeCreate(mgD3DRenderer* renderer);       // MA 0x000572b0, 0x190 bytes
SceneNode* spotLightNodeCreate(mgD3DRenderer* renderer);        // MA 0x00057690, 0x190 bytes
SceneNode* fakeLightNodeCreate(mgD3DRenderer* renderer);        // MA 0x00057880, 0x190 bytes
SceneNode* switchLodNodeCreate();                               // MA 0x00057de0, 0x190 bytes
SceneNode* switchNodeCreate();                                  // MA 0x000581b0, 0x170 bytes
SceneNode* facingNodeCreate(mgD3DRenderer* renderer);           // MA 0x000582e0, 0x190 bytes
// CameraNode +0x16c: the view is active (drawn by SceneMgr::Render).
bool cameraNodeIsActive(SceneNode* camera);
// LightNode slot 49 (+0xc4): CreateLight.
bool lightNodeCreateLight(SceneNode* light);

// --- core: the box classes' corner points ------------------------------------------
// The world box of an OBBVolume (+0x14) through its vtable slot 0, MA
// 0x001f71e0 (core's, not ported yet): its eight corners. Leaves them as
// they are while pending.
void obbVolumeCorners(const OBBVolume& obb, Vec3 (&corners)[8]);

} // namespace pending
} // namespace ma::engine
