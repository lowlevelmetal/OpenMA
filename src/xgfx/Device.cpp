#include "xgfx/Device.h"

#include "core/File.h"
#include "core/Log.h"
#include "core/StringUtil.h"
#include "render/TextureFormats.h"
#include "xgfx/ShaderGen.h"
#include "xgfx/StateMapping.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <format>
#include <utility>

namespace ma::xgfx {

namespace {

using render::TextureKind;

// The depth range of the D24S8 buffer: the D3D runtime's z scale for
// programs' screen-space positions (inferred: 2^24 - 1).
constexpr float kZScale = 16777215.0f;

// Appends a state key's fields, so that two keys compare equal exactly when
// their fields do (no struct padding).
class KeyWriter {
public:
    void put(std::uint32_t v) { m_key.append(reinterpret_cast<const char*>(&v), sizeof(v)); }
    void tag(char c) { m_key.push_back(c); }
    std::string take() { return std::move(m_key); }

private:
    std::string m_key;
};

void putVec4(std::vector<float>& out, int index, const Vec4& v) {
    const auto i = static_cast<std::size_t>(index) * 4;
    out[i] = v.x;
    out[i + 1] = v.y;
    out[i + 2] = v.z;
    out[i + 3] = v.w;
}
Vec4 toVec4(const D3DCOLORVALUE& c) {
    return {c.r, c.g, c.b, c.a};
}
void putRows(std::vector<float>& out, int index, const Mat44& m, int rows = 4) {
    for (int r = 0; r < rows; ++r)
        putVec4(out, index + r, {m.m[r][0], m.m[r][1], m.m[r][2], m.m[r][3]});
}

// The inverse transpose of a matrix's upper 3x3 (rows), for normals (zero
// for a singular matrix).
Mat44 normalMatrix(const Mat44& a) {
    const float (*m)[4] = a.m;
    const float c00 = m[1][1] * m[2][2] - m[1][2] * m[2][1];
    const float c01 = m[1][2] * m[2][0] - m[1][0] * m[2][2];
    const float c02 = m[1][0] * m[2][1] - m[1][1] * m[2][0];
    const float c10 = m[0][2] * m[2][1] - m[0][1] * m[2][2];
    const float c11 = m[0][0] * m[2][2] - m[0][2] * m[2][0];
    const float c12 = m[0][1] * m[2][0] - m[0][0] * m[2][1];
    const float c20 = m[0][1] * m[1][2] - m[0][2] * m[1][1];
    const float c21 = m[0][2] * m[1][0] - m[0][0] * m[1][2];
    const float c22 = m[0][0] * m[1][1] - m[0][1] * m[1][0];
    const float det = m[0][0] * c00 + m[0][1] * c01 + m[0][2] * c02;
    Mat44 r;
    const float inv = det != 0.0f ? 1.0f / det : 0.0f;
    // inverse = adjugate / det; adjugate = cofactor matrix transposed, so the
    // inverse transpose is the cofactor matrix / det.
    const float c[3][3] = {{c00, c01, c02}, {c10, c11, c12}, {c20, c21, c22}};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            r.m[i][j] = c[i][j] * inv;
    return r;
}

TextureKind kindOf(const Texture* t) {
    return t ? (t->IsCube() ? TextureKind::Cube : TextureKind::Tex2D) : TextureKind::None;
}

// OPENMA_DEBUG_XGFX_TRACE=<first>[-<last>]: the frames (counted by Present
// from 0) whose draws are written to xgfx_trace_<frame>.txt in the working
// folder; {-1, -1} when unset.
std::pair<long long, long long> traceFrames() {
    static const std::pair<long long, long long> range = [] {
        std::pair<long long, long long> r{-1, -1};
        const char* v = std::getenv("OPENMA_DEBUG_XGFX_TRACE");
        if (v == nullptr || *v == '\0')
            return r;
        const auto parts = str::split(v, '-');
        if (parts.empty() || parts.size() > 2)
            return r;
        const auto first = str::parseInt(parts[0]);
        const auto last = parts.size() == 2 ? str::parseInt(parts[1]) : first;
        if (first && last)
            r = {*first, *last};
        return r;
    }();
    return range;
}

// OPENMA_DEBUG_XGFX_SKIP=<text>[,<text>...]: a draw that samples a texture
// whose source file (Texture::debugName) contains one of the texts is not
// drawn, to find out which draws put something on the screen (with
// OPENMA_DEBUG_XGFX_TRACE, which names the textures). Empty when unset.
const std::vector<std::string>& skipTextures() {
    static const std::vector<std::string> list = [] {
        std::vector<std::string> texts;
        const char* v = std::getenv("OPENMA_DEBUG_XGFX_SKIP");
        if (v == nullptr)
            return texts;
        for (const std::string_view part : str::split(v, ','))
            if (!part.empty())
                texts.emplace_back(part);
        return texts;
    }();
    return list;
}

std::string colorText(D3DCOLOR c) {
    return std::format("{:08x}", c);
}

std::string colorText(const D3DCOLORVALUE& c) {
    return std::format("({:.3g} {:.3g} {:.3g} {:.3g})", c.r, c.g, c.b, c.a);
}

} // namespace

Device::Device(render::Device& rhi, const D3DPRESENT_PARAMETERS& parameters) : m_rhi(rhi) {
    for (std::size_t i = 0; i < 256; ++i)
        m_gamma.red[i] = m_gamma.green[i] = m_gamma.blue[i] = static_cast<std::uint8_t>(i);
    Reset(parameters);
}

Device::~Device() {
    closePass();
    for (auto& [size, handle] : m_targetDepth)
        m_rhi.destroyTexture(handle);
    for (auto& [key, handle] : m_shaders)
        if (handle)
            m_rhi.destroyShader(handle);
    if (m_gammaCopy)
        m_rhi.destroyTexture(m_gammaCopy);
    if (m_gammaLut)
        m_rhi.destroyTexture(m_gammaLut);
    if (m_gammaShader)
        m_rhi.destroyShader(m_gammaShader);
}

bool Device::fail(std::string message) {
    log::warn("xgfx: {}", message);
    m_lastError = std::move(message);
    return false;
}

bool Device::Reset(const D3DPRESENT_PARAMETERS& parameters) {
    closePass();
    m_present = parameters;
    if (m_present.BackBufferWidth == 0 || m_present.BackBufferHeight == 0) {
        m_present.BackBufferWidth = 640;
        m_present.BackBufferHeight = 480;
    }
    if (m_present.BackBufferFormat != D3DFMT_X8R8G8B8 && m_present.BackBufferFormat != D3DFMT_A8R8G8B8)
        log::warn("xgfx: back buffer format 0x{:x} is drawn as X8R8G8B8", m_present.BackBufferFormat);
    m_backBuffer.m_kind = Surface::Kind::BackBuffer;
    m_backBuffer.m_desc = {m_present.BackBufferFormat, D3DUSAGE_RENDERTARGET, m_present.BackBufferWidth,
                           m_present.BackBufferHeight};
    m_autoDepth.m_kind = Surface::Kind::DepthBuffer;
    m_autoDepth.m_desc = {m_present.AutoDepthStencilFormat, D3DUSAGE_DEPTHSTENCIL, m_present.BackBufferWidth,
                          m_present.BackBufferHeight};
    m_target = &m_backBuffer;
    m_depthSurface = m_present.EnableAutoDepthStencil ? &m_autoDepth : nullptr;
    resetState();
    return true;
}

void Device::resetState() {
    defaultRenderStates(m_rs);
    for (std::uint32_t s = 0; s < kStageCount; ++s)
        defaultTextureStageStates(s, m_tss[s]);
    m_textures.fill(nullptr);
    m_transforms.fill(Mat44::identity());
    m_material = {};
    m_lights.clear();
    m_vertexShader = 0;
    m_pixelShader = 0;
    m_vsConstants = {};
    m_stream = nullptr;
    m_stride = 0;
    m_indices = nullptr;
    m_baseVertex = 0;
    m_viewport = {0, 0, m_present.BackBufferWidth, m_present.BackBufferHeight, 0.0f, 1.0f};
    // MA 0x0026a840 (the D3D library's default state) ends with
    // SetScreenSpaceOffset(0, 0).
    SetScreenSpaceOffset(0.0f, 0.0f);
}

// --- Passes ------------------------------------------------------------------------

render::Extent2D Device::targetSize() const {
    return {m_target->m_desc.Width, m_target->m_desc.Height};
}

render::TextureHandle Device::depthFor(Surface* depth, render::Extent2D size) {
    if (!depth)
        return {};
    if (depth->kind() == Surface::Kind::Image && depth->m_desc.Width == size.width &&
        depth->m_desc.Height == size.height)
        return depth->m_depth;
    // The RHI needs depth and colour of one size: the auto depth buffer (or
    // a larger image surface) becomes a private D24S8 texture of the target's
    // size (the original reuses the main depth buffer when it is large
    // enough, MA 0x00036df0 RenderTargetStack::Push).
    auto& t = m_targetDepth[{size.width, size.height}];
    if (!t) {
        render::TextureDesc d;
        d.width = size.width;
        d.height = size.height;
        d.format = render::TextureFormat::D24S8;
        d.usage = render::TextureUsage::DepthStencil;
        d.debugName = "xgfx target depth";
        t = m_rhi.createTexture(d);
    }
    return t;
}

void Device::openPass() {
    if (m_pass != Pass::None)
        return;
    render::ClearValues keep;
    keep.clearColor = keep.clearDepth = keep.clearStencil = false;
    if (m_target->kind() == Surface::Kind::BackBuffer) {
        m_rhi.beginScene(keep);
        m_pass = Pass::Scene;
    } else {
        render::RenderTargetDesc d;
        d.color = m_target->texture()->handle();
        d.colorMip = m_target->level();
        d.colorFace = m_target->face();
        d.depth = depthFor(m_depthSurface, targetSize());
        if (!m_rhi.beginRenderTarget(d, keep))
            fail("cannot render into the target texture");
        m_pass = Pass::Target;
    }
    applyViewport();
}

void Device::closePass() {
    if (m_pass == Pass::Scene)
        m_rhi.endScene();
    else if (m_pass == Pass::Target)
        m_rhi.endRenderTarget();
    m_pass = Pass::None;
}

render::Viewport Device::rhiViewport(const D3DVIEWPORT8& v) const {
    float sx = 1.0f, sy = 1.0f;
    if (m_target->kind() == Surface::Kind::BackBuffer) {
        const render::Extent2D scene = m_rhi.sceneExtent();
        sx = static_cast<float>(scene.width) / static_cast<float>(m_present.BackBufferWidth);
        sy = static_cast<float>(scene.height) / static_cast<float>(m_present.BackBufferHeight);
    }
    return {static_cast<float>(v.X) * sx,
            static_cast<float>(v.Y) * sy,
            static_cast<float>(v.Width) * sx,
            static_cast<float>(v.Height) * sy,
            v.MinZ,
            v.MaxZ};
}

void Device::applyViewport() {
    if (m_pass != Pass::None)
        m_rhi.setViewport(rhiViewport(m_viewport));
}

void Device::Present() {
    if (!m_gammaIdentity) {
        if (m_target != &m_backBuffer) {
            closePass();
            m_target = &m_backBuffer;
        }
        openPass();
        applyGamma();
    }
    closePass();
    flushTrace();
    ++m_frame;
}

void Device::SetGammaRamp(std::uint32_t, const D3DGAMMARAMP& ramp) {
    m_gamma = ramp;
    m_gammaIdentity = true;
    for (std::size_t i = 0; i < 256; ++i)
        if (ramp.red[i] != i || ramp.green[i] != i || ramp.blue[i] != i)
            m_gammaIdentity = false;
    if (m_gammaLut) {
        m_rhi.destroyTexture(m_gammaLut);
        m_gammaLut = {};
    }
}

// OpenMA: the Xbox applies the ramp when scanning out; here the scene target
// is copied and drawn back through a 256-entry lookup texture.
void Device::applyGamma() {
    const render::Extent2D scene = m_rhi.sceneExtent();
    if (!m_gammaCopy || m_gammaCopySize != scene) {
        if (m_gammaCopy)
            m_rhi.destroyTexture(m_gammaCopy);
        render::TextureDesc d;
        d.width = scene.width;
        d.height = scene.height;
        d.format = render::TextureFormat::X8R8G8B8;
        d.usage = render::TextureUsage::Sampled | render::TextureUsage::RenderTarget;
        d.debugName = "xgfx gamma source";
        m_gammaCopy = m_rhi.createTexture(d);
        m_gammaCopySize = scene;
    }
    if (!m_gammaLut) {
        std::array<std::uint8_t, 256 * 4> lut{};
        for (std::size_t i = 0; i < 256; ++i) {
            lut[i * 4 + 0] = m_gamma.blue[i];
            lut[i * 4 + 1] = m_gamma.green[i];
            lut[i * 4 + 2] = m_gamma.red[i];
            lut[i * 4 + 3] = 255;
        }
        render::TextureDesc d;
        d.width = 256;
        d.height = 1;
        d.format = render::TextureFormat::A8R8G8B8;
        d.debugName = "xgfx gamma ramp";
        const render::TextureData data{lut.data()};
        m_gammaLut = m_rhi.createTexture(d, std::span(&data, 1));
    }
    if (!m_gammaShader) {
        render::ShaderDesc d;
        d.vertexSource = "OUT(0) vec2 vUv;\nvoid main() {\n    gl_Position = "
                         "ma_finishPosition(ma_rhwToClip(maInPosition));\n"
                         "    vUv = maInTexCoord0.xy;\n    gl_PointSize = 1.0;\n}\n";
        d.fragmentSource =
            "IN(0) vec2 vUv;\nlayout(location = 0) out vec4 oColor;\nvoid main() {\n"
            "    vec3 c = texture(maTex0, vUv).rgb;\n"
            "    vec3 i = (floor(c * 255.0 + 0.5) + 0.5) / 256.0;\n"
            "    oColor = vec4(texture(maTex1, vec2(i.r, 0.5)).r, texture(maTex1, vec2(i.g, 0.5)).g,\n"
            "                  texture(maTex1, vec2(i.b, 0.5)).b, 1.0);\n}\n";
        d.textures = {TextureKind::Tex2D, TextureKind::Tex2D, TextureKind::None, TextureKind::None};
        d.debugName = "xgfx gamma";
        std::string err;
        m_gammaShader = m_rhi.createShader(d, &err);
        if (!m_gammaShader) {
            fail("gamma shader: " + err);
            m_gammaIdentity = true;
            return;
        }
    }
    const render::Rect all{0, 0, scene.width, scene.height};
    m_rhi.copyToTexture(all, m_gammaCopy, 0, all);
    m_rhi.setViewport({0, 0, static_cast<float>(scene.width), static_cast<float>(scene.height), 0, 1});
    struct V {
        float x, y, z, rhw, u, v;
    };
    const float w = static_cast<float>(scene.width), h = static_cast<float>(scene.height);
    const V quad[4] = {{0, 0, 0, 1, 0, 0}, {w, 0, 0, 1, 1, 0}, {0, h, 0, 1, 0, 1}, {w, h, 0, 1, 1, 1}};
    render::DrawCall c;
    c.state.topology = render::Topology::TriangleStrip;
    c.state.cull = render::CullMode::None;
    c.state.depthTest = c.state.depthWrite = false;
    c.shader = m_gammaShader;
    c.layout = *render::VertexLayout::fromFvf(render::Fvf::XYZRHW | render::Fvf::texCount(1));
    c.vertices = m_rhi.uploadTransient(render::BufferKind::Vertex, std::span<const V>(quad));
    c.count = 4;
    render::SamplerDesc point;
    point.filter = render::Filter::Point;
    point.addressU = point.addressV = render::AddressMode::Clamp;
    c.textures[0] = {m_gammaCopy, point};
    c.textures[1] = {m_gammaLut, point};
    c.fixed.rhwViewport = {0, 0, w, h, 0, 1};
    m_rhi.draw(c);
    applyViewport();
}

// --- Targets -----------------------------------------------------------------------

void Device::Clear(std::uint32_t count, const D3DRECT* rects, std::uint32_t flags, D3DCOLOR color, float z,
                   std::uint32_t stencil) {
    openPass();
    render::ClearValues v;
    v.color = colorToVec4(color);
    v.depth = z;
    v.stencil = static_cast<std::uint8_t>(stencil);
    v.clearColor = (flags & D3DCLEAR_TARGET) != 0;
    v.clearDepth = (flags & D3DCLEAR_ZBUFFER) != 0 && m_depthSurface;
    v.clearStencil = (flags & D3DCLEAR_STENCIL) != 0 && m_depthSurface;
    if (!v.clearColor && !v.clearDepth && !v.clearStencil)
        return;
    if (count == 0 || !rects) {
        m_rhi.clear(v);
        return;
    }
    // Rectangles are clipped to the viewport.
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::int32_t x1 = std::max<std::int32_t>(rects[i].x1, static_cast<std::int32_t>(m_viewport.X));
        const std::int32_t y1 = std::max<std::int32_t>(rects[i].y1, static_cast<std::int32_t>(m_viewport.Y));
        const std::int32_t x2 =
            std::min<std::int32_t>(rects[i].x2, static_cast<std::int32_t>(m_viewport.X + m_viewport.Width));
        const std::int32_t y2 =
            std::min<std::int32_t>(rects[i].y2, static_cast<std::int32_t>(m_viewport.Y + m_viewport.Height));
        if (x2 <= x1 || y2 <= y1)
            continue;
        D3DVIEWPORT8 r = m_viewport;
        r.X = static_cast<std::uint32_t>(x1);
        r.Y = static_cast<std::uint32_t>(y1);
        r.Width = static_cast<std::uint32_t>(x2 - x1);
        r.Height = static_cast<std::uint32_t>(y2 - y1);
        m_rhi.setViewport(rhiViewport(r));
        m_rhi.clear(v);
    }
    applyViewport();
}

