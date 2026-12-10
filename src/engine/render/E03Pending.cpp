// Unit E03's pending stubs (engine/render/E03Pending.h).
#include "engine/render/E03Pending.h"

#include "core/Pending.h"
#include "xgfx/XboxD3D.h"

namespace ma::engine::e03pending {

// --- E05: the texture manager ---------------------------------------------------------------

bool textureManagerFind(TextureManager* textures, const char* name, mgTexture** out) {
    (void)textures;
    (void)name;
    (void)out;
    MA_PENDING(0x0003b0e0, "TextureManager::Find");
    return false;
}

bool textureManagerCreateTexture(TextureManager* textures, std::int32_t width, std::int32_t height,
                                 std::int32_t levels, std::int32_t format, std::int32_t usage,
                                 mgTexture** out) {
    (void)textures;
    (void)width;
    (void)height;
    (void)levels;
    (void)format;
    (void)usage;
    *out = nullptr;
    MA_PENDING(0x0003b300, "TextureManager::CreateTexture");
    return false;
}

bool textureManagerCreateRenderTarget(TextureManager* textures, std::int32_t size, bool alpha,
                                      std::int32_t a3, mgTexture** out) {
    (void)textures;
    (void)size;
    (void)alpha;
    (void)a3;
    (void)out;
    MA_PENDING(0x0003b3b0, "TextureManager::CreateRenderTarget");
    return false;
}

bool textureManagerBeforeReset(TextureManager* textures) {
    (void)textures;
    MA_PENDING(0x0003b210, "TextureManager (before the device reset)");
    return true;
}

// --- E05: materials ------------------------------------------------------------------------

MaterialManager* materialManagerConstruct(xgfx::Device* device) {
    (void)device;
    MA_PENDING(0x0003ac30, "MaterialManager::MaterialManager");
    return nullptr;
}

void materialManagerDestroy(MaterialManager* materials) {
    (void)materials;
    MA_PENDING(0x0003ac30, "MaterialManager slot 0 (deleting destructor)");
}

bool materialManagerFind(MaterialManager* materials, const char* name, mgMaterialBase** out) {
    (void)materials;
    (void)name;
    (void)out;
    MA_PENDING(0x0003a5b0, "MaterialManager::Find");
    return false;
}

bool materialManagerCreate(MaterialManager* materials, std::int32_t type, mgMaterialBase** out) {
    (void)materials;
    (void)type;
    *out = nullptr;
    MA_PENDING(0x0003a5f0, "MaterialFactory::CreateByType");
    return false;
}

bool materialSetupPass(mgMaterialBase* material, std::int32_t pass, std::int32_t params,
                       xgfx::Device* device) {
    (void)material;
    (void)pass;
    (void)params;
    (void)device;
    MA_PENDING(0x0003cea0, "mgMaterial::SetupPass");
    return false;
}

bool materialEndPass(mgMaterialBase* material, std::int32_t params, xgfx::Device* device) {
    (void)material;
    (void)params;
    (void)device;
    MA_PENDING(0x0003cea0, "mgMaterial slot +0x44 (EndPass)");
    return true;
}

bool materialSetInstanceState(mgMaterialBase* material, const MaterialRenderState& state) {
    (void)material;
    (void)state;
    MA_PENDING(0x0003c560, "mgMaterial slot +0x48 (SetInstanceState)");
    return true;
}

const MaterialRenderState* materialInstanceState(mgMaterialBase* material) {
    (void)material;
    MA_PENDING(0x0003c590, "mgMaterial slot +0x4c (GetInstanceState)");
    return nullptr;
}

bool materialResetInstanceState(mgMaterialBase* material) {
    (void)material;
    MA_PENDING(0x0003c5a0, "mgMaterial slot +0x50 (ResetInstanceState)");
    return true;
}

std::int32_t materialPassCount(mgMaterialBase* material) {
    (void)material;
    MA_PENDING(0x0003c6c0, "mgMaterial::GetPassCount");
    return 0;
}

bool internalMaterialRenderTexture(mgMaterialBase* material) {
    (void)material;
    MA_PENDING(0x0003a240, "InternalMaterial (texture into its render target)");
    return false;
}

void internalMaterialSetTexture(mgMaterialBase* material, mgTexture* texture) {
    (void)material;
    (void)texture;
    MA_PENDING(0x0003a4e0, "InternalMaterial::SetTexture");
}

void materialSetFloatA0(mgMaterialBase* material, float value) {
    (void)material;
    (void)value;
    MA_PENDING(0x000e50f0, "material +0xa0 (mip LOD bias)");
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

// --- E05: lights ---------------------------------------------------------------------------

D3DLight* ambientLightCreate(xgfx::Device* device) {
    (void)device;
    MA_PENDING(0x0003d7c0, "AmbientLight::AmbientLight");
    return nullptr;
}

D3DLight* directionalLightCreate(xgfx::Device* device, std::int32_t index) {
    (void)device;
    (void)index;
    MA_PENDING(0x0003dab0, "mgD3DDirectionalLight::mgD3DDirectionalLight");
    return nullptr;
}

D3DLight* pointLightCreate(xgfx::Device* device, std::int32_t index) {
    (void)device;
    (void)index;
    MA_PENDING(0x0003dd70, "mgD3DPointLight::mgD3DPointLight");
    return nullptr;
}

D3DLight* spotLightCreate(xgfx::Device* device, std::int32_t index) {
    (void)device;
    (void)index;
    MA_PENDING(0x0003e110, "mgD3DSpotLight::mgD3DSpotLight");
    return nullptr;
}

void lightDelete(D3DLight* light) {
    (void)light;
    MA_PENDING(0x0003d7c0, "light slot 0 (deleting destructor)");
}

std::int32_t lightType(D3DLight* light) {
    (void)light;
    MA_PENDING(0x0003d7c0, "light slot +0x04 (type)");
    return 0;
}

bool lightEnabled(D3DLight* light) {
    (void)light;
    MA_PENDING(0x0003d7c0, "light slot +0x0c (enabled)");
    return false;
}

std::int32_t directionalLightIndex(D3DLight* light) {
    (void)light;
    MA_PENDING(0x0003d900, "mgD3DDirectionalLight (light index)");
    return 0;
}

std::int32_t pointLightIndex(D3DLight* light) {
    (void)light;
    MA_PENDING(0x0003dd70, "point light +0x24 (light index; the shared getter MA 0x0002fbc0)");
    return 0;
}

std::int32_t spotLightIndex(D3DLight* light) {
    (void)light;
    MA_PENDING(0x0003df10, "spot light (light index)");
    return 0;
}

// --- E05: vertex shader declarations -------------------------------------------------------

bool fvfToVertexDeclaration(std::uint32_t fvf, std::uint32_t* declaration) {
    (void)fvf;
    declaration[0] = xgfx::D3DVSD_END;
    MA_PENDING(0x0003e370, "FVFToVertexDeclaration");
    return true;
}

std::uint32_t hashVertexShader(const std::uint32_t* declaration, const std::uint32_t* function) {
    (void)declaration;
    (void)function;
    MA_PENDING(0x0003e420, "HashVertexShader");
    return 0;
}

// --- F:fmt -----------------------------------------------------------------------------------

bool saveBitmapBmp(const char* path, std::int32_t width, std::int32_t height, const void* bits,
                   std::int32_t pitch) {
    (void)path;
    (void)width;
    (void)height;
    (void)bits;
    (void)pitch;
    MA_PENDING(0x001fe2a0, "WinBMP::SaveBMP (fmt)");
    return false;
}

} // namespace ma::engine::e03pending
