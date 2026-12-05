#pragma once

// Unit E08's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's body (or
// its callers' calls) with the real call and deletes it; search for
// "MA_PENDING(0x<address>".
//
// Calls through other units' vtables cite the implementation the game uses
// and the slot. The stubs E07 already has for the same targets
// (MaterialRenderState's constructor, the sprite batch) are E07's
// (engine/scene/E07Pending.h) and are called from there. The renderer and
// its camera (unit E03) are called directly.

#include "core/Math.h"
#include "engine/scene/SceneTypes.h"

#include <cstddef>
#include <cstdint>

namespace ma::engine {

class SceneNode;

namespace pending {

// --- E10: camera and light nodes -------------------------------------------------------
// CameraNode +0x168 (constructor MA 0x00056c90): its mgD3DCamera.
mgD3DCamera* cameraNodeD3DCamera(SceneNode* camera);
// CameraNode slot 47 (+0xbc, MA 0x00056790 CameraNode::BeginView) and slot 48
// (+0xc0, MA 0x00056900 CameraNode::EndView).
void cameraNodeBeginView(SceneNode* camera);
void cameraNodeEndView(SceneNode* camera);
// LightNode slot 47 (+0xbc): the light's kind (2 directional, 3 point, 4
// spot, 5 fake; DirectionalLightNode's is MA 0x001f8680). 0 while pending.
std::int32_t lightNodeKind(SceneNode* light);
// LightNode slot 48 (+0xc0, MA 0x0005bea0 LightNode::SetOn).
void lightNodeSetOn(SceneNode* light, bool on);

// --- E10: the shadow-volume and lightmap-pass vertex shaders ----------------------------------
// MA 0x000592b0 ShadowVolumeShader::ShadowVolumeShader(param) in a 0x28-byte
// block of the "GraphRend\VertexShaders" heap; nullptr while pending.
VertexShaderRef* shadowVolumeShaderCreate(std::int32_t param);
// MA 0x00058f40 LightmapPassShader::LightmapPassShader in a 0x14-byte block;
// nullptr while pending.
VertexShaderRef* lightmapPassShaderCreate();
// MA 0x000593f0 (unnamed): the shadow shader's light direction (+0x10),
// normalized.
void shadowVolumeShaderSetLightDir(VertexShaderRef* shader, const Vec3& dir);
// The shadow shader's fields +0x1c (extrusion length), +0x20 (the caster's
// radius) and +0x24 (the volume's opacity), set by /OPT:ICF setter bodies
// (MA 0x00070b40, 0x00027ba0, 0x0021b0c0).
void shadowVolumeShaderSetExtrusion(VertexShaderRef* shader, float length);
void shadowVolumeShaderSetRadius(VertexShaderRef* shader, float radius);
void shadowVolumeShaderSetAlpha(VertexShaderRef* shader, float alpha);
// MA 0x00058fb0 LightmapPassShader::SetFVF
void lightmapPassShaderSetFvf(VertexShaderRef* shader, std::uint32_t fvf);
// MA 0x00058ff0 LightmapPassShader::SetWorldSize (static: MA 0x003683e0,
// 0x003683dc).
void lightmapPassShaderSetWorldSize(float a, float b);
// The shaders' reference count (their vtable slots 1-3, the shared bodies
// MA 0x0006b910, 0x0002d770, 0x0002d780 of the ref-counted resource).
std::int32_t vertexShaderRefCount(VertexShaderRef* shader);
void vertexShaderAddRef(VertexShaderRef* shader);
void vertexShaderRelease(VertexShaderRef* shader);

// --- E04: meshes and their vertex and index data (vtable 0x2eb168) -----------------------------
// slot 1 (MA 0x00041260): a copy of the mesh into *out.
void meshClone(mgMesh* mesh, mgMesh** out);
// slots 6, 7 (MA 0x00041330, 0x000415a0): set the material, the vertex shader.
void meshSetMaterial(mgMesh* mesh, mgMaterialBase* material);
void meshSetVertexShader(mgMesh* mesh, VertexShaderRef* shader);
// slots 8, 9, 10, 11 (MA 0x00041360, 0x00041390, 0x000413c0, 0x00041500):
// the vertex data, index data, material and vertex shader, AddRef'd.
VertexData* meshVertexData(mgMesh* mesh);
IndexData* meshIndexData(mgMesh* mesh);
mgMaterialBase* meshMaterial(mgMesh* mesh);
VertexShaderRef* meshVertexShader(mgMesh* mesh);
// slot 16 (MA 0x00041430): the local bounding box (min, max); left as given
// while pending.
void meshBounds(mgMesh* mesh, Vec3& min, Vec3& max);
// slots 17, 21, 25 (MA 0x00041450, 0x000414a0, the classes' own): the vertex
// count, the index count, the primitive count.
std::int32_t meshVertexCount(mgMesh* mesh);
std::int32_t meshIndexCount(mgMesh* mesh);
std::int32_t meshPrimitiveCount(mgMesh* mesh);
// slots 28, 29 (MA 0x0003c4f0, 0x0003c500): AddRef, Release.
void meshAddRef(mgMesh* mesh);
void meshRelease(mgMesh* mesh);
// slot 30 (MA 0x000411f0): whether a copy of the node needs its own copy of
// the mesh.
bool meshCopiesOnClone(mgMesh* mesh);
// VertexData (vtable 0x2eaf9c) slots 2, 3, 4, 6, 9 (MA 0x000402a0 Lock,
// 0x000402d0 Unlock, 0x0002fbb0 the FVF, 0x0006d530 the stride, 0x0003c500
// Release).
const std::byte* vertexDataLock(VertexData* data, std::uint32_t flags);
void vertexDataUnlock(VertexData* data);
std::uint32_t vertexDataFvf(VertexData* data);
std::int32_t vertexDataStride(VertexData* data);
void vertexDataRelease(VertexData* data);
// IndexData (vtable 0x2eb090) slots 3, 4, 7 (MA 0x00040c60 Lock, 0x00040c80
// Unlock, 0x0003c500 Release).
const std::uint16_t* indexDataLock(IndexData* data);
void indexDataUnlock(IndexData* data);
void indexDataRelease(IndexData* data);

// --- E05: materials (mgMaterial, vtable 0x2ea908) and their render state ----------------------
// slots 4, 5, 6 (MA 0x0003c720, 0x0003c550, 0x0003c5c0): set and get the
// render state, set the colour (B, G, R, A bytes).
void materialSetRenderState(mgMaterialBase* material, const MaterialRenderState& state);
const MaterialRenderState* materialRenderState(mgMaterialBase* material);
void materialSetColor(mgMaterialBase* material, const std::uint8_t* bgra);
// slots 12, 13, 14 (MA 0x0003c4e0, 0x0003c4f0, 0x0003c500): the reference
// count, AddRef, Release.
std::int32_t materialRefCount(mgMaterialBase* material);
void materialAddRef(mgMaterialBase* material);
void materialRelease(mgMaterialBase* material);
// MA 0x0003d550 (unnamed): MaterialRenderState's reset after its constructor.
void materialRenderStateReset(MaterialRenderState& state);

// --- E06 and G01: the 2D layer and the debug drawing -------------------------------------------
// MA 0x00047a20 Sprite2DMgr::DrawRect(rect, colour, material) on the sprite
// batch (E07's spriteBatchGet).
void sprite2DMgrDrawRect(void* batch, const std::int32_t (&rect)[4], const std::uint8_t* bgra,
                         mgMaterialBase* material);
// MA 0x00011900 RenderHelper::Get: the debug drawing helper.
void* renderHelperGet();
// MA 0x0004a490 and MA 0x0004aea0: the helper draws a box, a sphere (with
// `segments` segments).
void renderHelperDrawObb(void* helper, const Obb& box, const std::uint8_t* bgra);
void renderHelperDrawSphere(void* helper, const Vec3& center, float radius, std::int32_t segments,
                            const std::uint8_t* bgra);

} // namespace pending
} // namespace ma::engine
