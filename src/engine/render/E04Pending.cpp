// Unit E04's pending stubs (engine/render/E04Pending.h).
#include "engine/render/E04Pending.h"

#include "core/Pending.h"
#include "fmt/PicImage.h"

namespace ma::engine::e04pending {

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
