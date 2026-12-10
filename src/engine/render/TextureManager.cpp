#include "engine/render/TextureManager.h"

#include "core/StringUtil.h"
#include "engine/core/Debug.h"
#include "engine/core/FrameHashTable.h"
#include "engine/render/materials/VertexDeclaration.h"
#include "engine/render/mgD3DDevice.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgD3DTexture.h"
#include "fmt/EnginePath.h"
#include "xgfx/XboxD3D.h"

#include <string>
#include <string_view>

namespace ma::engine {

namespace {

// The C runtime's _makepath (replaced), by its documented behaviour: the
// drive's letter and ':', the directory with a '\' added when it ends in
// neither separator, the name, the extension with a '.' added when it has
// none.
std::string makePath(std::string_view drive, std::string_view dir, std::string_view name,
                     std::string_view ext) {
    std::string path;
    if (!drive.empty()) {
        path += drive.front();
        path += ':';
    }
    if (!dir.empty()) {
        path += dir;
        if (dir.back() != '\\' && dir.back() != '/')
            path += '\\';
    }
    path += name;
    if (!ext.empty()) {
        if (ext.front() != '.')
            path += '.';
        path += ext;
    }
    return path;
}

} // namespace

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

// MA 0x0003b0e0 TextureManager::Find. The other name is made with
// _splitpath and _makepath (the C runtime's, replaced) of the name's parts
// and the swapped extension; the extensions are compared with _stricmp.
// FrameHashTable::Get brackets the work (the profiler's scope; the empty
// name returns after the first). The texture is the resource interface's
// object (the interface's address less 4).
bool TextureManager::find(const char* name, mgTexture** out) {
    FrameHashTable::get();                // MA 0x00021f40
    if (name == nullptr || *name == '\0') // OpenMA: a null name as an empty one
        return true;
    bool cached = false;
    CachedResource* found = findOrLoad(name, &cached, 0); // slot 2
    if (found == nullptr) {
        const fmt::SplitPath parts = fmt::cSplitPath(name);
        const char* swapped = nullptr;
        if (str::iequals(parts.ext, ".mgp"))
            swapped = ".tif";
        else if (str::iequals(parts.ext, ".tif"))
            swapped = ".mgp";
        if (swapped != nullptr) {
            const std::string other = makePath(parts.drive, parts.dir, parts.name, swapped);
            found = findOrLoad(other.c_str(), &cached, 0); // slot 2
        }
        if (found == nullptr) {
            FrameHashTable::get(); // MA 0x00021f40
            return false;
        }
    }
    *out = static_cast<mgD3DTexture*>(found);
    FrameHashTable::get(); // MA 0x00021f40
    return true;
}

// MA 0x0003b300 TextureManager::CreateTexture. The power-of-two tests are
// the 32-bit `x & (x - 1)`. When the manager makes no texture the original
// also walks its list to the end (a count the retail build dropped).
bool TextureManager::createTexture(std::int32_t width, std::int32_t height, std::int32_t levels,
                                   std::int32_t format, std::int32_t usage, mgTexture** out) {
    const auto w = static_cast<std::uint32_t>(width);
    const auto h = static_cast<std::uint32_t>(height);
    if (levels > 1 && ((w & (w - 1u)) != 0 || (h & (h - 1u)) != 0))
        levels = 1;
    CachedResource* resource = createResource(nullptr, 0); // slot 4
    if (resource == nullptr) {
        memoryUsed(); // MA 0x0003b240 (its result dropped)
        return false;
    }
    auto* texture = static_cast<mgD3DTexture*>(resource);
    if (!texture->create(width, height, levels, format, usage, 0)) { // MA 0x0003e8a0
        delete resource;                                             // the interface's slot 0 with 1
        return false;
    }
    texture->addRef(); // slot 9
    *out = texture;
    return true;
}

// MA 0x0003b3b0 TextureManager::CreateRenderTarget. The display settings
// are the renderer's (Renderer::Instance, slot 3, into a DisplaySettings
// made by MA 0x000336b0).
bool TextureManager::createRenderTarget(std::int32_t width, std::int32_t height, bool linear,
                                        mgTexture** out) {
    DisplaySettings settings;
    mgD3DRenderer::instance()->getDisplaySettings(&settings);
    std::int32_t format = 0;
    if (settings.depthMode == 1)
        format = linear ? 9 : 3; // LIN_R5G6B5, R5G6B5
    else
        format = linear ? 7 : 1;                            // LIN_X8R8G8B8, X8R8G8B8
    return createTexture(width, height, 1, format, 1, out); // MA 0x0003b300 (usage 1: RENDERTARGET)
}

// MA 0x0003b210: every texture is asked, whatever the others answered.
bool TextureManager::beforeReset() {
    bool all = true;
    for (const Entry& entry : m_textures) {
        const bool ready = entry.texture->beforeReset(); // slot 11
        all = all && ready;
    }
    return all;
}

// MA 0x0003b240. A level whose description fails adds nothing; level 0's
// description is asked for once more after each texture's (its result
// dropped).
std::int32_t TextureManager::memoryUsed() const {
    std::int32_t total = 0;
    std::int32_t size = 0, width = 0, height = 0;
    std::uint32_t format = 0;
    for (const Entry& entry : m_textures) {
        const mgD3DTexture* texture = entry.texture;
        const std::int32_t levels = texture->levelCount(); // MA 0x0003eeb0
        std::int32_t bytes = 0;
        for (std::int32_t level = 0; level < levels; ++level) {
            if (texture->levelDesc(static_cast<std::uint32_t>(level), &size, &width, &height,
                                   &format)) // MA 0x0003ef10
                bytes += size;
        }
        total += 0x20 + bytes;
        texture->levelDesc(0, &size, &width, &height, &format); // MA 0x0003ef10
    }
    return total;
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
