#include "xgfx/Resources.h"

#include "render/TextureFormats.h"
#include "xgfx/Swizzle.h"

#include <algorithm>
#include <cstring>

namespace ma::xgfx {

namespace {

using render::TextureFormat;

// Conversions for formats the RHI does not store.
enum class Convert : std::uint8_t { None, AL8, R6G5B5, R5G5B5A1, YUY2, UYVY };

struct FormatEntry {
    XboxFormatInfo info;
    Convert convert = Convert::None;
};

const FormatEntry kFormats[] = {
    {{D3DFMT_L8, TextureFormat::L8, 1, true, false, false, "L8"}},
    {{D3DFMT_AL8, TextureFormat::A8L8, 1, true, false, false, "AL8"}, Convert::AL8},
    {{D3DFMT_A1R5G5B5, TextureFormat::A1R5G5B5, 2, true, false, false, "A1R5G5B5"}},
    {{D3DFMT_X1R5G5B5, TextureFormat::X1R5G5B5, 2, true, false, false, "X1R5G5B5"}},
    {{D3DFMT_A4R4G4B4, TextureFormat::A4R4G4B4, 2, true, false, false, "A4R4G4B4"}},
    {{D3DFMT_R5G6B5, TextureFormat::R5G6B5, 2, true, false, false, "R5G6B5"}},
    {{D3DFMT_A8R8G8B8, TextureFormat::A8R8G8B8, 4, true, false, false, "A8R8G8B8"}},
    {{D3DFMT_X8R8G8B8, TextureFormat::X8R8G8B8, 4, true, false, false, "X8R8G8B8"}},
    {{D3DFMT_A8, TextureFormat::A8, 1, true, false, false, "A8"}},
    {{D3DFMT_A8L8, TextureFormat::A8L8, 2, true, false, false, "A8L8"}},
    {{D3DFMT_R6G5B5, TextureFormat::A8R8G8B8, 2, true, false, false, "R6G5B5"}, Convert::R6G5B5},
    {{D3DFMT_DXT1, TextureFormat::DXT1, 0, false, true, false, "DXT1"}},
    {{D3DFMT_DXT3, TextureFormat::DXT3, 0, false, true, false, "DXT3"}},
    {{D3DFMT_DXT5, TextureFormat::DXT5, 0, false, true, false, "DXT5"}},
    {{D3DFMT_LIN_A1R5G5B5, TextureFormat::A1R5G5B5, 2, false, false, false, "LIN_A1R5G5B5"}},
    {{D3DFMT_LIN_R5G6B5, TextureFormat::R5G6B5, 2, false, false, false, "LIN_R5G6B5"}},
    {{D3DFMT_LIN_A8R8G8B8, TextureFormat::A8R8G8B8, 4, false, false, false, "LIN_A8R8G8B8"}},
    {{D3DFMT_LIN_L8, TextureFormat::L8, 1, false, false, false, "LIN_L8"}},
    {{D3DFMT_LIN_AL8, TextureFormat::A8L8, 1, false, false, false, "LIN_AL8"}, Convert::AL8},
    {{D3DFMT_LIN_X1R5G5B5, TextureFormat::X1R5G5B5, 2, false, false, false, "LIN_X1R5G5B5"}},
    {{D3DFMT_LIN_A4R4G4B4, TextureFormat::A4R4G4B4, 2, false, false, false, "LIN_A4R4G4B4"}},
    {{D3DFMT_LIN_X8R8G8B8, TextureFormat::X8R8G8B8, 4, false, false, false, "LIN_X8R8G8B8"}},
    {{D3DFMT_LIN_A8, TextureFormat::A8, 1, false, false, false, "LIN_A8"}},
    {{D3DFMT_LIN_A8L8, TextureFormat::A8L8, 2, false, false, false, "LIN_A8L8"}},
    {{D3DFMT_LIN_R6G5B5, TextureFormat::A8R8G8B8, 2, false, false, false, "LIN_R6G5B5"}, Convert::R6G5B5},
    {{D3DFMT_LIN_R5G5B5A1, TextureFormat::A8R8G8B8, 2, false, false, false, "LIN_R5G5B5A1"},
     Convert::R5G5B5A1},
    // YUV: linear rows of texel pairs (the movies' textures, BinkMovie's copy
    // format 13).
    {{D3DFMT_YUY2, TextureFormat::A8R8G8B8, 2, false, false, false, "YUY2"}, Convert::YUY2},
    {{D3DFMT_UYVY, TextureFormat::A8R8G8B8, 2, false, false, false, "UYVY"}, Convert::UYVY},
    {{D3DFMT_D24S8, TextureFormat::D24S8, 4, false, false, true, "D24S8"}},
    {{D3DFMT_LIN_D24S8, TextureFormat::D24S8, 4, false, false, true, "LIN_D24S8"}},
};

const FormatEntry* entry(std::uint32_t format) {
    for (const FormatEntry& e : kFormats)
        if (e.info.format == format)
            return &e;
    return nullptr;
}

std::uint8_t expand(std::uint32_t v, int bits) {
    return static_cast<std::uint8_t>((v << (8 - bits)) | (v >> (2 * bits - 8)));
}

// Converts `width` x `height` texels (rows `pitch` bytes apart) to tightly
// packed storage texels.
std::vector<std::byte> convertLevel(Convert c, const std::byte* src, std::uint32_t pitch, std::uint32_t width,
                                    std::uint32_t height) {
    const std::size_t outBpp = c == Convert::AL8 ? 2 : 4;
    std::vector<std::byte> out(std::size_t{width} * height * outBpp);
    for (std::uint32_t y = 0; y < height; ++y) {
        const std::byte* row = src + std::size_t{y} * pitch;
        if (c == Convert::YUY2 || c == Convert::UYVY) {
            yuvRowToBgra(c == Convert::UYVY, row, width, out.data() + std::size_t{y} * width * outBpp);
            continue;
        }
        for (std::uint32_t x = 0; x < width; ++x) {
            std::byte* o = out.data() + (std::size_t{y} * width + x) * outBpp;
            if (c == Convert::AL8) {
                o[0] = row[x]; // A8L8: luminance, then alpha
                o[1] = row[x];
                continue;
            }
            const std::uint32_t v =
                static_cast<std::uint32_t>(row[x * 2]) | (static_cast<std::uint32_t>(row[x * 2 + 1]) << 8);
            std::uint8_t r, g, b, a = 255;
            if (c == Convert::R6G5B5) {
                r = expand((v >> 10) & 0x3F, 6);
                g = expand((v >> 5) & 0x1F, 5);
                b = expand(v & 0x1F, 5);
            } else {
                r = expand((v >> 11) & 0x1F, 5);
                g = expand((v >> 6) & 0x1F, 5);
                b = expand((v >> 1) & 0x1F, 5);
                a = (v & 1) ? 255 : 0;
            }
            o[0] = std::byte{b};
            o[1] = std::byte{g};
            o[2] = std::byte{r};
            o[3] = std::byte{a};
        }
    }
    return out;
}

std::byte clip8(int v) {
    return static_cast<std::byte>(std::clamp(v, 0, 255));
}

} // namespace

void yuvRowToBgra(bool uyvy, const std::byte* src, std::uint32_t width, std::byte* bgra) {
    const int yAt = uyvy ? 1 : 0; // the first texel's Y in a pair
    const int uAt = uyvy ? 0 : 1;
    const int vAt = uyvy ? 2 : 3;
    for (std::uint32_t x = 0; x < width; ++x) {
        const std::byte* pair = src + std::size_t{x / 2} * 4;
        const int c = static_cast<int>(pair[yAt + 2 * static_cast<int>(x & 1)]) - 16;
        const int d = static_cast<int>(pair[uAt]) - 128;
        const int e = static_cast<int>(pair[vAt]) - 128;
        std::byte* o = bgra + std::size_t{x} * 4;
        o[0] = clip8((298 * c + 516 * d + 128) >> 8);
        o[1] = clip8((298 * c - 100 * d - 208 * e + 128) >> 8);
        o[2] = clip8((298 * c + 409 * e + 128) >> 8);
        o[3] = std::byte{255};
    }
}

const XboxFormatInfo* xboxFormatInfo(std::uint32_t format) {
    const FormatEntry* e = entry(format);
    return e ? &e->info : nullptr;
}

Surface::~Surface() {
    if (m_rhi && m_depth)
        m_rhi->destroyTexture(m_depth);
}

Texture::~Texture() {
    if (m_rhi && m_handle)
        m_rhi->destroyTexture(m_handle);
}

D3DSURFACE_DESC Texture::GetLevelDesc(std::uint32_t level) const {
    D3DSURFACE_DESC d;
    d.Format = m_format;
    d.Usage = m_usage;
    d.Width = render::mipDim(m_width, level);
    d.Height = render::mipDim(m_height, level);
    return d;
}

std::uint32_t Texture::levelPitch(std::uint32_t level) const {
    const std::uint32_t w = render::mipDim(m_width, level);
    if (m_info->compressed)
        return render::formatRowBytes(m_info->storage, w);
    if (m_info->swizzled)
        return w * m_info->bytesPerTexel;
    return (w * m_info->bytesPerTexel + 63u) &
           ~63u; // linear rows: 64-byte pitch (inferred, the XDK's alignment)
}

std::size_t Texture::levelSize(std::uint32_t level) const {
    const std::uint32_t h = render::mipDim(m_height, level);
    if (m_info->compressed)
        return render::formatLevelBytes(m_info->storage, render::mipDim(m_width, level), h);
    return std::size_t{levelPitch(level)} * h;
}

D3DLOCKED_RECT Texture::LockRect(std::uint32_t level, std::uint32_t face) {
    D3DLOCKED_RECT r;
    if (level >= m_levels || face >= (m_cube ? 6u : 1u) || m_info->depth)
        return r;
    auto& d = m_data[face * m_levels + level];
    if (d.empty())
        d.resize(levelSize(level));
    r.Pitch = static_cast<std::int32_t>(levelPitch(level));
    r.pBits = d.data();
    return r;
}

void Texture::UnlockRect(std::uint32_t level, std::uint32_t face) {
    if (level >= m_levels || face >= (m_cube ? 6u : 1u) || m_info->depth || !m_rhi)
        return;
    const auto& src = m_data[face * m_levels + level];
    if (src.empty())
        return;
    const std::uint32_t w = render::mipDim(m_width, level), h = render::mipDim(m_height, level);
    const render::Rect rect{0, 0, w, h};
    if (m_info->compressed) {
        m_rhi->updateTexture(m_handle, level, rect, src.data(), 0, face);
        return;
    }
    const std::byte* p = src.data();
    std::uint32_t pitch = levelPitch(level);
    std::vector<std::byte> linear;
    if (m_info->swizzled) {
        linear.resize(std::size_t{w} * h * m_info->bytesPerTexel);
        unswizzle(src.data(), w, h, m_info->bytesPerTexel, linear.data());
        p = linear.data();
        pitch = w * m_info->bytesPerTexel;
    }
    const Convert c = entry(m_format)->convert;
    if (c != Convert::None) {
        const auto converted = convertLevel(c, p, pitch, w, h);
        m_rhi->updateTexture(m_handle, level, rect, converted.data(), 0, face);
        return;
    }
    m_rhi->updateTexture(m_handle, level, rect, p, pitch, face);
}

bool Texture::SetLevelData(std::uint32_t level, std::uint32_t face, std::span<const std::byte> data) {
    const D3DLOCKED_RECT r = LockRect(level, face);
    if (!r.pBits || data.size() < levelSize(level))
        return false;
    std::memcpy(r.pBits, data.data(), levelSize(level));
    UnlockRect(level, face);
    return true;
}

Surface* Texture::GetSurfaceLevel(std::uint32_t level, std::uint32_t face) {
    if (level >= m_levels || face >= (m_cube ? 6u : 1u))
        return nullptr;
    auto& s = m_surfaces[face * m_levels + level];
    if (!s) {
        s = std::make_unique<Surface>();
        s->m_kind = Surface::Kind::TextureLevel;
        s->m_desc = GetLevelDesc(level);
        s->m_texture = this;
        s->m_level = level;
        s->m_face = face;
    }
    return s.get();
}

VertexBuffer::~VertexBuffer() {
    if (m_rhi && m_handle)
        m_rhi->destroyBuffer(m_handle);
}

std::byte* VertexBuffer::Lock(std::uint32_t offset, std::uint32_t size) {
    if (offset > m_data.size())
        return nullptr;
    m_lockOffset = offset;
    m_lockSize = size ? std::min<std::uint32_t>(size, static_cast<std::uint32_t>(m_data.size()) - offset)
                      : static_cast<std::uint32_t>(m_data.size()) - offset;
    return m_data.data() + offset;
}

void VertexBuffer::Unlock() {
    if (m_lockSize == 0)
        return;
    if (m_dirtyBegin == m_dirtyEnd) {
        m_dirtyBegin = m_lockOffset;
        m_dirtyEnd = m_lockOffset + m_lockSize;
    } else {
        m_dirtyBegin = std::min(m_dirtyBegin, m_lockOffset);
        m_dirtyEnd = std::max(m_dirtyEnd, m_lockOffset + m_lockSize);
    }
    if (m_frame && *m_frame == m_lastDrawFrame)
        m_volatile = true;
    m_lockSize = 0;
}

} // namespace ma::xgfx