void Device::SetViewport(const D3DVIEWPORT8& viewport) {
    m_viewport = viewport;
    applyViewport();
}

// MA 0x00265560 D3DDevice_SetScreenSpaceOffset
void Device::SetScreenSpaceOffset(float x, float y) {
    m_screenSpaceOffset = {kScreenSpaceOffsetBias + x, kScreenSpaceOffsetBias + y};
}

bool Device::SetRenderTarget(Surface* target, Surface* depth) {
    if (!target)
        target = m_target;
    if (target->kind() == Surface::Kind::TextureLevel && !target->texture()->renderTarget())
        return fail("SetRenderTarget: the texture was not made with D3DUSAGE_RENDERTARGET");
    if (target->kind() == Surface::Kind::DepthBuffer || target->kind() == Surface::Kind::Image)
        return fail("SetRenderTarget: a depth surface as the colour target");
    closePass();
    m_target = target;
    m_depthSurface = depth;
    const D3DSURFACE_DESC d = target->GetDesc();
    m_viewport = {0, 0, d.Width, d.Height, 0.0f, 1.0f};
    return true;
}

bool Device::CopyRects(Surface* source, const D3DRECT* sourceRect, Surface* destination) {
    if (!source || !destination || destination->kind() != Surface::Kind::TextureLevel ||
        !destination->texture()->renderTarget())
        return fail("CopyRects: the destination must be a render target texture level");
    if (source != m_target)
        return fail("CopyRects: only the current render target can be copied");
    openPass();
    const D3DSURFACE_DESC sd = source->GetDesc();
    D3DRECT r =
        sourceRect ? *sourceRect
                   : D3DRECT{0, 0, static_cast<std::int32_t>(sd.Width), static_cast<std::int32_t>(sd.Height)};
    if (r.x1 < 0 || r.y1 < 0 || r.x2 <= r.x1 || r.y2 <= r.y1 || static_cast<std::uint32_t>(r.x2) > sd.Width ||
        static_cast<std::uint32_t>(r.y2) > sd.Height)
        return fail("CopyRects: the source rectangle is empty or outside the source");
    float sx = 1.0f, sy = 1.0f;
    if (source->kind() == Surface::Kind::BackBuffer) {
        const render::Extent2D scene = m_rhi.sceneExtent();
        sx = static_cast<float>(scene.width) / static_cast<float>(sd.Width);
        sy = static_cast<float>(scene.height) / static_cast<float>(sd.Height);
    }
    const render::Rect src{static_cast<std::int32_t>(std::lround(static_cast<float>(r.x1) * sx)),
                           static_cast<std::int32_t>(std::lround(static_cast<float>(r.y1) * sy)),
                           static_cast<std::uint32_t>(std::lround(static_cast<float>(r.x2 - r.x1) * sx)),
                           static_cast<std::uint32_t>(std::lround(static_cast<float>(r.y2 - r.y1) * sy))};
    const D3DSURFACE_DESC dd = destination->GetDesc();
    const render::Rect dst{0, 0, std::min<std::uint32_t>(dd.Width, static_cast<std::uint32_t>(r.x2 - r.x1)),
                           std::min<std::uint32_t>(dd.Height, static_cast<std::uint32_t>(r.y2 - r.y1))};
    m_rhi.copyToTexture(src, destination->texture()->handle(), destination->level(), dst,
                        destination->face());
    return true;
}

