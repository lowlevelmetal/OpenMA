// Unit E05's pending stubs (engine/render/materials/E05Pending.h).
#include "engine/render/materials/E05Pending.h"

#include "core/Pending.h"

namespace ma::engine::e05pending {

// --- E04 -------------------------------------------------------------------------------------

xgfx::Texture* textureD3D(mgTexture* texture) {
    (void)texture;
    MA_PENDING(0x0003e8a0, "mgD3DTexture::Create (+0x20, the D3D texture)");
    return nullptr;
}

std::int32_t textureAlphaBits(mgTexture* texture) {
    (void)texture;
    MA_PENDING(0x0003efa0, "mgD3DTexture +0x28 (alpha bits)");
    return 0;
}

// --- G01 and E06 -------------------------------------------------------------------------------

void* spriteBatchGet() {
    MA_PENDING(0x000111d0, "SpriteBatch::Get");
    return nullptr;
}

bool spriteBatchDraw(void* batch, mgTexture* texture, const SpriteRect& source, const SpriteRect& target,
                     std::uint32_t color, bool flag) {
    (void)batch;
    (void)texture;
    (void)source;
    (void)target;
    (void)color;
    (void)flag;
    MA_PENDING(0x00048d00, "SpriteBatch::DrawSprite");
    return false;
}

} // namespace ma::engine::e05pending
