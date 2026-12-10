// Unit E04's pending stubs (engine/render/E04Pending.h).
#include "engine/render/E04Pending.h"

#include "core/Pending.h"
#include "fmt/PicImage.h"

namespace ma::engine::e04pending {

// --- G27 ----------------------------------------------------------------------------------------

CachedResource* resourceCacheFindOrLoadByCrc(ResourceCache* cache, const char* name, bool* cached,
                                             std::int32_t type) {
    (void)cache;
    (void)name;
    (void)cached;
    (void)type;
    MA_PENDING(0x001ff670, "ResourceCache::FindOrLoadByCrc");
    return nullptr;
}

// --- E05 ----------------------------------------------------------------------------------------

xgfx::VertexBuffer* vertexPoolAlloc(std::uint32_t bytes) {
    (void)bytes;
    MA_PENDING(0x00046780, "VertexBufferPool::Alloc");
    return nullptr;
}

void* vertexPoolLock(xgfx::VertexBuffer* buffer, std::uint32_t flags) {
    (void)buffer;
    (void)flags;
    MA_PENDING(0x00045ac0, "VertexBufferPool::Lock");
    return nullptr;
}

bool vertexPoolUnlock(xgfx::VertexBuffer* buffer) {
    (void)buffer;
    MA_PENDING(0x00045a40, "VertexBufferPool::Unlock");
    return true;
}

void vertexPoolFree(xgfx::VertexBuffer* buffer, std::uint32_t bytes) {
    (void)buffer;
    (void)bytes;
    MA_PENDING(0x00046680, "VertexBufferPool::Free");
}

bool textureManagerDeleteAll(TextureManager* textures) {
    (void)textures;
    MA_PENDING(0x0003abc0, "TextureManager (delete every texture)");
    return true;
}

std::int32_t textureManagerMemoryUsed(TextureManager* textures) {
    (void)textures;
    MA_PENDING(0x0003b240, "TextureManager (texture memory)");
    return 0;
}

const char* d3dFormatToString(std::uint32_t format) {
    (void)format;
    MA_PENDING(0x0003ae00, "D3DFormatToString");
    return "";
}

bool materialIsUnique(mgMaterialBase* material) {
    (void)material;
    MA_PENDING(0x0003cdb0, "mgMaterial (its resource interface: slot 7, the unique flag)");
    return false;
}

// --- G01 / E06 ----------------------------------------------------------------------------------

mgD3DRenderer* spriteManagerRenderer() {
    MA_PENDING(0x000111d0, "SpriteBatch::Get (Sprite2DMgr+0x04, the renderer)");
    return nullptr;
}

// --- F:fmt ----------------------------------------------------------------------------------------

std::optional<fmt::PicImage> tiffReaderLoad(std::span<const std::byte> file, std::string* description) {
    (void)file;
    (void)description;
    MA_PENDING(0x001ff9c0, "TiffReader::Load (fmt)");
    return std::nullopt;
}

void ditherImage(fmt::PicImage& bitmap, std::uint32_t mode) {
    (void)bitmap;
    (void)mode;
    MA_PENDING(0x00202ca0, "DitherImage (fmt)");
}

void bitmapSwizzle(fmt::PicImage& bitmap) {
    (void)bitmap;
    MA_PENDING(0x001fd560, "mgBitmap::Swizzle (fmt)");
}

// --- D3DX ---------------------------------------------------------------------------------------

bool d3dxLoadSurfaceFromSurface(xgfx::Texture* destination, xgfx::Texture* source) {
    (void)destination;
    (void)source;
    MA_PENDING(0x002760fb, "D3DXLoadSurfaceFromSurface (D3DX, no replacement yet)");
    return false;
}

bool d3dxFilterTexture(xgfx::Texture* texture) {
    (void)texture;
    MA_PENDING(0x0027621e, "D3DXFilterTexture (D3DX, no replacement yet)");
    return false;
}

} // namespace ma::engine::e04pending