// --- State -------------------------------------------------------------------------

void Device::SetRenderState(std::uint32_t state, std::uint32_t value) {
    if (state >= D3DRS_MAX)
        return;
    if (state == D3DRS_ZBIAS)
        applyZBias(m_rs, value);
    else
        m_rs[state] = value;
}

void Device::SetTextureStageState(std::uint32_t stage, std::uint32_t type, std::uint32_t value) {
    if (stage < kStageCount && type < D3DTSS_MAX)
        m_tss[stage][type] = value;
}

std::uint32_t Device::GetTextureStageState(std::uint32_t stage, std::uint32_t type) const {
    return stage < kStageCount && type < D3DTSS_MAX ? m_tss[stage][type] : 0;
}

void Device::SetTexture(std::uint32_t stage, Texture* texture) {
    if (stage < kStageCount)
        m_textures[stage] = texture;
}

void Device::SetTransform(std::uint32_t state, const Mat44& matrix) {
    if (state < D3DTS_MAX)
        m_transforms[state] = matrix;
}

void Device::GetTransform(std::uint32_t state, Mat44& matrix) const {
    matrix = state < D3DTS_MAX ? m_transforms[state] : Mat44::identity();
}

bool Device::SetLight(std::uint32_t index, const D3DLIGHT8& light) {
    m_lights[index].light = light;
    return true;
}

bool Device::GetLight(std::uint32_t index, D3DLIGHT8& light) const {
    const auto it = m_lights.find(index);
    if (it == m_lights.end())
        return false;
    light = it->second.light;
    return true;
}

bool Device::LightEnable(std::uint32_t index, bool enable) {
    auto it = m_lights.find(index);
    if (!enable) {
        if (it != m_lights.end())
            it->second.enabled = false;
        return true;
    }
    if (it != m_lights.end() && it->second.enabled)
        return true;
    std::uint32_t active = 0;
    for (const auto& [i, slot] : m_lights)
        active += slot.enabled ? 1 : 0;
    if (active >= kMaxActiveLights)
        return fail(std::format("LightEnable({}): {} lights are already enabled", index, kMaxActiveLights));
    if (it == m_lights.end()) {
        // A light never set: Direct3D's default, white and directional along +z.
        LightSlot s;
        s.light.Type = D3DLIGHT_DIRECTIONAL;
        s.light.Diffuse = {1, 1, 1, 0};
        s.light.Direction = {0, 0, 1};
        it = m_lights.emplace(index, s).first;
    }
    it->second.enabled = true;
    return true;
}

bool Device::GetLightEnable(std::uint32_t index) const {
    const auto it = m_lights.find(index);
    return it != m_lights.end() && it->second.enabled;
}

// --- Shaders ----------------------------------------------------------------------

bool Device::CreateVertexShader(const std::uint32_t* declaration, const std::uint32_t* function,
                                std::uint32_t* handle, std::uint32_t) {
    if (!declaration || !function || !handle)
        return fail("CreateVertexShader: a declaration and a program are needed");
    // Up to D3DVSD_END, and never more than 64 tokens.
    std::size_t tokens = 0;
    while (tokens < 64 && declaration[tokens] != D3DVSD_END)
        ++tokens;
    if (tokens < 64)
        ++tokens; // the END itself
    std::string e;
    const auto decl = parseVertexDeclaration(std::span(declaration, tokens), &e);
    if (!decl)
        return fail("CreateVertexShader: " + e);
    auto binding = bindDeclaration(*decl, &e);
    if (!binding)
        return fail("CreateVertexShader: " + e);
    const std::uint32_t count = function[0] >> 16;
    auto program = nv2a::parseVertexProgram(
        std::span(function, 1 + std::size_t{std::min<std::uint32_t>(count, nv2a::kMaxInstructions)} * 4), &e);
    if (!program)
        return fail("CreateVertexShader: " + e);
    const auto glsl = nv2a::translateToGlsl(*program, &e);
    if (!glsl)
        return fail("CreateVertexShader: " + e);
    auto obj = std::make_unique<VertexShaderObject>();
    obj->id = m_nextShaderId++;
    obj->program = std::move(*program);
    obj->binding = *binding;
    obj->part = vertexProgramPart(*glsl, *binding);
    m_vertexShaders.push_back(std::move(obj));
    *handle = (static_cast<std::uint32_t>(m_vertexShaders.size()) << 1) | 1u;
    return true;
}

void Device::DeleteVertexShader(std::uint32_t handle) {
    if (!(handle & 1))
        return;
    const std::size_t i = (handle >> 1) - 1;
    if (i < m_vertexShaders.size())
        m_vertexShaders[i].reset();
    if (m_vertexShader == handle)
        m_vertexShader = 0;
}

void Device::SetVertexShader(std::uint32_t handle) {
    m_vertexShader = handle;
}

const nv2a::VertexProgram* Device::vertexProgram(std::uint32_t handle) const {
    if (!(handle & 1))
        return nullptr;
    const std::size_t i = (handle >> 1) - 1;
    return i < m_vertexShaders.size() && m_vertexShaders[i] ? &m_vertexShaders[i]->program : nullptr;
}

void Device::SetVertexShaderConstant(int reg, const void* data, std::uint32_t count) {
    const auto* f = static_cast<const float*>(data);
    for (std::uint32_t i = 0; i < count; ++i) {
        const int n = reg + nv2a::kConstantBias + static_cast<int>(i);
        if (n >= 0 && n < static_cast<int>(nv2a::kConstantCount))
            std::memcpy(m_vsConstants[static_cast<std::size_t>(n)].data(), f + i * 4, sizeof(float) * 4);
    }
}

void Device::GetVertexShaderConstant(int reg, void* data, std::uint32_t count) const {
    auto* f = static_cast<float*>(data);
    for (std::uint32_t i = 0; i < count; ++i) {
        const int n = reg + nv2a::kConstantBias + static_cast<int>(i);
        if (n >= 0 && n < static_cast<int>(nv2a::kConstantCount))
            std::memcpy(f + i * 4, m_vsConstants[static_cast<std::size_t>(n)].data(), sizeof(float) * 4);
    }
}

