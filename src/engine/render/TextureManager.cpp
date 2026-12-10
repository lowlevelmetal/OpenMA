#include "engine/render/TextureManager.h"

#include "engine/core/Debug.h"
#include "engine/render/E04Pending.h"
#include "engine/render/materials/VertexDeclaration.h"
#include "engine/render/mgD3DTexture.h"
#include "xgfx/XboxD3D.h"

#include <string>

namespace ma::engine {

// MA 0x0003b8b0 TextureManager::TextureManager
TextureManager::TextureManager(xgfx::Device* device) : m_device(device) {}

// MA 0x0003b910 (MA 0x0003b990 deleting)
TextureManager::~TextureManager() {
    if (!m_textures.empty())
        deleteAll(); // MA 0x0003abc0
}

// MA 0x0003abc0 (the /OPT:ICF body MaterialManager::DeleteAll shares, unit
// E05): every texture deleted; each leaves the list through its destructor
// (slot 3, forget).
bool TextureManager::deleteAll() {
    while (!m_textures.empty())
        delete m_textures.front().resource;
    return true;
}

// MA 0x0003b9b0
void TextureManager::add(mgD3DTexture* texture, CachedResource* resource) {
    m_textures.push_back({texture, resource});
}

// MA 0x0003b860
bool TextureManager::forget(CachedResource* resource) {
    ResourceCache::forget(resource); // MA 0x001ff630
    for (auto it = m_textures.begin(); it != m_textures.end(); ++it) {
        if (it->resource == resource) {
            m_textures.erase(it);
            return true;
        }
    }
    return false;
}

// MA 0x0003ad90
CachedResource* TextureManager::createResource(const char* name, std::int32_t type) {
    (void)name;
    (void)type;
    return new mgD3DTexture(m_device, this); // TextureHeap::Alloc(0x4c)
}

// MA 0x0003b420 TextureManager::DumpStats. The format classes by level 0's
// format: 32 bits (A8R8G8B8, X8R8G8B8), 16 (R5G6B5), 15 (A1R5G5B5,
// X1R5G5B5), 12 (A4R4G4B4), DXT (DXT1, DXT3, DXT5), other (the linear
// formats among them). Kilobytes are the bytes / 1024 rounded toward zero.
bool TextureManager::dumpStats(Printer printer) {
    if (printer == nullptr)
        printer = &debugPrintfDirect; // Debug::Printf
    std::int32_t refHistogram[11] = {};
    std::int32_t classBytes[6] = {};
    std::int32_t classCount[6] = {};
    std::int32_t total = 0;
    std::int32_t shared = 0;
    std::int32_t sharedBytes = 0;
    printer("Name, Format, WidthxHeight, Mip levels, Size in bytes, Ref count\n");
    for (const Entry& entry : m_textures) {
        mgD3DTexture* texture = entry.texture;
        const std::int32_t levels = texture->levelCount(); // MA 0x0003eeb0
        const std::int32_t refs = texture->refCount();     // slot 8
        if (refs > 1) {
            ++shared;
            sharedBytes += texture->dataSize(); // slot 7
        }
        ++refHistogram[refs < 10 ? (refs < 0 ? 0 : refs) : 10];
        const std::int32_t size = texture->dataSize(); // slot 7
        std::int32_t levelBytes = 0, width = 0, height = 0;
        std::uint32_t format = 0;
        texture->levelDesc(0, &levelBytes, &width, &height, &format); // MA 0x0003ef10
        int bucket = 5;
        switch (format) {
        case xgfx::D3DFMT_A8R8G8B8:
        case 0x07: // X8R8G8B8
            bucket = 0;
            break;
        case 0x05: // R5G6B5
            bucket = 1;
            break;
        case xgfx::D3DFMT_A1R5G5B5:
        case 0x03: // X1R5G5B5
            bucket = 2;
            break;
        case xgfx::D3DFMT_A4R4G4B4:
            bucket = 3;
            break;
        case xgfx::D3DFMT_DXT1:
        case xgfx::D3DFMT_DXT3:
        case xgfx::D3DFMT_DXT5:
            bucket = 4;
            break;
        default:
            break;
        }
        classBytes[bucket] += size;
        ++classCount[bucket];
        total += size;
        const std::string formatName(d3dFormatName(static_cast<std::int32_t>(format))); // MA 0x0003ae00
        const char* name = texture->name();                                             // slot 6
        printer("%s, %s, %dx%d, %d, %d, %d\n", name != nullptr ? name : "", formatName.c_str(), width, height,
                levels, size, refs);
    }
    printer("Summary:\n");
    const std::string totalKb = std::to_string(total / 1024);
    const std::string count = std::to_string(m_textures.size());
    printer("     Total Textures: %s, %s KB\n", count.c_str(), totalKb.c_str());
    const std::string sharedKb = std::to_string(sharedBytes / 1024);
    const std::string sharedCount = std::to_string(shared);
    printer("    Textures Shared: %s, %s KB\n", sharedCount.c_str(), sharedKb.c_str());
    static constexpr const char* kClassLines[6] = {
        "         %3d-32 Bit: %s KB\n", "         %3d-16 Bit: %s KB\n", "         %3d-15 Bit: %s KB\n",
        "         %3d-12 Bit: %s KB\n", "         %3d-DXT'd : %s KB\n", "         %3d-Other : %s KB\n"};
    for (int i = 0; i < 6; ++i) {
        const std::string kb = std::to_string(classBytes[i] / 1024);
        printer(kClassLines[i], classCount[i], kb.c_str());
    }
    printer("Textures with reference count:\n");
    for (int refs = 1; refs <= 9; ++refs)
        printer("      Ref count %d: %d textures\n", refs, refHistogram[refs]);
    printer("      Ref count >=10: %d textures\n", refHistogram[10]);
    return total != 0;
}

} // namespace ma::engine
