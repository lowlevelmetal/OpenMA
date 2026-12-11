#pragma once

// Direct3D 8 (Xbox) resources over the RHI: textures and cube textures with
// the Xbox texture formats and memory layouts, surfaces, vertex buffers and
// index buffers.
//
// Locking returns memory in the Xbox's layout, as the game writes it:
// swizzled formats in Morton order per level (Swizzle.h), linear (LIN_)
// formats in rows whose pitch is a multiple of 64 bytes, DXT formats as
// rows of 4x4 blocks. Unlocking converts the level to what the RHI stores
// and uploads it. Formats the RHI has no storage for are converted on the
// CPU (R6G5B5, LIN_R5G5B5A1, YUY2 and UYVY to A8R8G8B8, AL8 to A8L8).

#include "render/Device.h"
#include "xgfx/XboxD3D.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace ma::xgfx {

class Device;
class Texture;

struct XboxFormatInfo {
    std::uint32_t format = D3DFMT_UNKNOWN;
    render::TextureFormat storage = render::TextureFormat::A8R8G8B8; // what the RHI keeps
    std::uint8_t bytesPerTexel = 0;                                  // 0 for the block-compressed formats
    bool swizzled = false;
    bool compressed = false;
    bool depth = false;
    const char* name = "";
};

// The format's facts, or nullptr for formats xgfx cannot use (P8 without a
// device palette, F24S8/F16/D16).
const XboxFormatInfo* xboxFormatInfo(std::uint32_t format);

// One row of YUY2 (Y0 U Y1 V) or, with `uyvy`, UYVY (U Y0 V Y1) texels as
// the texture unit samples them: `width` texels (a pair shares its U and V)
// to B8G8R8A8 (A8R8G8B8's bytes), alpha 255. BT.601 with studio range
// (Y 16..235, chroma 16..240), in the 8-bit integer form of Microsoft's
// documentation of the YUV formats (inferred: the NV2A's own conversion is
// not documented).
void yuvRowToBgra(bool uyvy, const std::byte* src, std::uint32_t width, std::byte* bgra);

struct D3DLOCKED_RECT {
    std::int32_t Pitch = 0;
    void* pBits = nullptr;
};

struct D3DSURFACE_DESC {
    std::uint32_t Format = D3DFMT_UNKNOWN;
    std::uint32_t Usage = 0;
    std::uint32_t Width = 0;
    std::uint32_t Height = 0;
};

// A render target or depth buffer, or one level (face) of a texture.
class Surface {
public:
    enum class Kind { TextureLevel, BackBuffer, DepthBuffer, Image };

    Kind kind() const { return m_kind; }
    D3DSURFACE_DESC GetDesc() const { return m_desc; }
    Texture* texture() const { return m_texture; }
    std::uint32_t level() const { return m_level; }
    std::uint32_t face() const { return m_face; }
    // The RHI depth texture of an image (depth) surface.
    render::TextureHandle depthTexture() const { return m_depth; }

private:
    friend class Device;
    friend class Texture;
    Kind m_kind = Kind::TextureLevel;
    D3DSURFACE_DESC m_desc;
    Texture* m_texture = nullptr;
    std::uint32_t m_level = 0;
    std::uint32_t m_face = 0;
    render::TextureHandle m_depth;
    render::Device* m_rhi = nullptr; // owns m_depth (image surfaces)

public:
    Surface() = default;
    ~Surface();
    Surface(const Surface&) = delete;
    Surface& operator=(const Surface&) = delete;
};

// A 2D or cube texture (D3DTexture / D3DCubeTexture).
class Texture {
public:
    ~Texture();
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    std::uint32_t Width() const { return m_width; }
    std::uint32_t Height() const { return m_height; }
    std::uint32_t GetLevelCount() const { return m_levels; }
    std::uint32_t Format() const { return m_format; }
    bool IsCube() const { return m_cube; }
    // A linear format (LIN_, YUY2, UYVY): rows in memory, sampled with
    // texel coordinates (0..width, 0..height) where the swizzled and DXT
    // formats take 0..1 (inferred from the engine, which passes texels for
    // them: MA 0x00048d00, MA 0x00206cd0).
    bool IsLinear() const { return m_info && !m_info->swizzled && !m_info->compressed && !m_info->depth; }
    D3DSURFACE_DESC GetLevelDesc(std::uint32_t level) const;

