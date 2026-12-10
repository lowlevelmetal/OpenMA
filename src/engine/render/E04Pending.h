#pragma once

// Unit E04's calls into original functions other units port
// (local/re/port/PLAN.md 4.7), and into foundation functions the foundation
// modules do not have yet. Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value (false, null, 0, the input unchanged); none dereferences the
// object it is given. The unit that ports a target replaces the stub's
// callers' calls with the real ones and deletes it; search for
// "MA_PENDING(0x<address>".

#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace ma::fmt {
struct PicImage;
}

namespace ma::xgfx {
class Texture;
class VertexBuffer;
} // namespace ma::xgfx

namespace ma::engine {

class CachedResource;
class ResourceCache;
class TextureManager;
class mgD3DRenderer;
class mgMaterialBase;

namespace e04pending {

// --- E05: the vertex buffer pool (the static object 0x367918) ------------------------------------
// MA 0x00046780 VertexBufferPool::Alloc(bytes): a vertex buffer of at least
// that size from the pool's pages (null while pending).
xgfx::VertexBuffer* vertexPoolAlloc(std::uint32_t bytes);
// MA 0x00045ac0 VertexBufferPool::Lock(buffer, flags): the buffer's memory
// (null while pending).
void* vertexPoolLock(xgfx::VertexBuffer* buffer, std::uint32_t flags);
// MA 0x00045a40 VertexBufferPool::Unlock(buffer). True.
bool vertexPoolUnlock(xgfx::VertexBuffer* buffer);
// MA 0x00046680 VertexBufferPool::Free(buffer, bytes): the buffer back to
// the pool (or its pages freed).
void vertexPoolFree(xgfx::VertexBuffer* buffer, std::uint32_t bytes);

// --- E05: the texture manager's functions in E05's range ----------------------------------------
// MA 0x0003b240: the bytes of every texture's levels plus 0x20 each (the
// out-of-memory report computes it and drops it). 0 while pending.
std::int32_t textureManagerMemoryUsed(TextureManager* textures);

// --- F:fmt (missing from the foundation module) -----------------------------------------------
// MA 0x001ff9c0 TiffReader::Load(stream, &bitmap, description, 0, 0): a
// TIFF image as an A8R8G8B8 bitmap and its ImageDescription text. No retail
// texture is a TIFF (census map 1); the fmt module has no TIFF reader.
// Nullopt while pending.
std::optional<fmt::PicImage> tiffReaderLoad(std::span<const std::byte> file, std::string* description);
// MA 0x00202ca0 DitherImage(bitmap, mode, 0) and MA 0x002030d0 (the dither's
// end): error-diffusion dithering of a bitmap towards a 16-bit format
// (render map 6.3). The bitmap unchanged while pending.
void ditherImage(fmt::PicImage& bitmap, std::uint32_t mode);
// MA 0x001fd560 mgBitmap::Swizzle: the bitmap's pixels into the GPU's
// swizzled order. Unchanged while pending.
void bitmapSwizzle(fmt::PicImage& bitmap);

// --- Replaced libraries without a replacement yet (D3DX) -----------------------------------------
// D3DXLoadSurfaceFromSurface(dest level 0, source level 0, D3DX_FILTER_NONE)
// as TIFFLoad calls it: the source's A8R8G8B8 converted (or compressed) into
// the destination's format. False while pending.
bool d3dxLoadSurfaceFromSurface(xgfx::Texture* destination, xgfx::Texture* source);
// D3DXFilterTexture(texture, null, 0, D3DX_DEFAULT): the levels below 0 made
// from level 0. False while pending.
bool d3dxFilterTexture(xgfx::Texture* texture);

} // namespace e04pending
} // namespace ma::engine