bool Device::CreatePixelShader(const D3DPIXELSHADERDEF* definition, std::uint32_t* handle) {
    if (!definition || !handle)
        return fail("CreatePixelShader: no definition");
    auto obj = std::make_unique<PixelShaderObject>();
    obj->def = *definition;
    m_pixelShaders.push_back(std::move(obj));
    *handle = static_cast<std::uint32_t>(m_pixelShaders.size());
    return true;
}

void Device::DeletePixelShader(std::uint32_t handle) {
    if (handle && handle <= m_pixelShaders.size())
        m_pixelShaders[handle - 1].reset();
    if (m_pixelShader == handle)
        m_pixelShader = 0;
}

void Device::SetPixelShader(std::uint32_t handle) {
    const PixelShaderObject* p =
        handle && handle <= m_pixelShaders.size() ? m_pixelShaders[handle - 1].get() : nullptr;
    m_pixelShader = p ? handle : 0;
    if (!p)
        return;
    // D3D library 0x00268c30: the definition's first 57 dwords become
    // render states 0..56, its texture modes D3DRS_PSTEXTUREMODES.
    std::memcpy(m_rs.data(), &p->def, 57 * sizeof(std::uint32_t));
    m_rs[D3DRS_PSTEXTUREMODES] = p->def.PSTextureModes;
    m_psC0Mapping = p->def.PSC0Mapping;
    m_psC1Mapping = p->def.PSC1Mapping;
    m_psFinalConstants = p->def.PSFinalCombinerConstants;
}

void Device::SetPixelShaderConstant(std::uint32_t reg, const void* data, std::uint32_t count) {
    const auto* f = static_cast<const float*>(data);
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::uint32_t n = reg + i;
        const D3DCOLOR c = pixelShaderConstantColor(f + i * 4);
        for (std::uint32_t s = 0; s < 8; ++s) {
            if (((m_psC0Mapping >> (s * 4)) & 0xF) == n)
                m_rs[D3DRS_PSCONSTANT0_0 + s] = c;
            if (((m_psC1Mapping >> (s * 4)) & 0xF) == n)
                m_rs[D3DRS_PSCONSTANT1_0 + s] = c;
        }
        if ((m_psFinalConstants & 0xF) == n)
            m_rs[D3DRS_PSFINALCOMBINERCONSTANT0] = c;
        if (((m_psFinalConstants >> 4) & 0xF) == n)
            m_rs[D3DRS_PSFINALCOMBINERCONSTANT1] = c;
    }
}

// --- Geometry ----------------------------------------------------------------------

void Device::SetStreamSource(std::uint32_t stream, VertexBuffer* buffer, std::uint32_t stride) {
    if (stream != 0) {
        fail("SetStreamSource: only stream 0 is supported");
        return;
    }
    m_stream = buffer;
    m_stride = stride;
}

VertexBuffer* Device::GetStreamSource(std::uint32_t stream, std::uint32_t* stride) const {
    if (stream != 0) {
        if (stride != nullptr)
            *stride = 0;
        return nullptr;
    }
    if (stride != nullptr)
        *stride = m_stride;
    return m_stream;
}

void Device::SetIndices(IndexBuffer* buffer, std::uint32_t baseVertexIndex) {
    m_indices = buffer;
    m_baseVertex = baseVertexIndex;
}

void Device::DrawVertices(std::uint32_t primitive, std::uint32_t startVertex, std::uint32_t vertexCount) {
    draw(primitive, vertexCount, startVertex, {}, nullptr, 0);
}

void Device::DrawIndexedVertices(std::uint32_t primitive, std::uint32_t indexCount,
                                 const std::uint16_t* indices) {
    if (!indices)
        return;
    draw(primitive, indexCount, 0, std::span(indices, indexCount), nullptr, 0);
}

void Device::DrawVerticesUP(std::uint32_t primitive, std::uint32_t vertexCount, const void* data,
                            std::uint32_t stride) {
    if (!data)
        return;
    draw(primitive, vertexCount, 0, {}, static_cast<const std::byte*>(data), stride);
}

void Device::DrawIndexedVerticesUP(std::uint32_t primitive, std::uint32_t indexCount,
                                   const std::uint16_t* indices, const void* data, std::uint32_t stride) {
    if (!indices || !data)
        return;
    draw(primitive, indexCount, 0, std::span(indices, indexCount), static_cast<const std::byte*>(data),
         stride);
}

render::ShaderHandle Device::shaderFor(std::array<TextureKind, 4>& kinds, std::uint8_t& stagesUsed) {
    std::array<TextureKind, 4> bound{};
    for (std::uint32_t s = 0; s < kStageCount; ++s)
        bound[s] = kindOf(m_textures[s]);
    const bool flat = m_rs[D3DRS_SHADEMODE] == D3DSHADE_FLAT;
    const bool program = (m_vertexShader & 1) != 0;
    KeyWriter key;
    key.put(flat ? 1 : 0);

    // Pixel part.
    combiners::Program combiner;
    FixedPixelKey pk;
    if (m_pixelShader) {
        combiner =
            combiners::withLibraryFinalCombiner(combiners::fromRenderStates(m_rs, m_psFinalConstants),
                                                m_rs[D3DRS_FOGENABLE] != 0, m_rs[D3DRS_SPECULARENABLE] != 0);
        kinds = combiners::stageTextures(combiner, bound);
        stagesUsed = 0;
        for (std::uint32_t s = 0; s < 4; ++s)
            if (combiner.textureMode(s) != combiners::kTexModeNone)
                stagesUsed |= static_cast<std::uint8_t>(1u << s);
        key.tag('C');
        for (const auto* words :
             {&combiner.rgbInputs, &combiner.alphaInputs, &combiner.rgbOutputs, &combiner.alphaOutputs})
            for (std::uint32_t w : *words)
                key.put(w);
        for (std::uint32_t w :
             {combiner.finalABCD, combiner.finalEFG, combiner.combinerCount, combiner.textureModes,
              combiner.compareMode, combiner.dotMapping, combiner.inputTexture, combiner.finalConstants})
            key.put(w);
    } else {
        for (std::uint32_t s = 0; s < 4; ++s) {
            const auto& t = m_tss[s];
            StageKey& sk = pk.stages[s];
            sk.colorOp = static_cast<std::uint8_t>(t[D3DTSS_COLOROP]);
            sk.colorArg0 = static_cast<std::uint8_t>(t[D3DTSS_COLORARG0]);
            sk.colorArg1 = static_cast<std::uint8_t>(t[D3DTSS_COLORARG1]);
            sk.colorArg2 = static_cast<std::uint8_t>(t[D3DTSS_COLORARG2]);
            sk.alphaOp = static_cast<std::uint8_t>(t[D3DTSS_ALPHAOP]);
            sk.alphaArg0 = static_cast<std::uint8_t>(t[D3DTSS_ALPHAARG0]);
            sk.alphaArg1 = static_cast<std::uint8_t>(t[D3DTSS_ALPHAARG1]);
            sk.alphaArg2 = static_cast<std::uint8_t>(t[D3DTSS_ALPHAARG2]);
            sk.resultArg = static_cast<std::uint8_t>(t[D3DTSS_RESULTARG]);
        }
        pk.specular = m_rs[D3DRS_SPECULARENABLE] != 0;
        pk.firstStage = m_rs[D3DRS_POINTSPRITEENABLE] != 0 ? kPointSpriteFirstStage : 0;
        const std::uint32_t end = pk.stageEnd();
        for (std::uint32_t s = 0; s < 4; ++s)
            if (s < pk.firstStage || s >= end)
                pk.stages[s] = StageKey{}; // stages before the first or past the first DISABLE do not run
        stagesUsed = pk.stagesUsingTextures();
        for (std::uint32_t s = 0; s < 4; ++s) {
            kinds[s] = (stagesUsed & (1u << s)) ? bound[s] : TextureKind::None;
            pk.stages[s].texture = (stagesUsed & (1u << s)) ? bound[s] : TextureKind::None;
        }
        key.tag('T');
        for (const StageKey& sk : pk.stages)
            for (std::uint32_t v :
                 {std::uint32_t{sk.colorOp}, std::uint32_t{sk.colorArg0}, std::uint32_t{sk.colorArg1},
                  std::uint32_t{sk.colorArg2}, std::uint32_t{sk.alphaOp}, std::uint32_t{sk.alphaArg0},
                  std::uint32_t{sk.alphaArg1}, std::uint32_t{sk.alphaArg2}, std::uint32_t{sk.resultArg},
                  static_cast<std::uint32_t>(sk.texture)})
                key.put(v);
        key.put(pk.specular ? 1 : 0);
        key.put(pk.firstStage);
    }

    // Vertex part.
    FixedVertexKey vk;
    VertexShaderObject* vso = nullptr;
    if (program) {
        const std::size_t i = (m_vertexShader >> 1) - 1;
        vso = i < m_vertexShaders.size() ? m_vertexShaders[i].get() : nullptr;
        if (!vso) {
            fail(std::format("draw with a deleted or unknown vertex shader 0x{:x}", m_vertexShader));
            return {};
        }
        key.tag('P');
        key.put(vso->id);
    } else {
        vk.fvf = m_vertexShader;
        vk.lighting = m_rs[D3DRS_LIGHTING] != 0;
        vk.specular = m_rs[D3DRS_SPECULARENABLE] != 0;
        vk.localViewer = m_rs[D3DRS_LOCALVIEWER] != 0;
        vk.normalizeNormals = m_rs[D3DRS_NORMALIZENORMALS] != 0;
        vk.colorVertex = m_rs[D3DRS_COLORVERTEX] != 0;
        vk.diffuseSource = static_cast<std::uint8_t>(m_rs[D3DRS_DIFFUSEMATERIALSOURCE]);
        vk.ambientSource = static_cast<std::uint8_t>(m_rs[D3DRS_AMBIENTMATERIALSOURCE]);
        vk.specularSource = static_cast<std::uint8_t>(m_rs[D3DRS_SPECULARMATERIALSOURCE]);
        vk.emissiveSource = static_cast<std::uint8_t>(m_rs[D3DRS_EMISSIVEMATERIALSOURCE]);
        std::uint32_t n = 0;
        for (const auto& [index, slot] : m_lights)
            if (slot.enabled && n < kMaxActiveLights)
                vk.lights[n++] = static_cast<std::uint8_t>(slot.light.Type);
        for (std::uint32_t s = 0; s < 4; ++s) {
            vk.texCoordIndex[s] = m_tss[s][D3DTSS_TEXCOORDINDEX];
            vk.transformFlags[s] = m_tss[s][D3DTSS_TEXTURETRANSFORMFLAGS];
        }
        vk.stagesUsed = stagesUsed;
        // (Without fog the distance is unused: one key for all.)
        vk.fogSource = !m_rs[D3DRS_FOGENABLE]                    ? FogSource::Planar
                       : m_rs[D3DRS_RANGEFOGENABLE]              ? FogSource::Radial
                       : m_rs[D3DRS_FOGTABLEMODE] == D3DFOG_NONE ? FogSource::SpecularAlpha
                                                                 : FogSource::Planar;
        key.tag('F');
        for (std::uint32_t v :
             {vk.fvf, std::uint32_t{vk.lighting}, std::uint32_t{vk.specular}, std::uint32_t{vk.localViewer},
              std::uint32_t{vk.normalizeNormals}, std::uint32_t{vk.colorVertex},
              std::uint32_t{vk.diffuseSource}, std::uint32_t{vk.ambientSource},
              std::uint32_t{vk.specularSource}, std::uint32_t{vk.emissiveSource},
              std::uint32_t{vk.stagesUsed}, std::uint32_t{vk.fogSource}})
            key.put(v);
        for (std::uint8_t l : vk.lights)
            key.put(l);
        for (std::uint32_t s = 0; s < 4; ++s) {
            key.put(vk.texCoordIndex[s]);
            key.put(vk.transformFlags[s]);
        }
    }
    for (TextureKind k : kinds)
        key.put(static_cast<std::uint32_t>(k));

    std::string k = key.take();
    if (const auto it = m_shaders.find(k); it != m_shaders.end())
        return it->second;

    render::ShaderHandle handle;
    std::string error;
    PixelPart pp;
    bool ok = true;
    if (m_pixelShader) {
        auto glsl = combiners::generateGlsl(combiner, kinds, &error);
        ok = glsl.has_value();
        if (ok) {
            pp.statements = std::move(*glsl);
            pp.applyFog = false;
        }
    } else {
        pp = fixedPixelPart(pk);
    }
    if (ok) {
        const VertexPart vp = program ? vso->part : fixedVertexPart(vk);
        const render::ShaderDesc desc =
            buildShader(vp, pp, kinds, flat,
                        std::format("xgfx {} {} #{}", program ? "program" : "fixed",
                                    m_pixelShader ? "combiners" : "stages", m_shaders.size()));
        handle = m_rhi.createShader(desc, &error);
        // OPENMA_DEBUG_XGFX_SHADERS=<folder>: every generated shader's
        // sources, as xgfx_<n>.vert/.frag.
        static const char* dump = std::getenv("OPENMA_DEBUG_XGFX_SHADERS");
        if (dump && *dump) {
            const auto dir = str::toPath(dump);
            file::writeAtomic(dir / std::format("xgfx_{}.vert", m_shaders.size()), desc.vertexSource);
            file::writeAtomic(dir / std::format("xgfx_{}.frag", m_shaders.size()), desc.fragmentSource);
        }
    }
    if (!handle)
        fail("shader generation failed: " + error);
    m_shaders.emplace(std::move(k), handle);
    return handle;
}

