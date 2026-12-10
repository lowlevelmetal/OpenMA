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
// MA 0x00039d10 (renderer slot 8): a mesh made from its parts; `type` picks
// the mesh class (MA 0x00039b30: 0 a triangle list, 1 a strip, 2 lines, 3, 4).
bool meshManagerCreateMesh(MeshManager* meshes, std::int32_t type, VertexGroup* vertices, IndexList* indices,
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

// --- E05: materials ------------------------------------------------------------------------
// MA 0x0003ac30 MaterialManager::MaterialManager(device) (operator new 0xc);
// null while pending.
MaterialManager* materialManagerConstruct(xgfx::Device* device);
// MaterialManager slot 0 (the deleting destructor; vtable 0x2ea2c0).
void materialManagerDestroy(MaterialManager* materials);
// MA 0x0003a5b0 MaterialManager::Find(name, out).
bool materialManagerFind(MaterialManager* materials, const char* name, mgMaterialBase** out);
// MA 0x0003a5f0 MaterialFactory::CreateByType(type, out) (on the manager).
bool materialManagerCreate(MaterialManager* materials, std::int32_t type, mgMaterialBase** out);
// mgMaterial slots (vtable 0x2ea908): +0x40 MA 0x0003cea0 SetupPass, +0x44
// EndPass, +0x48 MA 0x0003c560 SetInstanceState, +0x4c MA 0x0003c590
// GetInstanceState, +0x50 MA 0x0003c5a0 ResetInstanceState.
bool materialSetupPass(mgMaterialBase* material, std::int32_t pass, std::int32_t params,
                       xgfx::Device* device);
bool materialEndPass(mgMaterialBase* material, std::int32_t params, xgfx::Device* device);
bool materialSetInstanceState(mgMaterialBase* material, const MaterialRenderState& state);
// Null while pending.
const MaterialRenderState* materialInstanceState(mgMaterialBase* material);
bool materialResetInstanceState(mgMaterialBase* material);
// MA 0x0003c6c0 mgMaterial::GetPassCount (0 while pending).
std::int32_t materialPassCount(mgMaterialBase* material);
// MA 0x0003a240: the internal material draws its texture into its render
// target (through the sprite batch).
bool internalMaterialRenderTexture(mgMaterialBase* material);
// MA 0x0003a4e0: the internal material's texture.
void internalMaterialSetTexture(mgMaterialBase* material, mgTexture* texture);
// MA 0x000e50f0 (an /OPT:ICF setter of +0xa0, owned by unit G15): the
// material's mip LOD bias.
void materialSetFloatA0(mgMaterialBase* material, float value);
// MA 0x0003d530 MaterialRenderState::MaterialRenderState
void materialRenderStateConstruct(MaterialRenderState& state);
// MA 0x0003d570 MaterialRenderState::Merge: `state` takes over what `own`
// does not override.
void materialRenderStateMerge(MaterialRenderState& state, const MaterialRenderState& own);

// --- E05: lights ---------------------------------------------------------------------------
// MA 0x0003d7c0 (the ambient light, 0x10 bytes), MA 0x0003dab0
// mgD3DDirectionalLight (0x80), MA 0x0003dd70 (the point light, 0x28), MA
// 0x0003e110 (the spot light, 0xa0): null while pending.
D3DLight* ambientLightCreate(xgfx::Device* device);
D3DLight* directionalLightCreate(xgfx::Device* device, std::int32_t index);
D3DLight* pointLightCreate(xgfx::Device* device, std::int32_t index);
D3DLight* spotLightCreate(xgfx::Device* device, std::int32_t index);
// The lights' slots: 0 the deleting destructor, +0x04 the type (1 ambient,
// 2 directional, 3 point, 4 spot), +0x0c enabled; their light indices: MA
// 0x0003d900 (directional, +0x74), MA 0x0002fbc0 (point, the /OPT:ICF getter
// of +0x24), MA 0x0003df10 (spot, +0x90).
void lightDelete(D3DLight* light);
std::int32_t lightType(D3DLight* light);
bool lightEnabled(D3DLight* light);
std::int32_t directionalLightIndex(D3DLight* light);
std::int32_t pointLightIndex(D3DLight* light);
std::int32_t spotLightIndex(D3DLight* light);

// --- E04 (vertex shaders) and E05 (declarations) ----------------------------------------------
// MA 0x0003b9f0: the fixed-function vertex shader reference (the program
// 0x345b38 with the declaration 0x345bdc); null while pending.
VertexShaderRef* fixedFunctionShaderCreate();
// MA 0x0003e370 FVFToVertexDeclaration: the D3DVSD declaration of the
// engine's FVF flags into `declaration` (256 words). While pending: an empty
// declaration (D3DVSD_END), so that its user still finds the end.
bool fvfToVertexDeclaration(std::uint32_t fvf, std::uint32_t* declaration);
// MA 0x0003e420 HashVertexShader: the CRC of the declaration and the
// program (0 while pending, so the cache then misses and makes a shader for
// every request).
std::uint32_t hashVertexShader(const std::uint32_t* declaration, const std::uint32_t* function);

// --- F:fmt (missing from the foundation module) ----------------------------------------------
// MA 0x001fe2a0 (mgBitmap MA 0x001fb900 allocated with MA 0x001fcf90, then
// WinBMP::SaveBMP to a new file): a 32-bit image saved as a BMP. The fmt
// module has no BMP writer yet.
bool saveBitmapBmp(const char* path, std::int32_t width, std::int32_t height, const void* bits,
                   std::int32_t pitch);

} // namespace e03pending
} // namespace ma::engine