    // The level's memory in the Xbox layout (face: D3DCUBEMAP_FACES order).
    D3DLOCKED_RECT LockRect(std::uint32_t level, std::uint32_t face = 0);
    // Converts and uploads the level.
    void UnlockRect(std::uint32_t level, std::uint32_t face = 0);
    // Replaces a level from Xbox-layout bytes (LockRect + copy + UnlockRect).
    bool SetLevelData(std::uint32_t level, std::uint32_t face, std::span<const std::byte> data);

    Surface* GetSurfaceLevel(std::uint32_t level, std::uint32_t face = 0);

    // The size in bytes and the pitch of a level in the Xbox layout.
    std::size_t levelSize(std::uint32_t level) const;
    std::uint32_t levelPitch(std::uint32_t level) const;

    render::TextureHandle handle() const { return m_handle; }
    bool renderTarget() const { return m_renderTarget; }

    // OpenMA development aid: the file the texture was loaded from, which
    // the draw trace (OPENMA_DEBUG_XGFX_TRACE) names and the draw filter
    // (OPENMA_DEBUG_XGFX_SKIP) matches. Drawing does not depend on it.
    void setDebugName(std::string name) { m_debugName = std::move(name); }
    const std::string& debugName() const { return m_debugName; }

private:
    friend class Device;
    Texture() = default;

    std::string m_debugName;
    render::Device* m_rhi = nullptr;
    render::TextureHandle m_handle;
    std::uint32_t m_width = 0, m_height = 0, m_levels = 1, m_format = D3DFMT_UNKNOWN;
    bool m_cube = false;
    bool m_renderTarget = false;
    std::uint32_t m_usage = 0;
    const XboxFormatInfo* m_info = nullptr;
    std::vector<std::vector<std::byte>> m_data; // face-major, then level
    std::vector<std::unique_ptr<Surface>> m_surfaces;
};

// A vertex buffer (D3DVertexBuffer). The CPU copy is the data; the RHI
// buffer is updated when a draw uses a locked range. A buffer written again
// after a draw in the same frame is drawn from per-frame memory from then on
// (the RHI applies buffer updates before a frame's draws).
class VertexBuffer {
public:
    ~VertexBuffer();
    VertexBuffer(const VertexBuffer&) = delete;
    VertexBuffer& operator=(const VertexBuffer&) = delete;

    std::byte* Lock(std::uint32_t offset = 0, std::uint32_t size = 0);
    void Unlock();
    std::uint32_t size() const { return static_cast<std::uint32_t>(m_data.size()); }
    const std::byte* data() const { return m_data.data(); }

private:
    friend class Device;
    VertexBuffer() = default;

    render::Device* m_rhi = nullptr;
    render::BufferHandle m_handle;
    std::vector<std::byte> m_data;
    std::uint32_t m_lockOffset = 0, m_lockSize = 0;
    std::uint32_t m_dirtyBegin = 0, m_dirtyEnd = 0;
    std::uint64_t m_lastDrawFrame = ~std::uint64_t{0};
    const std::uint64_t* m_frame = nullptr; // the device's frame counter
    bool m_volatile = false;
};

// An index buffer (D3DIndexBuffer, 16-bit indices). Draws take index data by
// pointer (DrawIndexedVertices), as on the Xbox.
class IndexBuffer {
public:
    std::uint16_t* Lock(std::uint32_t offset = 0) { return m_data.data() + offset / 2; }
    void Unlock() {}
    std::uint32_t size() const { return static_cast<std::uint32_t>(m_data.size() * 2); }
    const std::uint16_t* data() const { return m_data.data(); }

private:
    friend class Device;
    IndexBuffer() = default;
    std::vector<std::uint16_t> m_data;
};

} // namespace ma::xgfx