void Device::packConstants(bool program) {
    const int vsCount = program ? kProgramConstantCount : FfConst::Count;
    m_constants.assign(static_cast<std::size_t>(PsConst::Count + vsCount) * 4, 0.0f);
    std::vector<float>& c = m_constants;
    putVec4(c, PsConst::TFactor, colorToVec4(m_rs[D3DRS_TEXTUREFACTOR]));
    for (int s = 0; s < 8; ++s) {
        putVec4(c, PsConst::C0 + s, colorToVec4(m_rs[D3DRS_PSCONSTANT0_0 + static_cast<std::uint32_t>(s)]));
        putVec4(c, PsConst::C1 + s, colorToVec4(m_rs[D3DRS_PSCONSTANT1_0 + static_cast<std::uint32_t>(s)]));
    }
    putVec4(c, PsConst::FinalC0, colorToVec4(m_rs[D3DRS_PSFINALCOMBINERCONSTANT0]));
    putVec4(c, PsConst::FinalC1, colorToVec4(m_rs[D3DRS_PSFINALCOMBINERCONSTANT1]));
    for (std::uint32_t s = 0; s < kStageCount; ++s) {
        const Texture* t = m_textures[s];
        const bool texels = t && !t->IsCube() && t->IsLinear() && t->Width() && t->Height();
        putVec4(c, PsConst::TexScale + static_cast<int>(s),
                texels ? Vec4{1.0f / static_cast<float>(t->Width()), 1.0f / static_cast<float>(t->Height()),
                              1.0f, 1.0f}
                       : Vec4{1.0f, 1.0f, 1.0f, 1.0f});
    }
    const int base = PsConst::Count;
    if (program) {
        for (std::size_t i = 0; i < nv2a::kConstantCount; ++i)
            std::memcpy(&c[(static_cast<std::size_t>(base) + i) * 4], m_vsConstants[i].data(),
                        sizeof(float) * 4);
        // The viewport constants c[-38] (scale) and c[-37] (offset) the D3D
        // runtime keeps for programs' screen-space positions (back buffer
        // pixels; z in depth buffer units). The offset holds the screen-space
        // offset, as MA 0x00266ec0 computes it (X + offset + W / 2). The
        // shader maps oPos back to clip space with these constants and
        // ma_finishPosition adds the offset again (FixedState::screenOffset),
        // so a program with the XDK epilogue lands where the Xbox put it, and
        // one that writes oPos itself lands at oPos, as on the NV2A.
        const D3DVIEWPORT8& v = m_viewport;
        const float w = static_cast<float>(v.Width), h = static_cast<float>(v.Height);
        float zScale = kZScale * (v.MaxZ - v.MinZ);
        if (zScale == 0.0f)
            zScale = 1.0f;
        putVec4(c, base + kViewportScaleConstant, {w * 0.5f, -h * 0.5f, zScale, 1.0f});
        putVec4(c, base + kViewportOffsetConstant,
                {static_cast<float>(v.X) + m_screenSpaceOffset.x + w * 0.5f,
                 static_cast<float>(v.Y) + m_screenSpaceOffset.y + h * 0.5f, kZScale * v.MinZ, 0.0f});
        return;
    }
    const Mat44& world = m_transforms[D3DTS_WORLD];
    const Mat44& view = m_transforms[D3DTS_VIEW];
    const Mat44 worldView = world * view;
    putRows(c, base + FfConst::WorldView, worldView);
    putRows(c, base + FfConst::Projection, m_transforms[D3DTS_PROJECTION]);
    putRows(c, base + FfConst::NormalMatrix, normalMatrix(worldView), 3);
    putVec4(c, base + FfConst::MaterialDiffuse, toVec4(m_material.Diffuse));
    putVec4(c, base + FfConst::MaterialAmbient, toVec4(m_material.Ambient));
    putVec4(c, base + FfConst::MaterialSpecular, toVec4(m_material.Specular));
    putVec4(c, base + FfConst::MaterialEmissive, toVec4(m_material.Emissive));
    putVec4(c, base + FfConst::MaterialPower, {m_material.Power, 0, 0, 0});
    putVec4(c, base + FfConst::Ambient, colorToVec4(m_rs[D3DRS_AMBIENT]));
    int n = 0;
    for (const auto& [index, slot] : m_lights) {
        if (!slot.enabled || n >= static_cast<int>(kMaxActiveLights))
            continue;
        const D3DLIGHT8& l = slot.light;
        const int b = base + FfConst::Lights + n * FfConst::LightStride;
        // Lights are given in world space; the shader lights in eye space.
        const Vec4 pos = view.transform({l.Position.x, l.Position.y, l.Position.z, 1.0f});
        const Vec4 dir4 = view.transform({l.Direction.x, l.Direction.y, l.Direction.z, 0.0f});
        const Vec3 dir = Vec3{dir4.x, dir4.y, dir4.z}.normalized();
        putVec4(c, b, toVec4(l.Diffuse));
        putVec4(c, b + 1, toVec4(l.Specular));
        putVec4(c, b + 2, toVec4(l.Ambient));
        putVec4(c, b + 3, {pos.x, pos.y, pos.z, 1.0f});
        putVec4(c, b + 4, {dir.x, dir.y, dir.z, 0.0f});
        putVec4(c, b + 5, {l.Range, l.Falloff, l.Attenuation0, l.Attenuation1});
        putVec4(c, b + 6, {l.Attenuation2, std::cos(l.Theta * 0.5f), std::cos(l.Phi * 0.5f), 0.0f});
        ++n;
    }
    for (std::uint32_t s = 0; s < 4; ++s)
        putRows(c, base + FfConst::TextureMatrices + 4 * static_cast<int>(s),
                m_transforms[D3DTS_TEXTURE0 + s]);
}

