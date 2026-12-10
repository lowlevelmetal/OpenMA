#pragma once

// Unit E06's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value (false, null, 0); none dereferences the object it is given.
// The unit that ports a target replaces the stub's callers' calls with the
// real ones and deletes it; search for "MA_PENDING(0x<address>".
//
// Calls through other units' vtables cite the implementation the game uses
// and the slot. The renderer (unit E03), the materials' abstract slots
// (engine/render/mgMaterialBase.h) and the sound manager (E02) are called
// directly.
//
// Note for unit E04: the plan gives it MA 0x00046ce0-0x00047970, which are
// the sprite layer's internals (the four quad and line meshes the layers are
// filled with, the layers' fill, acquire and release, the rotated corners).
// Sprite2DLayer (engine/sprite/Sprite2DMgr.h) holds the state they work on.

#include "core/Geometry.h"

#include <cstdint>

namespace ma::engine {

struct MaterialRenderState;

class IndexList;
class Sprite2DLayer;
class Sprite2DMgr;
class VertexGroup;
class mgMaterialBase;
class mgMesh;

namespace e06pending {

// --- G01 ----------------------------------------------------------------------------------
// MA 0x000111d0 SpriteBatch::Get: the Sprite2DMgr singleton, made on first
// use. While pending: the one that exists (Sprite2DMgr::current()), not made.
Sprite2DMgr* spriteBatchGet();

// --- E04: the sprite layers' internals ------------------------------------------------------
// MA 0x00047690: `layer`'s capacity of meshes made by its factory, on its
// free list.
void layerFill(Sprite2DLayer& layer);
// MA 0x000476e0: the next free mesh of `layer`, moved to its used list
// (another made, or the oldest used one recycled, to keep the free list
// stocked). Null while pending.
mgMesh* layerAcquire(Sprite2DLayer& layer);
// MA 0x00047970: the used meshes back on the free list (MA 0x00047890), then
// every free mesh released (its slot 29).
void layerReleaseAll(Sprite2DLayer& layer);
// MA 0x00047180: the textured-line mesh of the sprite manager (+0x18). Null
// while pending.
mgMesh* makeLineMesh(Sprite2DMgr& manager);
// MA 0x00047470, 0x00047480, 0x00047490, 0x000474a0: the factories of the
// four layers (through MA 0x00046e20, 0x00046ce0, 0x00047350(0x28) and
// 0x00047260). Null while pending.
mgMesh* makeLayer0Mesh();
mgMesh* makeLayer1Mesh();
mgMesh* makeLayer2Mesh();
mgMesh* makeLayer3Mesh();
// MA 0x00046f60: the four corners of the rectangle `rect` (x, y, w, h)
// turned by `angle` radians about its centre, each x, y, 0, in the order
// top-right, top-left, bottom-right, bottom-left. While pending: unturned.
void rotatedRectCorners(const std::int32_t* rect, float angle, float* topRight, float* topLeft,
                        float* bottomRight, float* bottomLeft);

// --- E04: mesh and vertex-group slots ---------------------------------------------------------
// mgMesh (vtable 0x2eb168): +0x10 MA 0x000412b0 SetVertexGroup, +0x18 MA
// 0x00041330 SetMaterial, +0x20 MA 0x00041360 GetVertexGroup (a new
// reference), +0x28 MA 0x000413c0 GetMaterial (a new reference), +0x48 MA
// 0x00041460 (the vertex range drawn), +0x58 MA 0x000414b0 (the primitive
// range drawn), +0x74 MA 0x0003c500 (the release).
bool meshSetVertexGroup(mgMesh* mesh, VertexGroup* vertices);
bool meshSetMaterial(mgMesh* mesh, mgMaterialBase* material);
bool meshGetVertexGroup(mgMesh* mesh, VertexGroup** out);
bool meshGetMaterial(mgMesh* mesh, mgMaterialBase** out);
bool meshSetVertexRange(mgMesh* mesh, std::int32_t first, std::int32_t count);
bool meshSetPrimitiveRange(mgMesh* mesh, std::int32_t first, std::int32_t count);
void meshRelease(mgMesh* mesh);
// VertexGroup (vtable 0x2eaf9c): +0x08 MA 0x000402a0 Lock(flags), +0x0c MA
// 0x000402d0 Unlock, +0x14 MA 0x000c6eb0 (the vertex count), +0x24 MA
// 0x0003c500 (the release).
void* vertexGroupLock(VertexGroup* vertices, std::uint32_t flags);
void vertexGroupUnlock(VertexGroup* vertices);
std::int32_t vertexGroupCount(VertexGroup* vertices);
void vertexGroupRelease(VertexGroup* vertices);

// mgMesh +0x24 MA 0x00041390 GetIndexList (a new reference); IndexList
// (IndexData, vtable 0x2eb090): +0x0c MA 0x00040c60 Lock, +0x10 MA
// 0x00040c80 Unlock, +0x1c MA 0x0003c500 (the release).
bool meshGetIndexList(mgMesh* mesh, IndexList** out);
std::uint16_t* indexListLock(IndexList* indices);
void indexListUnlock(IndexList* indices);
void indexListRelease(IndexList* indices);

// --- E04: the mesh manager, where the renderer's wrapper cannot carry the call -------------
// MA 0x00039d10 MeshManager::CreateMesh(type, vertices, indices, material,
// out), behind the renderer's slot 8 (MA 0x00033980): its first argument is
// the mesh class (0 indexed triangles, 2 lines, 3 points, ...), which
// unit E03's slot 8 types as a name. Null while pending.
bool meshManagerCreateMesh(std::int32_t type, VertexGroup* vertices, IndexList* indices,
                           mgMaterialBase* material, mgMesh** out);
// MA 0x000398f0, behind the renderer's slot 11: a vertex group made from
// `data` (its third argument, which unit E03's slot 11 types as an int).
// Null while pending.
bool meshManagerCreateVertexGroupFrom(std::uint32_t fvf, std::int32_t count, const void* data,
                                      VertexGroup** out);

// --- E05: the render state of a material ---------------------------------------------------
// MA 0x0003d530 MaterialRenderState::MaterialRenderState and MA 0x0003d550
// (its reset): while pending, all four words 0.
void materialRenderStateConstruct(MaterialRenderState& state);
void materialRenderStateReset(MaterialRenderState& state);

// --- core: missing from the foundation module ---------------------------------------------------
// MA 0x001f71e0 (the OBB's slot 0, vtable 0x2eba14): its eight corners.
// While pending: all at the centre.
void obbCorners(const Obb& box, Vec3 (&corners)[8]);

} // namespace e06pending
} // namespace ma::engine
