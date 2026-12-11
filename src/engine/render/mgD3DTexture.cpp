#include "engine/render/mgD3DTexture.h"

#include "core/Log.h"
#include "engine/core/Debug.h"
#include "engine/core/Memory.h"
#include "engine/core/TiffStream.h"
#include "engine/render/E04Pending.h"
#include "engine/render/TextureManager.h"
#include "engine/render/mgD3DRenderer.h"
#include "fmt/DdsImage.h"
#include "fmt/PicImage.h"
#include "fmt/Scan.h"
#include "vfs/StreamIO.h"
#include "xgfx/Device.h"
#include "xgfx/Resources.h"
#include "xgfx/Swizzle.h"
#include "xgfx/XboxD3D.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <vector>

namespace ma::engine {

namespace {

constexpr const char* kSourceFile = "c:\\mrmake\\buildCore\\src\\GraphicsRenderer\\Xbox\\XTexture.cpp";
constexpr std::uint32_t kOutOfMemory = 0x8007000e; // E_OUTOFMEMORY

mem::Heap* g_textureHeap = nullptr; // 0x367904
mem::Heap* g_dataHeap = nullptr;    // 0x367908
mem::Heap* g_slackHeap = nullptr;   // 0x36790c

bool isPowerOfTwo(std::uint32_t v) {
    return (v & (v - 1)) == 0;
}

std::vector<std::byte> readWhole(vfs::StreamIO& stream) {
    stream.seek(0);
    std::vector<std::byte> bytes(stream.size());
    if (!bytes.empty())
        stream.read(bytes);
    return bytes;
}

// Case-insensitive comparisons (the C runtime's _stricmp, _strnicmp).
bool equalsNoCase(std::string_view a, std::string_view b) {
    if (a.size() != b.size())
        return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    return true;
}

bool startsWithNoCase(std::string_view text, std::string_view prefix) {
    return text.size() >= prefix.size() && equalsNoCase(text.substr(0, prefix.size()), prefix);
}

// OpenMA (the D3DX replacement): the D3D format a DDS surface keeps.
std::uint32_t ddsD3DFormat(fmt::DdsFormat format) {
    switch (format) {
    case fmt::DdsFormat::Dxt1:
        return xgfx::D3DFMT_DXT1;
    case fmt::DdsFormat::Dxt2:
    case fmt::DdsFormat::Dxt3:
        return xgfx::D3DFMT_DXT3;
    case fmt::DdsFormat::Dxt4:
    case fmt::DdsFormat::Dxt5:
        return xgfx::D3DFMT_DXT5;
    default:
        return xgfx::D3DFMT_UNKNOWN;
    }
}

} // namespace

// MA 0x0003e820 TextureHeap::Alloc (the three heaps)
mem::Heap* textureHeap() {
    mem::createHeapOnce(g_textureHeap, 0x7fffffff, "GraphRend\\Textures\\Texture");
    mem::createHeapOnce(g_dataHeap, 0x7fffffff, "GraphRend\\Textures\\Data");
    mem::createHeapOnce(g_slackHeap, 0x7fffffff, "GraphRend\\Textures\\Slack");
    return g_textureHeap;
}

mem::Heap* textureDataHeap() {
    textureHeap();
    return g_dataHeap;
}

mem::Heap* textureSlackHeap() {
    textureHeap();
    return g_slackHeap;
}

void* mgD3DTexture::operator new(std::size_t size) {
    textureHeap();
    return ::operator new(size);
}

void mgD3DTexture::operator delete(void* p) noexcept {
    ::operator delete(p);
}

// MA 0x0003f370 mgD3DTexture::mgD3DTexture
mgD3DTexture::mgD3DTexture(xgfx::Device* device, TextureManager* manager)
    : CachedResource(manager), m_device(device) {
    if (manager != nullptr) // OpenMA: a texture made without a manager (tests)
        manager->add(this, this);
}

// MA 0x0003f420 mgD3DTexture::~mgD3DTexture (MA 0x0003f900 deleting)
mgD3DTexture::~mgD3DTexture() {
    unload(); // MA 0x0003ed80
}

TextureManager* mgD3DTexture::manager() const {
    return static_cast<TextureManager*>(owner());
}

// MA 0x0003e8a0 mgD3DTexture::Create
bool mgD3DTexture::create(std::int32_t width, std::int32_t height, std::int32_t levels,
                          std::int32_t formatIndex, std::int32_t usageIndex, std::int32_t a6) {
    const auto w = static_cast<std::uint32_t>(width);
    const auto h = static_cast<std::uint32_t>(height);
    bool linear = (formatIndex > 6 && formatIndex < 12) || !isPowerOfTwo(w) || !isPowerOfTwo(h);
    if ((!isPowerOfTwo(w) || !isPowerOfTwo(h)) && levels > 1)
        levels = 1;
    // OpenMA: the original indexes both tables unchecked.
    if (formatIndex < 0 || formatIndex >= 19 || usageIndex < 0 || usageIndex >= 3)
        return false;
    const std::uint32_t format = fmt::kEngineTextureFormats[formatIndex];
    const std::uint32_t usage = kTextureUsages[usageIndex];
    textureHeap();
    const std::uint32_t os = mem::bytesInUse(mem::osHeap());
    const std::uint32_t osSlack = mem::bytesInUse(mem::osSlackHeap());
    if (m_device != nullptr) // OpenMA: the original's D3D device is global
        m_texture = m_device->CreateTexture(w, h, static_cast<std::uint32_t>(levels), usage, format);
    const std::uint32_t result = m_texture != nullptr ? 0 : kOutOfMemory;
    if (result == 0) {
        m_linear = linear;
        m_width = width;
        m_height = height;
        m_levels = levels;
        m_a6 = a6;
        m_usageIndex = usageIndex;
        m_formatIndex = formatIndex;
    }
    const std::uint32_t os2 = mem::bytesInUse(mem::osHeap());
    const std::uint32_t osSlack2 = mem::bytesInUse(mem::osSlackHeap());
    mem::removeUsage(mem::osHeap(), os2 - os);
    mem::removeUsage(mem::osSlackHeap(), osSlack2 - osSlack);
    mem::addUsage(g_dataHeap, os2 - os);
    mem::addUsage(g_slackHeap, osSlack2 - osSlack);
    return result == 0;
}

// MA 0x0003ea00
bool mgD3DTexture::lockRect(void** bits, std::int32_t* pitch, std::uint32_t level) {
    if (m_texture == nullptr)
        return false; // D3DERR_INVALIDCALL
    const xgfx::D3DLOCKED_RECT locked = m_texture->LockRect(level);
    *bits = locked.pBits;
    *pitch = locked.Pitch;
    return true;
}

// MA 0x0003ea50
bool mgD3DTexture::unlockRect(std::uint32_t level) {
    if (m_texture == nullptr)
        return false;
    m_texture->UnlockRect(level); // OpenMA: xgfx uploads the level
    return true;
}

// MA 0x0003ef60
bool mgD3DTexture::getSize(std::int32_t* width, std::int32_t* height) {
    if (m_texture == nullptr)
        return false;
    const xgfx::D3DSURFACE_DESC desc = m_texture->GetLevelDesc(0);
    *width = static_cast<std::int32_t>(desc.Width);
    *height = static_cast<std::int32_t>(desc.Height);
    return true;
}

// MA 0x0003eeb0 mgD3DTexture::GetLevelCount
std::int32_t mgD3DTexture::levelCount() const {
    if (m_texture == nullptr)
        return 0;
    return static_cast<std::int32_t>(m_texture->GetLevelCount());
}

// MA 0x0003eec0. The level description's Size is the level's bytes in the
// Xbox layout (xgfx::Texture::levelSize).
std::int32_t mgD3DTexture::dataSize() const {
    const std::int32_t levels = levelCount();
    std::int32_t total = 0;
    for (std::int32_t level = 0; level < levels; ++level)
        total += static_cast<std::int32_t>(m_texture->levelSize(static_cast<std::uint32_t>(level)));
    return total;
}

// MA 0x0003ef10 mgD3DTexture::GetLevelDesc
bool mgD3DTexture::levelDesc(std::uint32_t level, std::int32_t* size, std::int32_t* width,
                             std::int32_t* height, std::uint32_t* format) const {
    if (m_texture == nullptr)
        return false;
    const xgfx::D3DSURFACE_DESC desc = m_texture->GetLevelDesc(level);
    *size = static_cast<std::int32_t>(m_texture->levelSize(level));
    *width = static_cast<std::int32_t>(desc.Width);
    *height = static_cast<std::int32_t>(desc.Height);
    *format = desc.Format;
    return true;
}

// MA 0x0003efa0
void mgD3DTexture::computeCompressionClass() {
    m_compressionClass = 0;
    if (m_texture == nullptr) // OpenMA: the original reads the description unchecked
        return;
    switch (m_texture->GetLevelDesc(0).Format) {
    case xgfx::D3DFMT_A1R5G5B5:
    case xgfx::D3DFMT_DXT1:
        m_compressionClass = 1;
        break;
    case xgfx::D3DFMT_A4R4G4B4:
    case xgfx::D3DFMT_DXT3:
        m_compressionClass = 4;
        break;
    case xgfx::D3DFMT_A8R8G8B8:
    case xgfx::D3DFMT_DXT5:
        m_compressionClass = 8;
        break;
    default:
        break;
    }
}

// MA 0x0003e790
bool mgD3DTexture::setName(const char* name) {
    if (m_name != nullptr)
        mem::free(m_name);
    m_name = mem::duplicate(name, textureHeap()); // MA 0x0001eda0
    return m_name == nullptr;
}

void mgD3DTexture::setFormat(std::uint32_t d3dFormat) {
    m_formatIndex = static_cast<std::int32_t>(fmt::engineTextureFormat(d3dFormat));
    if (m_formatIndex > 5 && m_formatIndex < 12)
        m_linear = true;
}

// MA 0x0003ed80 mgD3DTexture::Release. The original lets the bitmap free
// the memory a PIC texture lives in and releases other textures through D3D;
// xgfx's texture owns its memory either way.
bool mgD3DTexture::unload() {
    mgD3DRenderer::instance();
    m_fromBitmap = false;
    m_texture.reset();
    if (m_name != nullptr) {
        mem::free(m_name);
        m_name = nullptr;
    }
    return true;
}

// MA 0x0003ea70 mgD3DTexture::LoadMGP. The bitmap's levels (already in the
// GPU's layout) are copied into the xgfx texture, which keeps its own memory
// (the original registers the D3D header over the bitmap's). The bitmap
// object (0x54 bytes) and its bits are charged to the Data heap as the
// original's allocations are, and what exceeds the texture's size moves to
// Slack.
bool mgD3DTexture::loadMgp(std::span<const std::byte> file, const char* name) {
    textureHeap();
    const std::uint32_t before = mem::bytesInUse(g_dataHeap);
    auto image = fmt::readPic(file, fmt::pic::kContiguous); // mgBitmap::LoadMGP
    if (!image)
        return false;
    mem::addUsage(g_dataHeap, 0x54 + image->dataSize);
    const std::uint32_t after = mem::bytesInUse(g_dataHeap);
    if (!image->palette.empty()) {
        char message[256];
        std::snprintf(message, sizeof(message), "Image File %s is a palettized image!", name);
        verify(message, kSourceFile, 0x136);
    }
    const std::uint32_t format = fmt::picD3DFormat(image->flags); // mgBitmap::BuildD3DTextureHeader
    if (m_device != nullptr) // OpenMA: the original's D3D device is global
        m_texture = m_device->CreateTexture(image->width, image->height, image->levels, 0, format);
    if (m_texture == nullptr) {
        mem::removeUsage(g_dataHeap, 0x54 + image->dataSize); // the bitmap deleted
        return false;
    }
    const std::vector<fmt::PicLevel> levels = fmt::picLevels(*image);
    for (std::uint32_t level = 0; level < levels.size() && level < m_texture->GetLevelCount(); ++level) {
        const fmt::PicLevel& l = levels[level];
        const std::size_t size = std::min(l.size, m_texture->levelSize(level));
        if (l.offset + size <= image->bits.size())
            m_texture->SetLevelData(level, 0, std::span(image->bits).subspan(l.offset, size));
    }
    m_fromBitmap = true; // +0x24
    m_width = static_cast<std::int32_t>(image->width);
    m_height = static_cast<std::int32_t>(image->height);
    m_levels = static_cast<std::int32_t>(image->levels);
    setFormat(m_texture->GetLevelDesc(0).Format);
    const std::uint32_t slack = (after - before) - static_cast<std::uint32_t>(dataSize()); // slot 7
    mem::removeUsage(g_dataHeap, slack);
    mem::addUsage(g_slackHeap, slack);
    return true;
}

// MA 0x0003f070 ParseTextureConversionOptions. The masks are the original's,
// which do not always clear the kernel's bits ("/dt:stevenson" only sets).
bool parseTextureConversionOptions(const char* text, std::uint32_t* flags, float* version, bool* mipmaps,
                                   std::uint32_t* dither) {
    if (text == nullptr)
        return true;
    bool unknown = false;
    std::string copy(text, std::min<std::size_t>(std::strlen(text), 0x1ff)); // strncpy into 512 bytes
    std::size_t pos = 0;
    while (true) { // strtok(" ")
        pos = copy.find_first_not_of(' ', pos);
        if (pos == std::string::npos)
            break;
        std::size_t end = copy.find(' ', pos);
        if (end == std::string::npos)
            end = copy.size();
        const std::string_view token(copy.data() + pos, end - pos);
        pos = end;
        if (equalsNoCase(token, "/dt:none"))
            *dither &= 0xfffffff0;
        else if (equalsNoCase(token, "/dt:way"))
            *dither = (*dither & 0xfffffff9) | 1;
        else if (equalsNoCase(token, "/dt:floyd"))
            *dither = (*dither & 0xfffffffa) | 2;
        else if (equalsNoCase(token, "/dt:stuki"))
            *dither = (*dither & 0xfffffffb) | 3;
        else if (equalsNoCase(token, "/dt:burkes"))
            *dither = (*dither & 0xfffffffc) | 4;
        else if (equalsNoCase(token, "/dt:sierra"))
            *dither = (*dither & 0xfffffffd) | 5;
        else if (equalsNoCase(token, "/dt:jarvis"))
            *dither = (*dither & 0xfffffffe) | 6;
        else if (equalsNoCase(token, "/dt:stevenson"))
            *dither |= 7;
        else if (equalsNoCase(token, "/ser"))
            *dither |= 8;
        else if (equalsNoCase(token, "/bd:8888"))
            *flags &= 0xfffff8f8;
        else if (equalsNoCase(token, "/bd:565"))
            *flags = (*flags & 0xfffff8f9) | 1;
        else if (equalsNoCase(token, "/bd:1555"))
            *flags = (*flags & 0xfffff8fa) | 2;
        else if (equalsNoCase(token, "/bd:4444"))
            *flags = (*flags & 0xfffff8fb) | 3;
        else if (equalsNoCase(token, "/bd:dxt1"))
            *flags = (*flags & 0xfffff9f8) | 0x100;
        else if (equalsNoCase(token, "/bd:dxt3"))
            *flags = (*flags & 0xfffffbf8) | 0x300;
        else if (equalsNoCase(token, "/bd:dxt5"))
            *flags = (*flags & 0xfffffdf8) | 0x500;
        else if (startsWithNoCase(token, "/ver:")) {
            float value = 0.0f;
            if (fmt::scan(token.substr(5), "%f", &value) == 1)
                *version = value;
        } else if (equalsNoCase(token, "/mipmaps"))
            *mipmaps = true;
        else
            unknown = true;
    }
    return unknown;
}

// MA 0x0003ee00 BitmapFlagsToD3DFormat
std::uint32_t bitmapFlagsToD3DFormat(std::uint32_t flags, bool swizzled) {
    const std::uint32_t f = flags & 0x707;
    switch (f) {
    case 0x000:
        return swizzled ? xgfx::D3DFMT_A8R8G8B8 : xgfx::D3DFMT_LIN_A8R8G8B8; // 0x06, 0x12
    case 0x001:
        return swizzled ? 0x05u : 0x11u; // R5G6B5, LIN_R5G6B5
    case 0x002:
        return swizzled ? 0x02u : 0x10u; // A1R5G5B5, LIN_A1R5G5B5
    case 0x003:
        return swizzled ? 0x04u : 0x1du; // A4R4G4B4, LIN_A4R4G4B4
    case 0x006:
        return swizzled ? 0x07u : 0x1eu; // X8R8G8B8, LIN_X8R8G8B8
    case 0x100:
        return xgfx::D3DFMT_DXT1;
    case 0x200:
    case 0x300:
        return 0x0eu; // DXT3
    case 0x400:
    case 0x500:
        return 0x0fu; // DXT5
    default:
        return 0xffffffffu;
    }
}

// MA 0x0003ec30 CreateTextureFromBitmap
std::unique_ptr<xgfx::Texture> createTextureFromBitmap(xgfx::Device* device, const fmt::PicImage* bitmap) {
    if (bitmap == nullptr || bitmap->bytesPerPixel != 4 || device == nullptr)
        return nullptr;
    const std::uint32_t format = bitmap->isSwizzled() ? xgfx::D3DFMT_A8R8G8B8 : xgfx::D3DFMT_LIN_A8R8G8B8;
    auto texture = device->CreateTexture(bitmap->width, bitmap->height, 1, 0, format);
    if (texture == nullptr)
        return nullptr;
    const xgfx::D3DLOCKED_RECT locked = texture->LockRect(0);
    auto* out = static_cast<std::byte*>(locked.pBits);
    const std::size_t pitch = bitmap->pitch;
    if (static_cast<std::size_t>(locked.Pitch) == pitch) {
        const std::size_t size = std::min(bitmap->bits.size(), pitch * bitmap->height);
        std::memcpy(out, bitmap->bits.data(), size);
    } else {
        for (std::uint32_t row = 0; row < bitmap->height; ++row) {
            const std::size_t offset = pitch * row;
            if (offset + pitch > bitmap->bits.size())
                break;
            std::memcpy(out, bitmap->bits.data() + offset,
                        std::min<std::size_t>(pitch, static_cast<std::size_t>(locked.Pitch)));
            out += locked.Pitch;
        }
    }
    texture->UnlockRect(0); // OpenMA: xgfx uploads the level
    return texture;
}

// MA 0x0003f020 mgD3DTexture::ReportOutOfMemory
void reportTextureOutOfMemory(const char* what, const char* file, int line) {
    mgD3DRenderer* renderer = mgD3DRenderer::instance();
    if (renderer->textureManager() != nullptr)
        renderer->textureManager()->memoryUsed(); // MA 0x0003b240, its result dropped
    char message[256];
    std::snprintf(message, sizeof(message), "%s Ran Out Of Memory!", what);
    verify(message, file, line);
}

// MA 0x0003f590 mgD3DTexture::TIFFLoad
bool mgD3DTexture::tiffLoad(std::span<const std::byte> file, const char* name) {
    (void)name;
    std::string description;
    auto bitmap = e04pending::tiffReaderLoad(file, &description); // TiffReader::Load
    if (!bitmap)
        return false;
    bool mipmaps = false;
    std::uint32_t flags = 0;
    std::uint32_t dither = 0;
    if (description.empty()) {
        dither = 10; // Floyd-Steinberg, serpentine
        mipmaps = true;
        flags = isPowerOfTwo(bitmap->width) && isPowerOfTwo(bitmap->height) ? 0x100 : 0; // DXT1 or 8888
    } else {
        dither = 0;
        flags = 0x100;
        mipmaps = false;
        float version = 0.0f;
        parseTextureConversionOptions(description.c_str(), &flags, &version, &mipmaps, &dither);
    }
    if ((dither & 7) != 0) {
        const std::uint32_t format = flags & 7;
        std::uint32_t target = 0;
        if (format == 1 || (flags & 0x700) != 0)
            target = 0x10;
        else if (format == 2)
            target = 0x20;
        else
            target = format == 3 ? 0x30 : 0;
        e04pending::ditherImage(*bitmap, target | dither); // DitherImage, then MA 0x002030d0
    }
    const bool swizzle = isPowerOfTwo(bitmap->height) && isPowerOfTwo(bitmap->width) && (flags & 0x700) == 0;
    const std::int32_t levels = mipmaps ? levelsDownTo4x4(bitmap->width, bitmap->height) : 1; // MA 0x0003e7e0
    const std::uint32_t format = bitmapFlagsToD3DFormat(flags, swizzle);
    if (m_device != nullptr)
        m_texture = m_device->CreateTexture(bitmap->width, bitmap->height, static_cast<std::uint32_t>(levels),
                                            0, format);
    if (m_texture == nullptr) {
        reportTextureOutOfMemory("mgD3D::Texture::TIFFLoad - CreateTexture", kSourceFile, 0x1fd);
        return false;
    }
    m_width = static_cast<std::int32_t>(bitmap->width);
    m_levels = levels;
    m_height = static_cast<std::int32_t>(bitmap->height);
    setFormat(format);
    if (swizzle)
        e04pending::bitmapSwizzle(*bitmap); // mgBitmap::Swizzle
    std::unique_ptr<xgfx::Texture> source = createTextureFromBitmap(m_device, &*bitmap);
    if (source != nullptr) {
        // D3DXGetDXT3DXT5, then the level-0 surfaces of both.
        const bool loaded = e04pending::d3dxLoadSurfaceFromSurface(m_texture.get(), source.get());
        source.reset(); // D3DResource_Release of the surfaces and the source
        if (loaded && (!mipmaps || e04pending::d3dxFilterTexture(m_texture.get())))
            return true; // the bitmap's memory freed
    }
    m_texture.reset(); // D3DResource_Release
    return false;
}

// MA 0x0003f490 mgD3DTexture::D3DXLoad
bool mgD3DTexture::d3dxLoad(std::span<const std::byte> file, const char* name) {
    std::string error;
    const auto image = fmt::readDds(file, &error);
    if (!image || image->cube || m_device == nullptr) {
        if (image)
            log::warn("render: {}: not a 2D texture", name);
        return false;
    }
    const std::uint32_t blockFormat = ddsD3DFormat(image->format);
    const bool pow2 = isPowerOfTwo(image->width) && isPowerOfTwo(image->height);
    const std::uint32_t format = blockFormat != xgfx::D3DFMT_UNKNOWN ? blockFormat
                                 : pow2                              ? xgfx::D3DFMT_A8R8G8B8
                                                                     : xgfx::D3DFMT_LIN_A8R8G8B8;
    m_texture = m_device->CreateTexture(image->width, image->height, image->levels, 0, format);
    if (m_texture == nullptr) {
        reportTextureOutOfMemory("mgD3D::Texture::D3DXLoad - D3DXCreateTextureFromFileInMemoryEx",
                                 kSourceFile, 0x17f);
        return false;
    }
    for (std::uint32_t level = 0; level < image->levels; ++level) {
        const fmt::DdsSurface* surface = image->surface(0, level);
        if (surface == nullptr)
            break;
        if (blockFormat != xgfx::D3DFMT_UNKNOWN) {
            m_texture->SetLevelData(level, 0, std::span(image->data).subspan(surface->offset, surface->size));
            continue;
        }
        std::vector<std::uint8_t> rgba;
        if (!fmt::decodeDdsSurface(*image, 0, level, rgba, &error))
            break;
        const xgfx::D3DLOCKED_RECT locked = m_texture->LockRect(level);
        std::vector<std::uint8_t> bgra(rgba.size());
        for (std::size_t i = 0; i + 3 < rgba.size(); i += 4) {
            bgra[i] = rgba[i + 2];
            bgra[i + 1] = rgba[i + 1];
            bgra[i + 2] = rgba[i];
            bgra[i + 3] = rgba[i + 3];
        }
        if (pow2) {
            xgfx::swizzle(bgra.data(), surface->width, surface->height, 4, locked.pBits);
        } else {
            for (std::uint32_t row = 0; row < surface->height; ++row)
                std::memcpy(
                    static_cast<std::byte*>(locked.pBits) + static_cast<std::size_t>(locked.Pitch) * row,
                    bgra.data() + std::size_t{row} * surface->width * 4, std::size_t{surface->width} * 4);
        }
        m_texture->UnlockRect(level);
    }
    m_levels = static_cast<std::int32_t>(image->levels);
    m_width = static_cast<std::int32_t>(image->width);
    m_height = static_cast<std::int32_t>(image->height);
    setFormat(format);
    return pow2;
}

// MA 0x0003f920 mgD3DTexture::Load
bool mgD3DTexture::loadResource(const char* name) {
    vfs::StreamIO stream;
    TextureManager* textures = manager();
    if (!stream.open(textures != nullptr ? textures->fileManager() : nullptr, name, vfs::StreamIO::kRead))
        return false;
    // D3DXSetDXT3DXT5(TRUE): D3DX's premultiplied-DXT naming, which only its
    // conversions read (the TIFF and D3DX paths).
    const std::vector<std::byte> bytes = readWhole(stream);
    bool loaded = loadMgp(bytes, name);
    if (!loaded) {
        stream.seek(0);
        if (tiff::isTiffStream(stream))
            loaded = tiffLoad(bytes, name);
        else
            loaded = d3dxLoad(bytes, name);
        if (!loaded)
            return false;
        const auto size = static_cast<std::uint32_t>(dataSize()); // slot 7
        mem::addUsage(g_dataHeap, size);
        const auto again = static_cast<std::uint32_t>(dataSize());
        mem::addUsage(g_slackHeap, again + ((0u - (again & 0xfff)) & 0xfff));
    }
    setName(stream.name().c_str()); // MA 0x0003e790, the stream's name
    if (m_texture != nullptr)       // OpenMA: names the texture in the draw trace
        m_texture->setDebugName(stream.name());
    computeCompressionClass(); // MA 0x0003efa0
    return true;
}

} // namespace ma::engine