void Device::draw(std::uint32_t primitive, std::uint32_t count, std::uint32_t firstVertex,
                  std::span<const std::uint16_t> indices, const std::byte* upData, std::uint32_t upStride) {
    const auto topo = topology(primitive);
    if (!topo) {
        fail(std::format("primitive type {} is not supported", primitive));
        return;
    }
    if (count == 0)
        return;
    const bool program = (m_vertexShader & 1) != 0;
    render::VertexLayout layout;
    if (program) {
        const std::size_t i = (m_vertexShader >> 1) - 1;
        if (i >= m_vertexShaders.size() || !m_vertexShaders[i]) {
            fail(std::format("draw with an unknown vertex shader 0x{:x}", m_vertexShader));
            return;
        }
        layout = m_vertexShaders[i]->binding.layout;
    } else {
        const auto l = render::VertexLayout::fromFvf(m_vertexShader);
        if (!l) {
            fail(std::format("FVF 0x{:x} cannot be drawn", m_vertexShader));
            return;
        }
        layout = *l;
    }
    const std::uint32_t stride = upData ? upStride : m_stride;
    if (stride > 0xFFFF) {
        fail(std::format("vertex stride {} is too large", stride));
        return;
    }
    if (stride)
        layout.stride = static_cast<std::uint16_t>(stride);
    if (!layout.stride)
        return;

    openPass();
    render::DrawCall c;
    std::array<TextureKind, 4> kinds{};
    std::uint8_t stagesUsed = 0;
    c.shader = shaderFor(kinds, stagesUsed);
    if (!c.shader) {
        if (tracing())
            m_trace +=
                std::format("#{} prim {} count {}: no shader, not drawn\n", m_traceDraw++, primitive, count);
        return;
    }
    const bool hasDepth = m_depthSurface != nullptr;
    c.state = pipelineState(m_rs, hasDepth);
    c.state.topology = topo->topology;
    const DepthBiasValues bias = depthBias(m_rs);
    c.depthBias = bias.constant;
    c.depthBiasSlope = bias.slope;
    c.fixed = fixedState(m_rs);
    c.fixed.rhwViewport = {static_cast<float>(m_viewport.X),
                           static_cast<float>(m_viewport.Y),
                           static_cast<float>(m_viewport.Width),
                           static_cast<float>(m_viewport.Height),
                           m_viewport.MinZ,
                           m_viewport.MaxZ};
    c.fixed.screenOffset = m_screenSpaceOffset;
    // The NV2A cuts the moved positions to 1/16 back-buffer pixel
    // (kSubpixelGrid, inferred from hardware tests).
    c.fixed.subpixelGrid = kSubpixelGrid;
    c.blendConstant = colorToVec4(m_rs[D3DRS_BLENDCOLOR]);
    for (std::uint32_t s = 0; s < kStageCount; ++s)
        if (kinds[s] != TextureKind::None && m_textures[s])
            c.textures[s] = {m_textures[s]->handle(), samplerState(m_tss[s])};
    packConstants(program);
    c.userConstants = std::as_bytes(std::span(m_constants));
    c.layout = layout;

    // Indices: the game's (inline, as on the Xbox), or a closed line loop.
    std::vector<std::uint16_t> idx(indices.begin(), indices.end());
    // The vertex added to every index (SetIndices), signed: drawing from
    // per-frame memory moves it below the first vertex read.
    // User-pointer draws index from their own data (no base vertex).
    std::int64_t base = indices.empty() || upData ? 0 : m_baseVertex;
    if (topo->closeLoop) {
        if (idx.empty()) {
            for (std::uint32_t i = 0; i < count; ++i)
                idx.push_back(static_cast<std::uint16_t>(firstVertex + i));
            base = 0;
        }
        idx.push_back(idx.front());
    }
    const bool indexed = !idx.empty();
    std::uint64_t lo = firstVertex, hi = std::uint64_t{firstVertex} + count - 1;
    if (indexed) {
        const auto [mn, mx] = std::minmax_element(idx.begin(), idx.end());
        lo = static_cast<std::uint64_t>(*mn + base);
        hi = static_cast<std::uint64_t>(*mx + base);
    }
    // OpenMA: the bytes the draw reads, to the end of the last vertex's
    // attributes (64-bit, so that no base vertex or count can wrap it).
    std::uint64_t vertexBytes = 0;
    for (std::uint32_t a = 0; a < layout.count; ++a)
        vertexBytes =
            std::max<std::uint64_t>(vertexBytes, std::uint64_t{layout.attributes[a].offset} +
                                                     render::attribSize(layout.attributes[a].format));
    const std::uint64_t end = hi * layout.stride + vertexBytes;
    if (tracing())
        traceDraw(primitive, count, firstVertex, indexed, upData, layout, end, kinds, stagesUsed);
    // OpenMA development aid (OPENMA_DEBUG_XGFX_SKIP): leaves out the draws
    // that sample a texture the variable names.
    if (!skipTextures().empty()) {
        for (std::uint32_t s = 0; s < kStageCount; ++s) {
            if (kinds[s] == TextureKind::None || !m_textures[s])
                continue;
            for (const std::string& text : skipTextures()) {
                if (m_textures[s]->debugName().find(text) == std::string::npos)
                    continue;
                if (tracing())
                    m_trace += std::format("  skipped (OPENMA_DEBUG_XGFX_SKIP {})\n", text);
                return;
            }
        }
    }

    // Bytes [begin, stop) of `data` (`size` bytes) in per-frame memory, the
    // bytes past `size` zero (streamFit: the tail of a vertex shader wider
    // than the stride, where the NV2A reads the memory after the buffer).
    const auto uploadVertices = [this](const std::byte* data, std::uint64_t size, std::uint64_t begin,
                                       std::uint64_t stop) {
        if (stop <= size)
            return m_rhi.uploadTransient(render::BufferKind::Vertex,
                                         std::span(data + begin, static_cast<std::size_t>(stop - begin)));
        m_padded.assign(static_cast<std::size_t>(stop - begin), std::byte{0});
        std::memcpy(m_padded.data(), data + begin, static_cast<std::size_t>(size - begin));
        return m_rhi.uploadTransient(render::BufferKind::Vertex, std::span<const std::byte>(m_padded));
    };
    if (upData) {
        // The caller's vertices end with the last vertex's stride (a vertex
        // shader wider than the stride reads zeros after them).
        c.vertices = uploadVertices(upData, std::min(end, (hi + 1) * layout.stride), 0, end);
    } else {
        if (!m_stream) {
            fail("draw without a stream source");
            return;
        }
        VertexBuffer& vb = *m_stream;
        const StreamFit fit = streamFit(hi, layout.stride, vertexBytes, vb.m_data.size());
        if (fit == StreamFit::VerticesPastEnd) {
            // The vertex shader and stride are named. Vertices past the end
            // are a draw that does not match its data; a vertex shader that
            // is only wider than the stride is drawn (StreamFit::TailPastEnd).
            fail(std::format("draw reads vertices past the end of the vertex buffer ({} > {} bytes: vertices "
                             "{}..{}, stride {}, {}-byte vertex of vertex shader 0x{:x})",
                             end, vb.m_data.size(), lo, hi, layout.stride, vertexBytes, m_vertexShader));
            return;
        }
        vb.m_frame = &m_frame;
        vb.m_lastDrawFrame = m_frame;
        if (vb.m_volatile || fit == StreamFit::TailPastEnd) {
            c.vertices = uploadVertices(vb.m_data.data(), vb.m_data.size(), lo * layout.stride, end);
            if (indexed)
                base -= static_cast<std::int64_t>(lo);
            else
                firstVertex = 0; // lo is the first vertex
        } else {
            if (vb.m_dirtyEnd > vb.m_dirtyBegin) {
                m_rhi.updateBuffer(
                    vb.m_handle, vb.m_dirtyBegin,
                    std::span(vb.m_data).subspan(vb.m_dirtyBegin, vb.m_dirtyEnd - vb.m_dirtyBegin));
                vb.m_dirtyBegin = vb.m_dirtyEnd = 0;
            }
            c.vertices = {vb.m_handle, 0};
        }
    }
    if (indexed) {
        c.indices = m_rhi.uploadTransient(render::BufferKind::Index, std::span<const std::uint16_t>(idx));
        c.indexType = render::IndexType::U16;
        c.count = static_cast<std::uint32_t>(idx.size());
        c.first = 0;
        c.baseVertex = static_cast<std::int32_t>(base);
    } else {
        c.count = count;
        c.first = firstVertex;
    }
    m_rhi.draw(c);
}

