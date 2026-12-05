#pragma once

// Unit E08's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's body (or
// its callers' calls) with the real call and deletes it; search for
// "MA_PENDING(0x<address>".
//
// Calls through other units' vtables cite the implementation the game uses
// and the slot. The stubs E07 already has for the same targets (the
// renderer's SetWorldMatrix, MaterialRenderState's constructor, the sprite
// batch) are E07's (engine/scene/E07Pending.h) and are called from there.

#include "core/Math.h"
#include "engine/scene/SceneTypes.h"

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ma::engine {

struct Frustum;
class SceneNode;

namespace pending {

// --- E03: the renderer (mgD3DRenderer, vtable 0x2e9e80) ------------------------------------
// MA 0x00033620 Renderer::Get: the renderer singleton.
mgD3DRenderer* rendererGet();
// slot +0x24 (MA 0x00033970): a mesh resource by name, AddRef'd into *out.
bool rendererFindResource(mgD3DRenderer* renderer, std::string_view name, mgMesh** out);
// slot +0x34 (MA 0x00033ad0): a new material of `type` into *out.
bool rendererCreateMaterial(mgD3DRenderer* renderer, std::int32_t type, mgMaterial** out);
// slot +0x54 (MA 0x00033890): Clear(flags: 1 colour, 2 Z, 4 stencil, colour, z, stencil).
void rendererClear(mgD3DRenderer* renderer, std::uint32_t flags, std::uint32_t color, float z,
                   std::uint32_t stencil);
// slot +0x60 (MA 0x00033900): SetRenderMode(1 colour writes, 2 Z writes, 3 stencil, on).
void rendererSetRenderMode(mgD3DRenderer* renderer, std::int32_t kind, bool on);
// slot +0x64 (MA 0x00033910): Enable(1 alpha test, 2 Z, 3 stencil, on).
void rendererEnable(mgD3DRenderer* renderer, std::int32_t kind, bool on);
// slot +0x68 (MA 0x00033920): SetCompareFunc(1 alpha, 2 Z, 3 stencil, func: 0 always, 1 never,
// 2 less, 3 less-equal, 4 greater, 5 greater-equal, 6 not-equal).
void rendererSetCompareFunc(mgD3DRenderer* renderer, std::int32_t kind, std::int32_t func);
// slot +0x6c (MA 0x00033930): SetStencilOps(pass, fail, ref), ops 0 keep, 1 replace, 2 incr, 3 decr.
void rendererSetStencilOps(mgD3DRenderer* renderer, std::int32_t pass, std::int32_t fail, std::int32_t ref);
// slot +0x7c (MA 0x00034e20): DrawMesh with the node's render state.
void rendererDrawMeshWithState(mgD3DRenderer* renderer, mgMesh* mesh, const MaterialRenderState& state);
// slot +0x80 (MA 0x00034de0): DrawMesh.
void rendererDrawMesh(mgD3DRenderer* renderer, mgMesh* mesh);
// slot +0xb8 (MA 0x00033aa0): the renderer's helper material, AddRef'd.
mgMaterial* rendererHelperMaterial(mgD3DRenderer* renderer);
// slot +0xd0 (MA 0x00034350): SetCullMode(0 none, 1 clockwise, 2 counter-clockwise).
void rendererSetCullMode(mgD3DRenderer* renderer, std::int32_t mode);
// slot +0xd8 (MA 0x00034390): SetZBias.
void rendererSetZBias(mgD3DRenderer* renderer, float bias);

// --- E03: the camera (mgD3DCamera, vtable 0x2ea0e0) ------------------------------------------
// slot 9 (MA 0x00037b40): near (+0x80), far (+0x84) and field of view (+0x88).
void d3dCameraNearFarFov(mgD3DCamera* camera, float* nearPlane, float* farPlane, float* fov);
// slot 10 (MA 0x00037b70): the viewport (x, y, width, height).
void d3dCameraViewport(mgD3DCamera* camera, std::int32_t (&rect)[4]);
// slot 11 (MA 0x00037bb0): the view frustum (+0xa4). While pending, a frustum
// of zero planes, which every bounding sphere intersects.
const Frustum& d3dCameraFrustum(mgD3DCamera* camera);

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
VertexShader* shadowVolumeShaderCreate(std::int32_t param);
// MA 0x00058f40 LightmapPassShader::LightmapPassShader in a 0x14-byte block;
// nullptr while pending.
VertexShader* lightmapPassShaderCreate();
// MA 0x000593f0 (unnamed): the shadow shader's light direction (+0x10),
// normalized.
void shadowVolumeShaderSetLightDir(VertexShader* shader, const Vec3& dir);
// The shadow shader's fields +0x1c (extrusion length), +0x20 (the caster's
// radius) and +0x24 (the volume's opacity), set by /OPT:ICF setter bodies
// (MA 0x00070b40, 0x00027ba0, 0x0021b0c0).
void shadowVolumeShaderSetExtrusion(VertexShader* shader, float length);
void shadowVolumeShaderSetRadius(VertexShader* shader, float radius);
void shadowVolumeShaderSetAlpha(VertexShader* shader, float alpha);
// MA 0x00058fb0 LightmapPassShader::SetFVF
void lightmapPassShaderSetFvf(VertexShader* shader, std::uint32_t fvf);
// MA 0x00058ff0 LightmapPassShader::SetWorldSize (static: MA 0x003683e0,
// 0x003683dc).
void lightmapPassShaderSetWorldSize(float a, float b);
// The shaders' reference count (their vtable slots 1-3, the shared bodies
// MA 0x0006b910, 0x0002d770, 0x0002d780 of the ref-counted resource).
std::int32_t vertexShaderRefCount(VertexShader* shader);
void vertexShaderAddRef(VertexShader* shader);
void vertexShaderRelease(VertexShader* shader);

// --- E04: meshes and their vertex and index data (vtable 0x2eb168) -----------------------------
// slot 1 (MA 0x00041260): a copy of the mesh into *out.
void meshClone(mgMesh* mesh, mgMesh** out);
// slots 6, 7 (MA 0x00041330, 0x000415a0): set the material, the vertex shader.
void meshSetMaterial(mgMesh* mesh, mgMaterial* material);
void meshSetVertexShader(mgMesh* mesh, VertexShader* shader);
// slots 8, 9, 10, 11 (MA 0x00041360, 0x00041390, 0x000413c0, 0x00041500):
// the vertex data, index data, material and vertex shader, AddRef'd.
VertexData* meshVertexData(mgMesh* mesh);
IndexData* meshIndexData(mgMesh* mesh);
mgMaterial* meshMaterial(mgMesh* mesh);
VertexShader* meshVertexShader(mgMesh* mesh);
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
void materialSetRenderState(mgMaterial* material, const MaterialRenderState& state);
const MaterialRenderState* materialRenderState(mgMaterial* material);
void materialSetColor(mgMaterial* material, const std::uint8_t* bgra);
// slots 12, 13, 14 (MA 0x0003c4e0, 0x0003c4f0, 0x0003c500): the reference
// count, AddRef, Release.
std::int32_t materialRefCount(mgMaterial* material);
void materialAddRef(mgMaterial* material);
void materialRelease(mgMaterial* material);
// MA 0x0003d550 (unnamed): MaterialRenderState's reset after its constructor.
void materialRenderStateReset(MaterialRenderState& state);

// --- E06 and G01: the 2D layer and the debug drawing -------------------------------------------
// MA 0x00047a20 Sprite2DMgr::DrawRect(rect, colour, material) on the sprite
// batch (E07's spriteBatchGet).
void sprite2DMgrDrawRect(void* batch, const std::int32_t (&rect)[4], const std::uint8_t* bgra,
                         mgMaterial* material);
// MA 0x00011900 RenderHelper::Get: the debug drawing helper.
void* renderHelperGet();
// MA 0x0004a490 and MA 0x0004aea0: the helper draws a box, a sphere (with
// `segments` segments).
void renderHelperDrawObb(void* helper, const Obb& box, const std::uint8_t* bgra);
void renderHelperDrawSphere(void* helper, const Vec3& center, float radius, std::int32_t segments,
                            const std::uint8_t* bgra);

} // namespace pending
} // namespace ma::engine
