#pragma once

// The per-case context of rendertest --conformance (Conformance.h): the
// case's resources, its probes (pixels checked against values computed on
// the CPU) and errors, and an xgfx device for the cases that draw the way
// the game does (XgfxCases.cpp).

#include "render/Device.h"
#include "xgfx/Device.h"

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <type_traits>
#include <vector>

namespace conformance {

using namespace ma::render;

inline constexpr std::uint32_t kWidth = 320;
inline constexpr std::uint32_t kHeight = 240;
inline constexpr float kW = 320.0f;
inline constexpr float kH = 240.0f;

// The back buffer the xgfx cases draw in (the game's): twice the scene
// target, so every position and size goes through xgfx's scaling.
inline constexpr std::uint32_t kXgfxWidth = 640;
inline constexpr std::uint32_t kXgfxHeight = 480;

// XYZRHW | DIFFUSE | TEX1.
struct TV {
    float x, y, z, rhw;
    std::uint32_t color;
    float u, v;
};
inline constexpr std::uint32_t kFvfT = Fvf::XYZRHW | Fvf::Diffuse | Fvf::texCount(1);

struct Rgb {
    int r = 0, g = 0, b = 0;
};

struct Probe {
    int x, y;
    Rgb expected;
    int tolerance;
    std::string what;
};

// One case's resources and probes.
class Ctx {
public:
    explicit Ctx(Device& dev, std::uint32_t msaa = 1) : m_dev(dev), m_msaa(msaa) {}
    ~Ctx() {
        // xgfx resources first, then the xgfx device, then the RHI's.
        m_xgfxTextures.clear();
        m_xgfxBuffers.clear();
        m_xgfxSurfaces.clear();
        m_xgfx.reset();
        for (TextureHandle t : m_textures)
            m_dev.destroyTexture(t);
        for (BufferHandle b : m_buffers)
            m_dev.destroyBuffer(b);
        for (ShaderHandle s : m_shaders)
            m_dev.destroyShader(s);
    }
    Ctx(const Ctx&) = delete;
    Ctx& operator=(const Ctx&) = delete;

    Device& dev() { return m_dev; }
    // The scene target's samples (--msaa).
    std::uint32_t msaa() const { return m_msaa; }
    std::vector<Probe>& probes() { return m_probes; }
    std::vector<std::string>& errors() { return m_errors; }

    TextureHandle texture(const TextureDesc& desc, std::span<const TextureData> data = {}) {
        const TextureHandle h = m_dev.createTexture(desc, data);
        if (!h)
            m_errors.push_back("cannot create texture " + desc.debugName);
        m_textures.push_back(h);
        return h;
    }
    BufferHandle buffer(BufferKind kind, std::span<const std::byte> data) {
        const BufferHandle h = m_dev.createBuffer(kind, data.size(), data.data());
        m_buffers.push_back(h);
        return h;
    }
    // A shader of the plain cases (Conformance.cpp).
    ShaderHandle shader(const char* body, TextureKind tex0 = TextureKind::Tex2D, const char* extra = "");

    void probe(int x, int y, Rgb rgb, std::string what, int tolerance = 4) {
        m_probes.push_back({x, y, rgb, tolerance, std::move(what)});
    }

    // Starts the scene with a clear and the default viewport.
    void scene(Rgb clearColor = {64, 96, 128}) {
        ClearValues cv;
        cv.color = {clearColor.r / 255.0f, clearColor.g / 255.0f, clearColor.b / 255.0f, 1.0f};
        m_dev.beginScene(cv);
    }