// --- Trace (OPENMA_DEBUG_XGFX_TRACE) -----------------------------------------------

// OpenMA development aid: OPENMA_DEBUG_XGFX_TRACE=<first>[-<last>] writes
// every draw of those frames (counted by Present from 0) to
// xgfx_trace_<frame>.txt in the working directory: the primitive and
// counts, the stream and the bytes the draw reads, the target, the first
// vertex (every point of a point list), the vertex shader (the fixed
// function's FVF, lighting, material and lights, or the program and its
// first constants), the pixel shader or the texture stages that run, the
// bound textures with the files they were loaded from, whether the draw
// samples them and the sampled stages' addressing and filters, and the
// render states that decide what reaches the target (z, cull, blend, alpha
// test, fog, stencil, points).
bool Device::tracing() const {
    const auto [first, last] = traceFrames();
    const auto frame = static_cast<long long>(m_frame);
    return first >= 0 && frame >= first && frame <= last;
}

void Device::traceDraw(std::uint32_t primitive, std::uint32_t count, std::uint32_t firstVertex, bool indexed,
                       const std::byte* upData, const render::VertexLayout& layout, std::uint64_t bytesRead,
                       const std::array<TextureKind, 4>& kinds, std::uint8_t stagesUsed) {
    std::string& t = m_trace;
    const auto& rs = m_rs;
    const auto rsf = [this](std::uint32_t state) { return std::bit_cast<float>(m_rs[state]); };
    std::string target = "back buffer";
    if (m_target->kind() != Surface::Kind::BackBuffer && m_target->texture() != nullptr)
        target = std::format("texture {}x{} level {} face {}", m_target->texture()->Width(),
                             m_target->texture()->Height(), m_target->level(), m_target->face());
    t += std::format(
        "#{} prim {} count {} first {}{} stride {} semantics {:x} bytes read {} of {}{} target {} "
        "viewport {},{} {}x{} z {}..{}\n",
        m_traceDraw++, primitive, count, firstVertex,
        indexed ? std::format(" indexed base {}", m_baseVertex) : std::string{}, layout.stride,
        layout.semanticMask(), bytesRead,
        upData ? std::string("user data") : std::format("{}", m_stream ? m_stream->size() : 0),
        m_stream && !upData && m_stream->m_volatile ? " (volatile)" : "", target, m_viewport.X, m_viewport.Y,
        m_viewport.Width, m_viewport.Height, m_viewport.MinZ, m_viewport.MaxZ);
    const auto words = [&t, &layout](const std::byte* vertex) {
        for (std::uint32_t i = 0; i + 4 <= std::min<std::uint32_t>(layout.stride, 64); i += 4) {
            std::uint32_t w = 0;
            std::memcpy(&w, vertex + i, 4);
            t += std::format(" {:08x}({:g})", w, std::bit_cast<float>(w));
        }
        t += "\n";
    };
    // The vertices the draw reads from: the user data, or the stream from
    // the first vertex (not for an indexed draw).
    const std::byte* vertex = upData;
    std::uint64_t available = upData ? bytesRead / layout.stride : 0; // whole vertices
    if (!vertex && m_stream && !indexed &&
        (std::uint64_t{firstVertex} + 1) * layout.stride <= m_stream->m_data.size()) {
        vertex = m_stream->m_data.data() + std::size_t{firstVertex} * layout.stride;
        available = m_stream->m_data.size() / layout.stride - firstVertex;
    }
    if (vertex) {
        t += "  first vertex:";
        words(vertex);
        // Every point of a point list: one particle each (position, size,
        // colour), where a full-screen description says little.
        if (primitive == D3DPT_POINTLIST)
            for (std::uint32_t v = 1; v < count && v < available; ++v) {
                t += std::format("  point {}:", v);
                words(vertex + std::size_t{v} * layout.stride);
            }
    }
    if ((m_vertexShader & 1) != 0) {
        const std::size_t i = (m_vertexShader >> 1) - 1;
        const VertexShaderObject* vso = i < m_vertexShaders.size() ? m_vertexShaders[i].get() : nullptr;
        t += std::format("  vs program {:x} #{} ({} instructions)\n", m_vertexShader, vso ? vso->id : 0,
                         vso ? vso->program.instructions.size() : 0);
        for (const int r : {0, 1, 2, 3, 4, 5, 16, 17, 80}) {
            const auto& c = m_vsConstants[static_cast<std::size_t>(r + nv2a::kConstantBias)];
            t += std::format("    c{} = ({:g}, {:g}, {:g}, {:g})\n", r, c[0], c[1], c[2], c[3]);
        }
    } else {
        t += std::format(
            "  vs fvf {:x} lighting {} ambient {} colorvertex {} sources d{} a{} s{} e{} specular {} "
            "normalize {}\n",
            m_vertexShader, rs[D3DRS_LIGHTING], colorText(rs[D3DRS_AMBIENT]), rs[D3DRS_COLORVERTEX],
            rs[D3DRS_DIFFUSEMATERIALSOURCE], rs[D3DRS_AMBIENTMATERIALSOURCE],
            rs[D3DRS_SPECULARMATERIALSOURCE], rs[D3DRS_EMISSIVEMATERIALSOURCE], rs[D3DRS_SPECULARENABLE],
            rs[D3DRS_NORMALIZENORMALS]);
        if (rs[D3DRS_LIGHTING] != 0) {
            t += std::format("  material d{} a{} s{} e{} power {:.3g}\n", colorText(m_material.Diffuse),
                             colorText(m_material.Ambient), colorText(m_material.Specular),
                             colorText(m_material.Emissive), m_material.Power);
            for (const auto& [index, slot] : m_lights)
                if (slot.enabled)
                    t += std::format("  light {} type {} d{} a{} dir ({:.3g} {:.3g} {:.3g}) range {:.3g}\n",
                                     index, slot.light.Type, colorText(slot.light.Diffuse),
                                     colorText(slot.light.Ambient), slot.light.Direction.x,
                                     slot.light.Direction.y, slot.light.Direction.z, slot.light.Range);
        }
    }
    for (std::uint32_t s = 0; s < 4; ++s)
        if (m_tss[s][D3DTSS_TEXCOORDINDEX] != s || m_tss[s][D3DTSS_TEXTURETRANSFORMFLAGS] != 0)
            t += std::format("  stage {} texcoordindex {:x} transform {:x}\n", s,
                             m_tss[s][D3DTSS_TEXCOORDINDEX], m_tss[s][D3DTSS_TEXTURETRANSFORMFLAGS]);
    if (m_pixelShader != 0) {
        t += std::format("  ps {} combiners {} stages, texture modes {:x}, c0 [", m_pixelShader,
                         rs[D3DRS_PSCOMBINERCOUNT] & 0xFF, rs[D3DRS_PSTEXTUREMODES]);
        for (std::uint32_t s = 0; s < (rs[D3DRS_PSCOMBINERCOUNT] & 0xFF) && s < 8; ++s)
            t += (s ? " " : "") + colorText(rs[D3DRS_PSCONSTANT0_0 + s]);
        t += "]\n";
    } else {
        // The stages that run: from stage 3 with point sprites (kPointSpriteFirstStage).
        const std::uint32_t first = rs[D3DRS_POINTSPRITEENABLE] != 0 ? kPointSpriteFirstStage : 0;
        for (std::uint32_t s = first; s < 4; ++s) {
            const auto& q = m_tss[s];
            if (q[D3DTSS_COLOROP] == D3DTOP_DISABLE)
                break;
            t += std::format(
                "  stage {} color op {} ({:x} {:x} {:x}) alpha op {} ({:x} {:x} {:x}) result {:x}\n", s,
                q[D3DTSS_COLOROP], q[D3DTSS_COLORARG0], q[D3DTSS_COLORARG1], q[D3DTSS_COLORARG2],
                q[D3DTSS_ALPHAOP], q[D3DTSS_ALPHAARG0], q[D3DTSS_ALPHAARG1], q[D3DTSS_ALPHAARG2],
                q[D3DTSS_RESULTARG]);
        }
        t += std::format("  tfactor {}\n", colorText(rs[D3DRS_TEXTUREFACTOR]));
    }
    for (std::uint32_t s = 0; s < 4; ++s) {
        const Texture* x = m_textures[s];
        if (x == nullptr && (stagesUsed & (1u << s)) == 0)
            continue;
        const auto& q = m_tss[s];
        t += std::format("  texture {}: {} {}{}\n", s,
                         x ? std::format("{} ({:x}) {}x{} levels {}{}{}{}", x->m_info ? x->m_info->name : "?",
                                         x->Format(), x->Width(), x->Height(), x->GetLevelCount(),
                                         x->IsCube() ? " cube" : "", x->renderTarget() ? " target" : "",
                                         x->debugName().empty() ? "" : " " + x->debugName())
                           : std::string("none"),
                         (stagesUsed & (1u << s)) == 0 ? "unused"
                         : kinds[s] == TextureKind::None
                             ? "used, unbound (its operations pass CURRENT on, MA 0x00270e30)"
                             : "used",
                         (stagesUsed & (1u << s)) == 0
                             ? std::string{}
                             : std::format(" address {} {} filter mag {} min {} mip {} lod bias {:g}",
                                           q[D3DTSS_ADDRESSU], q[D3DTSS_ADDRESSV], q[D3DTSS_MAGFILTER],
                                           q[D3DTSS_MINFILTER], q[D3DTSS_MIPFILTER],
                                           std::bit_cast<float>(q[D3DTSS_MIPMAPLODBIAS])));
    }
    t += std::format("  z {} write {} func {} cull {} fill {} shade {} zbias {} colorwrite {:x}\n",
                     rs[D3DRS_ZENABLE], rs[D3DRS_ZWRITEENABLE], rs[D3DRS_ZFUNC], rs[D3DRS_CULLMODE],
                     rs[D3DRS_FILLMODE], rs[D3DRS_SHADEMODE], rs[D3DRS_ZBIAS], rs[D3DRS_COLORWRITEENABLE]);
    t += std::format("  blend {} src {} dst {} op {:x} alphatest {} func {} ref {} fog {} table {} color {} "
                     "start {:.4g} end {:.4g}\n",
                     rs[D3DRS_ALPHABLENDENABLE], rs[D3DRS_SRCBLEND], rs[D3DRS_DESTBLEND], rs[D3DRS_BLENDOP],
                     rs[D3DRS_ALPHATESTENABLE], rs[D3DRS_ALPHAFUNC], rs[D3DRS_ALPHAREF], rs[D3DRS_FOGENABLE],
                     rs[D3DRS_FOGTABLEMODE], colorText(rs[D3DRS_FOGCOLOR]), rsf(D3DRS_FOGSTART),
                     rsf(D3DRS_FOGEND));
    if (rs[D3DRS_STENCILENABLE] != 0)
        t += std::format("  stencil func {} ref {} mask {:x} write {:x} fail {} zfail {} pass {}\n",
                         rs[D3DRS_STENCILFUNC], rs[D3DRS_STENCILREF], rs[D3DRS_STENCILMASK],
                         rs[D3DRS_STENCILWRITEMASK], rs[D3DRS_STENCILFAIL], rs[D3DRS_STENCILZFAIL],
                         rs[D3DRS_STENCILPASS]);
    if (primitive == D3DPT_POINTLIST)
        t += std::format("  points sprite {} scale {} size {:g} min {:g} max {:g} A {:g} B {:g} C {:g}\n",
                         rs[D3DRS_POINTSPRITEENABLE], rs[D3DRS_POINTSCALEENABLE], rsf(D3DRS_POINTSIZE),
                         rsf(D3DRS_POINTSIZE_MIN), rsf(D3DRS_POINTSIZE_MAX), rsf(D3DRS_POINTSCALE_A),
                         rsf(D3DRS_POINTSCALE_B), rsf(D3DRS_POINTSCALE_C));
}

