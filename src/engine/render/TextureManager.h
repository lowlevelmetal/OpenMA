#pragma once

// The texture manager (vtable 0x2ea854 under the cache root 0x31a834; 0xc
// bytes): the renderer's +0x28. It makes the textures (cache type: any), keeps
// a list of them, which their destructors leave, finds textures by file
// (renderer slot 16), makes empty ones and render targets (slots 15 and 61),
// tells them a device reset is coming (slot 2) and dumps statistics.

#include "engine/core/ResourceCache.h"

#include <cstdint>
#include <list>

namespace ma::xgfx {
class Device;
}

namespace ma::engine {

class mgD3DTexture;
class mgTexture;

class TextureManager : public ResourceCache {
public:
    // A texture of the list, with its resource interface (what the cache's
    // slot 3 is given, from the texture's destructor).
    struct Entry {
        mgD3DTexture* texture = nullptr;
        CachedResource* resource = nullptr;
    };
    // DumpStats's printer (printf-like; Debug::Printf by default).
    using Printer = void (*)(const char* format, ...);

    // MA 0x0003b8b0 TextureManager::TextureManager(device): an empty list.
    explicit TextureManager(xgfx::Device* device);
    // slot 0: MA 0x0003b990 (deleting), MA 0x0003b910: every texture deleted
    // (MA 0x0003abc0, unit E05), the list freed.
    ~TextureManager() override;

    // slot 3 MA 0x0003b860: the CRC forgotten (MA 0x001ff630), then the
    // texture taken out of the list; true when it was in it.
    bool forget(CachedResource* resource) override;
    // slot 4 MA 0x0003ad90: a new texture of this manager (TextureHeap,
    // 0x4c bytes), as its resource interface.
    CachedResource* createResource(const char* name, std::int32_t type) override;

    // MA 0x0003b0e0 TextureManager::Find(name, out): the texture of the
    // file with a new reference (FindOrLoadByCrc, slot 2); when there is
    // none, the same name with .mgp and .tif swapped (either case). True for
    // an empty name, which leaves `out` alone; false when neither loads.
    bool find(const char* name, mgTexture** out);
    // MA 0x0003b300 TextureManager::CreateTexture(width, height, levels,
    // format index, usage index, out): one level when a side is not a power
    // of two; a new texture (slot 4) made empty (mgD3DTexture::Create) and
    // referenced into `out`, or deleted (false). When no texture can be made
    // the memory is totalled (MA 0x0003b240, dropped) and false returned.
    bool createTexture(std::int32_t width, std::int32_t height, std::int32_t levels, std::int32_t format,
                       std::int32_t usage, mgTexture** out);
    // MA 0x0003b3b0 TextureManager::CreateRenderTarget(width, height,
    // linear, out): a one-level render target (usage index 1) of the back
    // buffer's depth: X8R8G8B8 (format index 1, LIN_ 7) for 32-bit colour,
    // R5G6B5 (3, LIN_ 9) for the 16-bit mode (DisplaySettings +0x08 == 1).
    bool createRenderTarget(std::int32_t width, std::int32_t height, bool linear, mgTexture** out);
    // MA 0x0003b210: every texture's slot 11 (before the device is reset),
    // in list order; true when every one said true.
    bool beforeReset();
    // MA 0x0003b240: the bytes of every texture's levels plus 0x20 for each
    // texture.
    std::int32_t memoryUsed() const;

    // MA 0x0003b420 TextureManager::DumpStats(printer): one line per texture
    // (name, format, size, levels, bytes, references), then the totals, the
    // shared textures (more than one reference), the bytes per format class
    // (32, 16, 15, 12 bits, DXT, other) and the reference-count histogram.
    // True when the textures use any memory.
    bool dumpStats(Printer printer);

    xgfx::Device* device() const { return m_device; }
    // MA 0x0003abc0 (ICF with MaterialManager::DeleteAll): every texture
    // deleted. True.
    bool deleteAll();
    const std::list<Entry>& textures() const { return m_textures; }

private:
    friend class mgD3DTexture;

    // MA 0x0003b9b0: the texture at the end of the list (the node kept at
    // the texture's +0x48).
    void add(mgD3DTexture* texture, CachedResource* resource);

    xgfx::Device* m_device = nullptr; // +0x04
    std::list<Entry> m_textures;      // +0x08
};

} // namespace ma::engine