    template <class V>
    void drawVerts(std::span<const V> verts, std::uint32_t fvf, const PipelineState& state, ShaderHandle sh,
                   const std::array<TextureBinding, kMaxTextureStages>& textures = {},
                   const FixedState& fixed = {}, std::span<const std::uint16_t> indices = {},
                   const DrawCall* proto = nullptr) {
        DrawCall c = proto ? *proto : DrawCall{};
        c.state = state;
        c.shader = sh;
        c.layout = *VertexLayout::fromFvf(fvf);
        c.vertices = m_dev.uploadTransient(BufferKind::Vertex, verts);
        if (!indices.empty()) {
            c.indices = m_dev.uploadTransient(BufferKind::Index, indices);
            c.count = static_cast<std::uint32_t>(indices.size());
        } else {
            c.count = static_cast<std::uint32_t>(verts.size());
        }
        c.textures = textures;
        c.fixed = fixed;
        m_dev.draw(c);
    }
    void draw(std::span<const TV> verts, const PipelineState& state, ShaderHandle sh,
              const std::array<TextureBinding, kMaxTextureStages>& textures = {},
              const FixedState& fixed = {}) {
        drawVerts(verts, kFvfT, state, sh, textures, fixed);
    }

    // --- xgfx ---
    // The case's xgfx device (a 640x480 back buffer over the 320x240 scene,
    // or the back buffer the first call names), made on first use; it lives
    // until the frame has been captured.
    ma::xgfx::Device& xgfx(std::uint32_t backBufferWidth = kXgfxWidth,
                           std::uint32_t backBufferHeight = kXgfxHeight) {
        if (!m_xgfx) {
            ma::xgfx::D3DPRESENT_PARAMETERS pp;
            pp.BackBufferWidth = backBufferWidth;
            pp.BackBufferHeight = backBufferHeight;
            m_xgfx = std::make_unique<ma::xgfx::Device>(m_dev, pp);
        }
        return *m_xgfx;
    }
    // Keeps an xgfx resource alive for the case (null: an error).
    template <class T>
    T* keep(std::unique_ptr<T> resource, const char* what) {
        T* p = resource.get();
        if (!p)
            m_errors.push_back(std::string("xgfx: cannot create ") + what + ": " + xgfx().lastError());
        if constexpr (std::is_same_v<T, ma::xgfx::Texture>)
            m_xgfxTextures.push_back(std::move(resource));
        else if constexpr (std::is_same_v<T, ma::xgfx::VertexBuffer>)
            m_xgfxBuffers.push_back(std::move(resource));
        else
            m_xgfxSurfaces.push_back(std::move(resource));
        return p;
    }
    // A probe in back-buffer pixels of the xgfx device.
    void probeXgfx(float x, float y, Rgb rgb, std::string what, int tolerance = 4) {
        probe(static_cast<int>(x * kW / static_cast<float>(kXgfxWidth)),
              static_cast<int>(y * kH / static_cast<float>(kXgfxHeight)), rgb, std::move(what), tolerance);
    }

private:
    Device& m_dev;
    std::uint32_t m_msaa = 1;
    std::vector<TextureHandle> m_textures;
    std::vector<BufferHandle> m_buffers;
    std::vector<ShaderHandle> m_shaders;
    std::vector<Probe> m_probes;
    std::vector<std::string> m_errors;
    std::unique_ptr<ma::xgfx::Device> m_xgfx;
    std::vector<std::unique_ptr<ma::xgfx::Texture>> m_xgfxTextures;
    std::vector<std::unique_ptr<ma::xgfx::VertexBuffer>> m_xgfxBuffers;
    std::vector<std::unique_ptr<ma::xgfx::Surface>> m_xgfxSurfaces;
};

// The xgfx cases (XgfxCases.cpp): Direct3D 8 (Xbox) state through xgfx, on
// both backends.
void caseXgfxLighting(Ctx& c);
void caseXgfxStages(Ctx& c);
void caseXgfxUnsetStages(Ctx& c);
void caseXgfxFog(Ctx& c);
void caseXgfxStencil(Ctx& c);
void caseXgfxPoints(Ctx& c);
void caseXgfxPointLimit(Ctx& c);
void caseXgfxVertexProgram(Ctx& c);
void caseXgfxCombiners(Ctx& c);
void caseXgfxTargets(Ctx& c);
void caseXgfxBuffers(Ctx& c);
void caseXgfxTexelCopy(Ctx& c);
void caseXgfxScreenEdges1x(Ctx& c);
void caseXgfxScreenEdges2x(Ctx& c);
void caseXgfxScreenEdges125(Ctx& c);

} // namespace conformance