void Device::flushTrace() {
    if (!m_trace.empty()) {
        const auto path = std::filesystem::absolute(str::toPath(std::format("xgfx_trace_{}.txt", m_frame)));
        if (file::writeAtomic(path, m_trace))
            log::info("xgfx: {} draws of frame {} traced to {}", m_traceDraw, m_frame, str::fromPath(path));
        m_trace.clear();
    }
    m_traceDraw = 0;
}

// --- Resources ---------------------------------------------------------------------

std::unique_ptr<Texture> Device::CreateTexture(std::uint32_t width, std::uint32_t height,
                                               std::uint32_t levels, std::uint32_t usage,
                                               std::uint32_t format) {
    const XboxFormatInfo* info = xboxFormatInfo(format);
    if (!info || width == 0 || height == 0) {
        fail(std::format("CreateTexture: format 0x{:x} {}x{} not supported", format, width, height));
        return nullptr;
    }
    const bool pow2 = std::has_single_bit(width) && std::has_single_bit(height);
    if (info->swizzled && !pow2) {
        fail(std::format("CreateTexture: swizzled format {} needs power-of-two sizes ({}x{})", info->name,
                         width, height));
        return nullptr;
    }
    std::uint32_t full = 1;
    while (full < 32 && ((width >> full) || (height >> full)))
        ++full;
    if (levels == 0 || levels > full)
        levels = full;
    auto t = std::unique_ptr<Texture>(new Texture());
    t->m_rhi = &m_rhi;
    t->m_width = width;
    t->m_height = height;
    t->m_levels = levels;
    t->m_format = format;
    t->m_usage = usage;
    t->m_info = info;
    t->m_renderTarget = (usage & D3DUSAGE_RENDERTARGET) != 0;
    render::TextureDesc d;
    d.width = width;
    d.height = height;
    d.mipLevels = levels;
    d.format = info->storage;
    d.usage = info->depth
                  ? render::TextureUsage::DepthStencil | render::TextureUsage::Sampled
                  : static_cast<std::uint8_t>(render::TextureUsage::Sampled |
                                              (t->m_renderTarget ? render::TextureUsage::RenderTarget : 0));
    d.debugName = std::format("xgfx {} {}x{}", info->name, width, height);
    t->m_handle = m_rhi.createTexture(d);
    if (!t->m_handle) {
        fail("CreateTexture: the RHI refused " + d.debugName);
        return nullptr;
    }
    t->m_data.resize(levels);
    t->m_surfaces.resize(levels);
    return t;
}

std::unique_ptr<Texture> Device::CreateCubeTexture(std::uint32_t edge, std::uint32_t levels,
                                                   std::uint32_t usage, std::uint32_t format) {
    const XboxFormatInfo* info = xboxFormatInfo(format);
    if (!info || info->depth || edge == 0 || (info->swizzled && !std::has_single_bit(edge))) {
        fail(std::format("CreateCubeTexture: format 0x{:x} edge {} not supported", format, edge));
        return nullptr;
    }
    std::uint32_t full = 1;
    while (full < 32 && (edge >> full))
        ++full;
    if (levels == 0 || levels > full)
        levels = full;
    auto t = std::unique_ptr<Texture>(new Texture());
    t->m_rhi = &m_rhi;
    t->m_width = t->m_height = edge;
    t->m_levels = levels;
    t->m_format = format;
    t->m_usage = usage;
    t->m_info = info;
    t->m_cube = true;
    t->m_renderTarget = (usage & D3DUSAGE_RENDERTARGET) != 0;
    render::TextureDesc d;
    d.width = d.height = edge;
    d.mipLevels = levels;
    d.format = info->storage;
    d.type = render::TextureType::Cube;
    d.usage = static_cast<std::uint8_t>(render::TextureUsage::Sampled |
                                        (t->m_renderTarget ? render::TextureUsage::RenderTarget : 0));
    d.debugName = std::format("xgfx cube {} {}", info->name, edge);
    t->m_handle = m_rhi.createTexture(d);
    if (!t->m_handle) {
        fail("CreateCubeTexture: the RHI refused " + d.debugName);
        return nullptr;
    }
    t->m_data.resize(std::size_t{levels} * 6);
    t->m_surfaces.resize(std::size_t{levels} * 6);
    return t;
}

std::unique_ptr<VertexBuffer> Device::CreateVertexBuffer(std::uint32_t length) {
    if (length == 0)
        return nullptr;
    auto b = std::unique_ptr<VertexBuffer>(new VertexBuffer());
    b->m_rhi = &m_rhi;
    b->m_data.assign(length, std::byte{0});
    b->m_handle = m_rhi.createBuffer(render::BufferKind::Vertex, length, b->m_data.data());
    b->m_frame = &m_frame;
    return b;
}

std::unique_ptr<IndexBuffer> Device::CreateIndexBuffer(std::uint32_t length) {
    auto b = std::unique_ptr<IndexBuffer>(new IndexBuffer());
    b->m_data.assign((length + 1) / 2, 0);
    return b;
}

std::unique_ptr<Surface> Device::CreateImageSurface(std::uint32_t width, std::uint32_t height,
                                                    std::uint32_t format) {
    const XboxFormatInfo* info = xboxFormatInfo(format);
    if (!info || !info->depth || width == 0 || height == 0) {
        fail(std::format("CreateImageSurface: format 0x{:x} is not a depth format xgfx provides", format));
        return nullptr;
    }
    auto s = std::make_unique<Surface>();
    s->m_kind = Surface::Kind::Image;
    s->m_desc = {format, D3DUSAGE_DEPTHSTENCIL, width, height};
    render::TextureDesc d;
    d.width = width;
    d.height = height;
    d.format = render::TextureFormat::D24S8;
    d.usage = render::TextureUsage::DepthStencil;
    d.debugName = "xgfx depth surface";
    s->m_depth = m_rhi.createTexture(d);
    s->m_rhi = &m_rhi;
    if (!s->m_depth) {
        fail("CreateImageSurface: the RHI refused the depth texture");
        return nullptr;
    }
    return s;
}

} // namespace ma::xgfx
