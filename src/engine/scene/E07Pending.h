#pragma once

// Unit E07's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's body (or
// its callers' calls) with the real call and deletes it; search for
// "MA_PENDING(0x<address>".
//
// Calls through other units' vtables (the volumes, the spatial database, the
// renderer and its light) are stubbed the same way, cited with the slot.

#include "core/Math.h"
#include "engine/scene/SceneTypes.h"

#include <cstdint>
#include <list>

namespace ma::engine {

class SceneMgr;
class SceneNode;
struct SceneQuery;
struct SceneQueryResult;

namespace pending {

// --- E01: memory ---------------------------------------------------------------
// MA 0x0001e220 Mem::CreateHeap(maxSize, name, &heap), then heap+0x84 |= flags.
MemHeap* memCreateHeap(std::uint32_t maxSize, const char* name, std::uint32_t flags);
// MA 0x00021f40 FrameHashTable::Get (around the file opens of LoadNodeFile).
void frameHashTableGet();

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

// --- E08: scene rendering and queries --------------------------------------------------
// MA 0x0004f8e0 SceneRenderer::SceneRenderer(sceneMgr, renderer); nullptr
// while pending.
SceneRenderer* sceneRendererCreate(SceneMgr* sceneMgr, mgD3DRenderer* renderer);
// MA 0x0004f9b0 SceneRenderer::~SceneRenderer, then operator delete.
void sceneRendererDestroy(SceneRenderer* renderer);
// MA 0x0004ebc0, 0x0004ebd0, 0x0004ec10, 0x0004f050, 0x0004f030,
// 0x0004ec30, 0x0004ec40: the SceneRenderer settings SceneMgr forwards.
void sceneRendererSetShadowsEnabled(SceneRenderer* renderer, bool enabled);
bool sceneRendererSetShadowMode(SceneRenderer* renderer, std::int32_t mode, bool flag);
bool sceneRendererSetShadowDistances(SceneRenderer* renderer, float a, float b);
bool sceneRendererSetShadowColor(SceneRenderer* renderer, const std::uint8_t* rgba);
bool sceneRendererAreShadowsActive(SceneRenderer* renderer);
void sceneRendererSetLightmapPassEnabled(SceneRenderer* renderer, bool enabled);
void sceneRendererSetHelper(SceneRenderer* renderer, void* helper);
// MA 0x0021b390 (an /OPT:ICF setter of +0x20, owned by unit E17), called on
// the SceneRenderer.
bool setFloatAt20(SceneRenderer* renderer, float value);
// MA 0x00050080 SceneRenderer::RenderView(root, sds, camera)
void sceneRendererRenderView(SceneRenderer* renderer, SceneNode* root, Sds* sds, SceneNode* camera);
// MA 0x000516a0 and MA 0x00051e00: the query objects of SceneMgr +0x18 and
// +0x1c (sds, root); nullptr while pending.
SceneCollisionQuery* sceneCollisionQueryCreate(Sds* sds, SceneNode* root);
SceneRayQuery* sceneRayQueryCreate(Sds* sds, SceneNode* root);
// Their destructor (MA 0x0004bb10, the vector member's) and operator delete.
void sceneCollisionQueryDestroy(SceneCollisionQuery* query);
void sceneRayQueryDestroy(SceneRayQuery* query);
// MA 0x00051c00 and MA 0x00051bb0 on SceneMgr +0x18 (argument shapes as the
// callers pass them).
std::int32_t sceneCollisionQueryRunA(SceneCollisionQuery* query, void* a, void* b);
void sceneCollisionQueryRunB(SceneCollisionQuery* query, void* a, void* b);
// MA 0x00051cf0 and MA 0x00051ec0 on SceneMgr +0x1c: the ray query (the
// nearest hit) and the query collecting every hit.
bool sceneRayQueryRun(SceneRayQuery* query, const SceneQuery& q, SceneQueryResult& result);
bool sceneRayQueryRunAll(SceneRayQuery* query, const SceneQuery& q, std::list<SceneQueryResult>& results);
// MA 0x00051f70 SceneQuery::InitRay: a ray query (type 2) from `ray`
// (origin, direction) of `length`.
void sceneQueryInitRay(SceneQuery& query, const Vec3 (&ray)[2], float length);
// MA 0x00054eb0 Object3D::Object3D(renderer) in a 0x180-byte node; nullptr
// while pending.
SceneNode* object3DCreate(mgD3DRenderer* renderer);
// MA 0x00055450 Object3D::AddMesh(mesh, true)
bool object3DAddMesh(SceneNode* node, void* mesh, bool flag);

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

// --- E18: volumes, spheres, frustum, spatial database ------------------------------------
// MA 0x001fa8d0 SphereVolume::SphereVolumeDefault
void sphereVolumeConstructDefault(NodeSphereVolume& volume);
// MA 0x001fa7a0: Sphere::Merge of the world spheres.
void sphereVolumeMerge(NodeSphereVolume& volume, const NodeSphereVolume& other);
// MA 0x001fac70 Sphere::Set
void sphereSet(BoundingSphere& sphere, const Vec3& center, float radius);
// MA 0x001f8f00: the ray (origin, dir) against the sphere: 0 no hit, 1 hit
// from outside, 2 the origin inside; *t the distance, *normal (when given)
// the unit normal at the hit.
std::int32_t raySphereIntersect(const Vec3 (&ray)[2], const BoundingSphere& sphere, float* t, Vec3* normal);
// MA 0x001f9490 Frustum::ClassifySphere
std::int32_t frustumClassifySphere(const Frustum& frustum, const BoundingSphere& sphere);
// Volume::operator new (MA 0x0004c750, this unit's: volumeOperatorNew in
// engine/scene/VolumeHeap.h) and the constructors: MA 0x001fa7c0
// SphereVolume::SphereVolume, MA 0x001fb320 OBBVolume::OBBVolume, MA
// 0x001f8a80 CompoundVolume::CompoundVolume. nullptr while pending.
Volume* sphereVolumeCreate(const BoundingSphere& sphere);
Volume* obbVolumeCreate(const Obb& box);
Volume* compoundVolumeCreate();
// MA 0x001f8bd0 CompoundVolume::Add
void compoundVolumeAdd(Volume* compound, Volume* part);
// MA 0x001f8830 (core's in the plan, but CompoundVolume's): part i, or
// nullptr past the end; and the number of parts (+0x14..+0x18).
Volume* compoundVolumePart(Volume* compound, std::int32_t index);
std::int32_t compoundVolumePartCount(Volume* compound);
// Volume slot 0 with 1: the scalar deleting destructor.
void volumeDestroy(Volume* volume);
// Volume slot 1: a copy (the argument is 0 at every call of this unit).
Volume* volumeClone(Volume* volume, std::int32_t arg);
// Volume slot 2: the world copy and the bounding sphere through `world`.
void volumeTransform(Volume* volume, const Mat44& world);
// The volume's bounding sphere (+0x04..+0x10).
BoundingSphere volumeSphere(Volume* volume);
// Volume slot 3: its kind.
VolumeKind volumeKind(Volume* volume);
// Volume slot 5: the ray (origin, dir) against the volume, as
// raySphereIntersect; *point (when given) the detail.
std::int32_t volumeIntersect(Volume* volume, const Vec3 (&ray)[2], float* t, Vec3* point);
// OBBVolume's world box (+0x14) through its vtable slot 0, MA 0x001f71e0
// (core's, not ported yet): its eight corners.
void obbVolumeCorners(Volume* obb, Vec3 (&corners)[8]);
// MA 0x002032e0 DummySDS::DummySDS (8 bytes); nullptr while pending.
Sds* dummySdsCreate();
// Sds slot 0 with 1, slot 1 Insert(object, &centre, radius, flags), slot 2
// Remove(handle), slot 3 Update(handle, &centre, radius).
void sdsDestroy(Sds* sds);
SdsHandle sdsInsert(Sds* sds, SceneNode* node, const Vec3& center, float radius, std::uint32_t flags);
bool sdsRemove(Sds* sds, SdsHandle handle);
bool sdsUpdate(Sds* sds, SdsHandle handle, const Vec3& center, float radius);

} // namespace pending
} // namespace ma::engine
