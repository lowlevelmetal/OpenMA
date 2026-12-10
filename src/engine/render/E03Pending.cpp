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

// --- G15 ---------------------------------------------------------------------------------

void materialSetFloatA0(mgMaterialBase* material, float value) {
    (void)material;
    (void)value;
    MA_PENDING(0x000e50f0, "material +0xa0 (mip LOD bias)");
}

// --- E04: vertex shaders ----------------------------------------------------------------

// --- E05: vertex shader declarations -------------------------------------------------------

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
