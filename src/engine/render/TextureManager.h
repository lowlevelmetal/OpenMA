#pragma once

// The texture manager (vtable 0x2ea854 under the cache root 0x31a834; 0xc
// bytes): the renderer's +0x28. It makes the textures (cache type: any), keeps
// a list of them, which their destructors leave, and dumps statistics.
//
// Its Find, CreateTexture, CreateRenderTarget and the before-reset pass (MA
// 0x0003b0e0, 0x0003b300, 0x0003b3b0, 0x0003b210) sit in unit E05's range
// and are E05's; the renderer reaches them through its pending stubs.

#include "engine/core/ResourceCache.h"

#include <cstdint>
#include <list>

namespace ma::xgfx {
class Device;
}

namespace ma::engine {

class mgD3DTexture;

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
