#pragma once

// The texture (GraphicsRenderer\Xbox\XTexture.cpp; render map 6; vtables map
// 7.4): mgD3DTexture (vtable 0x2eadb8 under E03's abstract mgTexture, with
// the cached-resource interface at +0x04, vtable 0x2ead98; 13 slots, 0x4c
// bytes). It holds a D3D texture made empty (Create, for the render targets
// and the textures the game fills) or loaded from a file:
//
//   1. a PIC bitmap (.tif/.mgp, every retail texture: census map 4.2), whose
//      bits are already in the GPU's layout;
//   2. a real TIFF, converted as its ImageDescription's options say
//      (ParseTextureConversionOptions; none on the disc);
//   3. anything else through D3DX (D3DXCreateTextureFromFileInMemoryEx).
//
// Textures belong to the texture manager, whose list at +0x08 they join
// when made and leave when deleted. The memory they use is charged to the
// "GraphRend\Textures\{Texture,Data,Slack}" heaps.

#include "engine/core/ResourceCache.h"
#include "engine/render/mgTexture.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>

namespace ma::fmt {
struct PicImage;
}

namespace ma::vfs {
class StreamIO;
}

namespace ma::xgfx {
class Device;
class Texture;
} // namespace ma::xgfx

namespace ma::engine {

class TextureManager;

namespace mem {
struct Heap;
}

// MA 0x0003e820 TextureHeap::Alloc: the "GraphRend\Textures\Texture",
// "...\Data" and "...\Slack" heaps (0x367904, 0x367908, 0x36790c) made on
// first use; textures are charged to the first.
mem::Heap* textureHeap();
mem::Heap* textureDataHeap();
mem::Heap* textureSlackHeap();

// The D3D usage of Create's usage index (the table at 0x345ca4: none,
// D3DUSAGE_RENDERTARGET, none).
inline constexpr std::uint32_t kTextureUsages[3] = {0, 1, 0};

class mgD3DTexture : public mgTexture, public CachedResource {
public:
    // MA 0x0003f370 mgD3DTexture::mgD3DTexture(device, manager): no texture,
    // the format index 5; in the manager's list (MA 0x0003b9b0).
    mgD3DTexture(xgfx::Device* device, TextureManager* manager);
    // slot 0: MA 0x0003f900 (deleting; the interface's thunk MA 0x0003f410),
    // MA 0x0003f420 mgD3DTexture::~mgD3DTexture: Release, then the cache
    // forgets it.
    ~mgD3DTexture() override;

    // The memory comes from the C++ allocator; the instance is charged to
    // textureHeap() (MA 0x0003e820).
    static void* operator new(std::size_t size);
    static void operator delete(void* p) noexcept;

    // slot 1 MA 0x0003ea00: D3DTexture_LockRect of the level (pitch and
    // bits). False without a texture.
    bool lockRect(void** bits, std::int32_t* pitch, std::uint32_t level) override;
    // slot 2 MA 0x0003ea50: true when there is a texture (the Xbox needs no
    // unlock). OpenMA: xgfx uploads the level here (xgfx::Texture::UnlockRect).
    bool unlockRect(std::uint32_t level) override;
    // slot 3 MA 0x0003ef60: level 0's size; false without a texture.
    bool getSize(std::int32_t* width, std::int32_t* height) override;
    // slot 4 MA 0x0003e7d0: +0x44.
    bool isLinear() const override { return m_linear; }
    // slot 5: the /OPT:ICF getter of +0x34 (MA 0x00031b10).
    std::int32_t format() const override { return m_formatIndex; }
    // slot 6: the /OPT:ICF getter of +0x18 (MA 0x00070b30).
    const char* name() const override { return m_name; }
    // slot 7 MA 0x0003eec0: the bytes of every level (the level
    // descriptions' sizes).
    std::int32_t dataSize() const override;
    // slots 8-10: MA 0x0003c4e0, 0x0003c4f0, 0x0003c500 (and the interface's)
    int refCount() const override { return RefCountedResource::refCount(); }
    void addRef() override { RefCountedResource::addRef(); }
    int release() override { return RefCountedResource::release(); }
    // slots 11, 12: the /OPT:ICF `return true` (MA 0x00011690); the texture
    // manager calls slot 11 on every texture before the device is reset (MA
    // 0x0003b210, unit E05).
    virtual bool beforeReset() { return true; }
    virtual bool afterReset() { return true; }

    // The resource interface. slot 4 MA 0x0003f920 mgD3DTexture::Load: the
    // file opened (flags 1); a PIC bitmap, else a TIFF (IsTIFFStream), else
    // D3DX; the name kept and the compression class set when it worked.
    bool loadResource(const char* name) override;
    // slot 5 MA 0x0003ed80 mgD3DTexture::Release: the bitmap and the D3D
    // texture let go of, the name freed. True.
    bool unload() override;
    // slot 6: the /OPT:ICF `return false` (MA 0x0021cca0)
    bool cloneResource(CachedResource** out) override {
        (void)out;
        return false;
    }

