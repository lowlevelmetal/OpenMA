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

// --- G27: the resource caches' lookup ---------------------------------------------------------
// MA 0x001ff670 ResourceCache::FindOrLoadByCrc(name, &cached, type) (slot 2
// of the cache root 0x31a834, listed under unit G27): the resource whose
// file has the same content CRC (File::GetCrc), or a new one loaded through
// slot 1 and filed under the CRC; a unique one (resource slot 7) is cloned
// (slot 6). The caller gets a new reference. Null while pending.
CachedResource* resourceCacheFindOrLoadByCrc(ResourceCache* cache, const char* name, bool* cached,
                                             std::int32_t type);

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
// MA 0x0003abc0 (the /OPT:ICF body MaterialManager and TextureManager
// share): every resource of the list at +0x08 deleted, front first. Nothing
// while pending.
bool textureManagerDeleteAll(TextureManager* textures);
// MA 0x0003b240: the bytes of every texture's levels plus 0x20 each (the
// out-of-memory report computes it and drops it). 0 while pending.
std::int32_t textureManagerMemoryUsed(TextureManager* textures);
// MA 0x0003ae00 D3DFormatToString (the format in EAX): the format's name.
// "" while pending.
const char* d3dFormatToString(std::uint32_t format);

// --- E05: materials ------------------------------------------------------------------------------
// The material's resource interface (+0x04) slot 7 (MA 0x00026910, the
// unique flag of E04's CachedResource) on unit E05's mgMaterial (MA
// 0x0003cdb0, not ported yet). False while pending.
bool materialIsUnique(mgMaterialBase* material);

// --- G01 / E06: the sprite manager ------------------------------------------------------------
// MA 0x000111d0 SpriteBatch::Get (Sprite2DMgr's singleton, made on first
// use) and its renderer (Sprite2DMgr+0x04, set by Sprite2DMgr::Init MA
// 0x00048bf0, unit E06). Null while pending.
mgD3DRenderer* spriteManagerRenderer();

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
