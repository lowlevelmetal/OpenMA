#pragma once

// Unit E03's calls into original functions other units port
// (local/re/port/PLAN.md 4.7): the texture, material and mesh managers and
// their objects (units E04 and E05), the lights (E05), and a few helpers.
// Each stub is named after its target, logs "pending: <address> <name>"
// once per call site (core/Pending.h) and returns a neutral value (false,
// null, 0, the input unchanged); none dereferences the object it is given.
// The unit that ports a target replaces the stub's callers' calls with the
// real ones and deletes it; search for "MA_PENDING(0x<address>".
//
// Virtual calls on other units' classes are stubbed the same way, cited with
// the implementation the game uses and the slot.

#include "engine/render/MaterialRenderState.h"

#include <cstdint>

namespace ma::xgfx {
class Device;
class Texture;
} // namespace ma::xgfx

namespace ma::engine {

class D3DLight;
class IndexList;
class MaterialManager;
class MeshManager;
class TextureManager;
class VertexGroup;
class VertexShaderRef;
class mgMaterialBase;
class mgMesh;
class mgTexture;

namespace e03pending {

// --- E04: textures ------------------------------------------------------------------------
// The D3D texture of an mgD3DTexture (its +0x20, made by MA 0x0003e8a0
// mgD3DTexture::Create).
xgfx::Texture* textureD3D(mgTexture* texture);
// MA 0x0003ef10 mgD3DTexture::GetLevelDesc(level, &bytes, ...): the level's
// size in bytes (0 while pending).
std::uint32_t textureLevelBytes(mgTexture* texture, std::uint32_t level);
// MA 0x0003b8b0 TextureManager::TextureManager(device) (operator new 0xc);
// null while pending.
TextureManager* textureManagerConstruct(xgfx::Device* device);
// TextureManager slot 0 (the deleting destructor; vtable 0x2ea854).
void textureManagerDestroy(TextureManager* textures);
// MA 0x0003b0e0 TextureManager::Find(name, out): by name, and with .mgp and
// .tif swapped when missing.
bool textureManagerFind(TextureManager* textures, const char* name, mgTexture** out);
// MA 0x0003b300 TextureManager::CreateTexture(width, height, levels, format,
// usage, out).
bool textureManagerCreateTexture(TextureManager* textures, std::int32_t width, std::int32_t height,
                                 std::int32_t levels, std::int32_t format, std::int32_t usage,
                                 mgTexture** out);
// MA 0x0003b3b0 TextureManager::CreateRenderTarget(size, alpha, a3, out).
bool textureManagerCreateRenderTarget(TextureManager* textures, std::int32_t size, bool alpha,
                                      std::int32_t a3, mgTexture** out);
// MA 0x0003b420 TextureManager::DumpStats(a1).
bool textureManagerDumpStats(TextureManager* textures, std::int32_t a1);
// MA 0x0003b210 (each texture's slot +0x2c before the device is reset).
bool textureManagerBeforeReset(TextureManager* textures);

// --- E04: meshes, vertex groups, index lists ---------------------------------------------------
// MA 0x00039e30 MeshManager::MeshManager(device, materials) (operator new
// 0x18); null while pending.
MeshManager* meshManagerConstruct(xgfx::Device* device, MaterialManager* materials);
// MeshManager slot 0 (the deleting destructor; vtable 0x2ea198).
void meshManagerDestroy(MeshManager* meshes);
// MA 0x00039d10 (renderer slot 8): a mesh made from its parts.
bool meshManagerCreateMesh(MeshManager* meshes, const char* name, VertexGroup* vertices, IndexList* indices,
                           mgMaterialBase* material, mgMesh** out);
// MA 0x00039ce0 (renderer slot 9): a mesh by name.
bool meshManagerFind(MeshManager* meshes, const char* name, mgMesh** out);
// MA 0x00039ca0 (renderer slot 10; a body the analysis has no function
// for, in no unit): a copy of a mesh.
bool meshManagerClone(MeshManager* meshes, mgMesh* mesh, mgMesh** out);
// MA 0x000398f0 (renderer slot 11): a vertex group.
bool meshManagerCreateVertexGroup(MeshManager* meshes, std::uint32_t fvf, std::int32_t count, std::int32_t a3,
                                  VertexGroup** out);
// MA 0x00039a20 IndexList::Create (renderer slot 12).
bool meshManagerCreateIndexList(MeshManager* meshes, std::int32_t count, const std::uint16_t* indices,
                                IndexList** out);
// mgMesh slots (vtable 0x2eb168): +0x1c MA 0x000415a0 SetVertexShader,
// +0x28 MA 0x000413c0 GetMaterial (a new reference), +0x2c MA 0x00041500
// GetVertexShader (a new reference), +0x44 MA 0x00041450 the vertex count,
// +0x64 the polygon count (pure in mgMesh; the indexed mesh's MA 0x00041c40), +0x74 the release (MA
// 0x0003c500), +0x7c MA 0x00041520 Bind (streams, indices, shader), +0x80
// Draw (pure in mgMesh; the indexed mesh's MA 0x00041e10), +0x84 the draw parameters (MA 0x00105c20, 0).
bool meshSetVertexShader(mgMesh* mesh, VertexShaderRef* shader);
bool meshGetMaterial(mgMesh* mesh, mgMaterialBase** out);
bool meshGetVertexShader(mgMesh* mesh, VertexShaderRef** out);
std::int32_t meshVertexCount(mgMesh* mesh);
std::int32_t meshPolygonCount(mgMesh* mesh);
void meshRelease(mgMesh* mesh);
bool meshBind(mgMesh* mesh, xgfx::Device* device);
bool meshDraw(mgMesh* mesh, xgfx::Device* device);
std::int32_t meshDrawParams(mgMesh* mesh);
// VertexGroup slots: +0x08 Lock(flags), +0x0c Unlock,
// +0x24 the release; IndexList slot +0x1c the release.
void* vertexGroupLock(VertexGroup* vertices, std::uint32_t flags);
void vertexGroupUnlock(VertexGroup* vertices);
void vertexGroupRelease(VertexGroup* vertices);
void indexListRelease(IndexList* indices);

// --- G15 ---------------------------------------------------------------------------------
// MA 0x000e50f0 (an /OPT:ICF setter of +0xa0, owned by unit G15): the
// material's mip LOD bias.
void materialSetFloatA0(mgMaterialBase* material, float value);

// --- E04 (vertex shaders) ---------------------------------------------------------------------
// MA 0x0003b9f0: the fixed-function vertex shader reference (the program
// 0x345b38 with the declaration 0x345bdc); null while pending.
VertexShaderRef* fixedFunctionShaderCreate();
// --- F:fmt (missing from the foundation module) ----------------------------------------------
// MA 0x001fe2a0 (mgBitmap MA 0x001fb900 allocated with MA 0x001fcf90, then
// WinBMP::SaveBMP to a new file): a 32-bit image saved as a BMP. The fmt
// module has no BMP writer yet.
bool saveBitmapBmp(const char* path, std::int32_t width, std::int32_t height, const void* bits,
                   std::int32_t pitch);

} // namespace e03pending
} // namespace ma::engine