    // MA 0x0003e8a0 mgD3DTexture::Create(width, height, levels, format
    // index, usage index, a6): an empty texture of the format (the table at
    // 0x345c58) and usage (0x345ca4); one level when a side is not a power of
    // two; linear for the formats 7-11 or such sizes. The memory D3D charged
    // to the "OS" heaps moves to the texture heaps.
    bool create(std::int32_t width, std::int32_t height, std::int32_t levels, std::int32_t formatIndex,
                std::int32_t usageIndex, std::int32_t a6);
    // MA 0x0003eeb0 mgD3DTexture::GetLevelCount (0 without a texture).
    std::int32_t levelCount() const;
    // MA 0x0003ef10 mgD3DTexture::GetLevelDesc(level, &size, &width,
    // &height, &format): false without a texture.
    bool levelDesc(std::uint32_t level, std::int32_t* size, std::int32_t* width, std::int32_t* height,
                   std::uint32_t* format) const;
    // MA 0x0003efa0: +0x28 from level 0's format: 1 for A1R5G5B5 and DXT1, 4
    // for A4R4G4B4 and DXT2/3, 8 for A8R8G8B8 and DXT4/5, else 0.
    void computeCompressionClass();
    // MA 0x0003e790 (unit E03 handed it over): the name duplicated into the
    // texture heap (the old one freed); true when that fails.
    bool setName(const char* name);

    // MA 0x0003ea70 mgD3DTexture::LoadMGP: the PIC bitmap read (with the
    // contiguous-memory flag), a palettised one reported, its bits made the
    // texture's levels; the size, levels, format index and linear flag.
    bool loadMgp(std::span<const std::byte> file, const char* name);
    // MA 0x0003f590 mgD3DTexture::TIFFLoad: the TIFF (TiffReader, pending in
    // the fmt foundation) converted as its options say: dithered, swizzled,
    // copied into an A8R8G8B8 texture and loaded into the final one
    // (D3DXLoadSurfaceFromSurface), its mips filtered.
    bool tiffLoad(std::span<const std::byte> file, const char* name);
    // MA 0x0003f490 mgD3DTexture::D3DXLoad: the file through
    // D3DXCreateTextureFromFileInMemoryEx with the defaults; true only for
    // power-of-two sizes (the texture is kept either way). D3DX is replaced:
    // OpenMA reads a 2D DDS (fmt::readDds) and keeps its size, levels and
    // DXT format, other formats as A8R8G8B8 (inferred from D3DX's documented
    // defaults); any other file fails.
    bool d3dxLoad(std::span<const std::byte> file, const char* name);

    xgfx::Device* device() const { return m_device; }
    // The D3D texture (+0x20).
    xgfx::Texture* d3dTexture() const override { return m_texture.get(); }
    std::int32_t width() const { return m_width; }
    std::int32_t height() const { return m_height; }
    std::int32_t levels() const { return m_levels; }
    std::int32_t usageIndex() const { return m_usageIndex; }
    std::int32_t compressionClass() const override { return m_compressionClass; }
    TextureManager* manager() const;

private:
    // The format index of a D3D format (the table at 0x345c58; 5 when it is
    // not there), and the linear flag of the indices 6-11.
    void setFormat(std::uint32_t d3dFormat);

    char* m_name = nullptr;                   // +0x18 (in the texture heap)
    xgfx::Device* m_device = nullptr;         // +0x1c
    std::unique_ptr<xgfx::Texture> m_texture; // +0x20 (D3DTexture*)
    bool m_fromBitmap = false;                // +0x24 (the mgBitmap the texture lives in)
    std::int32_t m_compressionClass = 0;      // +0x28
    std::int32_t m_a6 = 0;                    // +0x2c (Create's last argument, not read)
    std::int32_t m_usageIndex = 0;            // +0x30
    std::int32_t m_formatIndex = 5;           // +0x34
    std::int32_t m_width = 0;                 // +0x38
    std::int32_t m_height = 0;                // +0x3c
    std::int32_t m_levels = 0;                // +0x40
    bool m_linear = false;                    // +0x44
};

// MA 0x0003ee00 BitmapFlagsToD3DFormat (the flags in EDX, `swizzled` in
// CL): the D3D format of the mgBitmap format flags, the swizzled or the
// linear one for the uncompressed formats; -1 (as unsigned) for others.
std::uint32_t bitmapFlagsToD3DFormat(std::uint32_t flags, bool swizzled);

// MA 0x0003ec30 CreateTextureFromBitmap: a one-level texture holding a
// 32-bit bitmap's pixels (A8R8G8B8 when swizzled, LIN_A8R8G8B8 otherwise),
// copied row by row when the pitches differ; null for other bitmaps.
std::unique_ptr<xgfx::Texture> createTextureFromBitmap(xgfx::Device* device, const fmt::PicImage* bitmap);

// MA 0x0003f070 ParseTextureConversionOptions (the text in EAX, the dither
// mode in EDI): the space-separated options, case-insensitive: /dt:<kernel>
// into the dither mode's bits 0-2 (with the original's masks), /ser its bit
// 3, /bd:8888|565|1555|4444|dxt1|dxt3|dxt5 into the format flags, /ver:<f>,
// /mipmaps. True when an option is not known (the parse goes on), or for no
// text.
bool parseTextureConversionOptions(const char* text, std::uint32_t* flags, float* version, bool* mipmaps,
                                   std::uint32_t* dither);

// MA 0x0003f020 mgD3DTexture::ReportOutOfMemory: "<what> Ran Out Of Memory!"
// through Verify (after the texture manager's memory is totalled).
void reportTextureOutOfMemory(const char* what, const char* file, int line);

} // namespace ma::engine
