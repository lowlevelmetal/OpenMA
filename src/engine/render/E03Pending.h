#pragma once

// Unit E03's calls into original functions other units port
// (local/re/port/PLAN.md 4.7): the material manager and the materials, the
// texture manager's functions in unit E05's range, the lights (E05), and a
// few helpers. (Unit E04's texture and mesh stubs were replaced by the real
// calls when it landed.)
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
class MaterialManager;
class TextureManager;
class mgMaterialBase;
class mgTexture;

namespace e03pending {

// --- E05: the texture manager's functions in E05's range ---------------------------------------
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
// MA 0x0003b210 (each texture's slot +0x2c before the device is reset).
bool textureManagerBeforeReset(TextureManager* textures);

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

// --- E05: vertex shader declarations ---------------------------------------------------------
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
