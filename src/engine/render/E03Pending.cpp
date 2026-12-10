// Unit E03's pending stubs (engine/render/E03Pending.h).
#include "engine/render/E03Pending.h"

#include "core/Pending.h"

namespace ma::engine::e03pending {

// --- G15 ---------------------------------------------------------------------------------

void materialSetFloatA0(mgMaterialBase* material, float value) {
    (void)material;
    (void)value;
    MA_PENDING(0x000e50f0, "material +0xa0 (mip LOD bias)");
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
