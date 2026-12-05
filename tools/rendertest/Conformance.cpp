// rendertest --conformance: the RHI feature cases (see Conformance.h).
//
// Every case draws into the 320x240 scene target and is captured from the
// window (the scene composited 1:1). Most cases draw pre-transformed
// (XYZRHW) geometry in the target's pixels, so probe positions are exact;
// probes compare with values computed on the CPU from the same inputs (the
// texture decoders of render/TextureFormats.h, Direct3D's blend, stencil and
// depth rules), with a small tolerance for the GPU's rounding.

#include "Conformance.h"

#include "core/Log.h"
#include "core/StringUtil.h"
#include "render/Device.h"
#include "render/ImageUtil.h"
#include "render/Overlay2D.h"
#include "render/Renderer.h"
#include "render/TextureFormats.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <format>
#include <functional>
#include <print>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::render;

namespace {

constexpr std::uint32_t kWidth = 320;
constexpr std::uint32_t kHeight = 240;
constexpr float kW = 320.0f;
constexpr float kH = 240.0f;

// --- Shaders ---------------------------------------------------------------------

// One vertex shader for every case: XYZRHW or world/view/projection, the
// fixed-function point size, every input passed on.
constexpr const char* kVertex = R"(
FRAME_BLOCK {
    mat4 view;
    mat4 proj;
    mat4 viewProj;
    vec4 cameraPos;
    vec4 fogColor;
    vec4 fogParams;
    vec4 ambient;
    vec4 lightDir[3];
    vec4 lightColor[3];
} frame;
DRAW_BLOCK {
    mat4 world;
    vec4 color;
    float alphaRef;
    uint flags;
    vec4 emissive;
} draw;
OUT(0) vec4 vColor;
OUT(1) vec4 vSpecular;
OUT(2) vec4 vUv0;
OUT(3) vec4 vUv1;
OUT(4) float vDepth;
OUT(5) vec3 vNormal;
void main() {
    vec4 clip;
    vec3 eye = vec3(0.0);
    if (ma_pretransformed()) {
        clip = ma_rhwToClip(maInPosition);
    } else {
        vec4 viewPos = frame.view * (draw.world * vec4(maInPosition.xyz, 1.0));
        eye = viewPos.xyz;
        clip = frame.proj * viewPos;
    }
    gl_Position = ma_finishPosition(clip);
    gl_PointSize = ma_pointSize(ma_inPointSize(), eye);
    vColor = maInDiffuse * draw.color;
    vSpecular = maInSpecular;
    vUv0 = maInTexCoord0;
    vUv1 = maInTexCoord1;
    vDepth = clip.w;
    vNormal = maInNormal;
}
)";

constexpr const char* kFragmentHead = R"(
IN(0) vec4 vColor;
IN(1) vec4 vSpecular;
IN(2) vec4 vUv0;
IN(3) vec4 vUv1;
IN(4) float vDepth;
IN(5) vec3 vNormal;
layout(location = 0) out vec4 oColor;
)";

// Fragment bodies: compute `c`; the alpha test and fog follow.
namespace Frag {
constexpr const char* Color = "vec4 c = vColor;";
constexpr const char* Tex = "vec4 c = vColor * texture(maTex0, ma_spriteCoord(vUv0.xy));";
constexpr const char* Cube = "vec4 c = texture(maTex0, vUv0.xyz);";
constexpr const char* Depth = "vec4 c = vec4(texture(maTex0, vUv0.xy).rrr, 1.0);";
constexpr const char* Uv0 = "vec4 c = vec4(vUv0.xyz, 1.0);";
constexpr const char* Uv0w = "vec4 c = vec4(vUv0.www, 1.0);";
constexpr const char* Uv1 = "vec4 c = vec4(vUv1.xyz, 1.0);";
constexpr const char* Specular = "vec4 c = vec4(vColor.rgb + vSpecular.rgb, 1.0);";
constexpr const char* Normal = "vec4 c = vec4(vNormal * 0.5 + 0.5, 1.0);";
constexpr const char* User = "vec4 c = vColor * u.tint[1] + u.tint[0];";
} // namespace Frag

// --- Geometry ----------------------------------------------------------------------

// XYZRHW | DIFFUSE | TEX1.
struct TV {
    float x, y, z, rhw;
    std::uint32_t color;
    float u, v;
};
constexpr std::uint32_t kFvfT = Fvf::XYZRHW | Fvf::Diffuse | Fvf::texCount(1);

// XYZRHW | DIFFUSE | TEX1 with a 3D texture coordinate.
struct TV3 {
    float x, y, z, rhw;
    std::uint32_t color;
    float u, v, w;
};
constexpr std::uint32_t kFvfT3 = Fvf::XYZRHW | Fvf::Diffuse | Fvf::texCount(1) | Fvf::texCoordSize(0, 3);

// A rectangle as a triangle strip (top-left, top-right, bottom-left,
// bottom-right): clockwise on screen, Direct3D's front face.
std::array<TV, 4> rect(float x, float y, float w, float h, std::uint32_t color, float z = 0.5f, float u0 = 0,
                       float v0 = 0, float u1 = 1, float v1 = 1) {
    return {{{x, y, z, 1, color, u0, v0},
             {x + w, y, z, 1, color, u1, v0},
             {x, y + h, z, 1, color, u0, v1},
             {x + w, y + h, z, 1, color, u1, v1}}};
}
// The same rectangle wound the other way (counter-clockwise on screen).
std::array<TV, 4> rectCcw(float x, float y, float w, float h, std::uint32_t color, float z) {
    auto r = rect(x, y, w, h, color, z);
    std::swap(r[1], r[2]);
    return r;
}

std::uint32_t argb(int r, int g, int b, int a = 255) {
    return d3dColor(static_cast<std::uint8_t>(r), static_cast<std::uint8_t>(g), static_cast<std::uint8_t>(b),
                    static_cast<std::uint8_t>(a));
}

// A 2D pipeline: no culling, no depth.
PipelineState flat(Topology topology = Topology::TriangleStrip) {
    PipelineState s;
    s.topology = topology;
    d3dCull(s, D3DCull::None);
    s.depthTest = false;
    s.depthWrite = false;
    return s;
}

SamplerDesc pointClamp() {
    SamplerDesc s;
    s.filter = Filter::Point;
    s.addressU = s.addressV = s.addressW = AddressMode::Clamp;
    return s;
}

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
    explicit Ctx(Device& dev) : m_dev(dev) {}
    ~Ctx() {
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
    ShaderHandle shader(const char* body, TextureKind tex0 = TextureKind::Tex2D, const char* extra = "") {
        ShaderDesc d;
        d.vertexSource = kVertex;
        d.fragmentSource = std::string(kFragmentHead) + extra + "\nvoid main() {\n    " + body +
                           "\n    ma_alphaTest(c.a);\n    oColor = ma_applyFog(c, vDepth);\n}\n";
        d.textures = {tex0, TextureKind::None, TextureKind::None, TextureKind::None};
        d.debugName = body;
        std::string error;
        const ShaderHandle h = m_dev.createShader(d, &error);
        if (!h)
            m_errors.push_back("shader: " + error);
        m_shaders.push_back(h);
        return h;
    }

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

private:
    Device& m_dev;
    std::vector<TextureHandle> m_textures;
    std::vector<BufferHandle> m_buffers;
    std::vector<ShaderHandle> m_shaders;
    std::vector<Probe> m_probes;
    std::vector<std::string> m_errors;
};

std::array<TextureBinding, kMaxTextureStages> stage0(TextureHandle t, SamplerDesc s = pointClamp()) {
    std::array<TextureBinding, kMaxTextureStages> b{};
    b[0] = {t, s};
    return b;
}

int to8(float v) {
    return static_cast<int>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f));
}

// --- Case: texture formats -----------------------------------------------------------

struct Rgba8 {
    std::uint8_t r, g, b, a;
};

Rgba8 refTexel(int i, int j) {
    return {static_cast<std::uint8_t>(i * 32 + 16), static_cast<std::uint8_t>(j * 32 + 16),
            static_cast<std::uint8_t>(((i + j) & 1) ? 230 : 40),
            static_cast<std::uint8_t>(i * 32 + j * 4 + 3)};
}

void put16(std::vector<std::uint8_t>& d, std::uint32_t v) {
    d.push_back(static_cast<std::uint8_t>(v));
    d.push_back(static_cast<std::uint8_t>(v >> 8));
}

// 8x8 texels of `format` made from refTexel (block formats: four
// hand-made blocks covering every mode).
std::vector<std::uint8_t> encode8x8(TextureFormat f, std::vector<std::uint32_t>& palette) {
    std::vector<std::uint8_t> d;
    if (formatInfo(f).compressed) {
        const std::uint16_t colors[4][2] = {
            {0xF800, 0x001F}, {0x07E0, 0xFFE0}, {0xFFFF, 0x0000}, {0x0000, 0x8410}};
        for (int blk = 0; blk < 4; ++blk) {
            if (f == TextureFormat::DXT3) {
                for (int t = 0; t < 16; t += 2)
                    d.push_back(static_cast<std::uint8_t>(t | ((t + 1) << 4)));
            } else if (f == TextureFormat::DXT5) {
                const bool eight = blk % 2 == 0;
                d.push_back(eight ? 255 : 20);
                d.push_back(eight ? 0 : 200);
                std::uint64_t bits = 0;
                for (int t = 0; t < 16; ++t)
                    bits |= static_cast<std::uint64_t>((t + blk) & 7) << (3 * t);
                for (int i = 0; i < 6; ++i)
                    d.push_back(static_cast<std::uint8_t>(bits >> (8 * i)));
            }
            put16(d, colors[blk][0]);
            put16(d, colors[blk][1]);
            for (int row = 0; row < 4; ++row) {
                std::uint8_t b = 0;
                for (int px = 0; px < 4; ++px)
                    b = static_cast<std::uint8_t>(b | (((px + row + blk) & 3) << (px * 2)));
                d.push_back(b);
            }
        }
        // Blocks are stored row by row: (0,0), (1,0), (0,1), (1,1).
        return d;
    }
    palette.resize(256);
    for (std::uint32_t k = 0; k < 256; ++k)
        palette[k] = d3dColor(static_cast<std::uint8_t>(k), static_cast<std::uint8_t>(255 - k),
                              static_cast<std::uint8_t>(k * 7), static_cast<std::uint8_t>(k * 3));
    for (int j = 0; j < 8; ++j) {
        for (int i = 0; i < 8; ++i) {
            const Rgba8 t = refTexel(i, j);
            switch (f) {
            case TextureFormat::RGBA8:
                d.insert(d.end(), {t.r, t.g, t.b, t.a});
                break;
            case TextureFormat::A8R8G8B8:
                d.insert(d.end(), {t.b, t.g, t.r, t.a});
                break;
            case TextureFormat::X8R8G8B8:
                d.insert(d.end(), {t.b, t.g, t.r, 0x5A});
                break;
            case TextureFormat::R5G6B5:
                put16(d, (t.r >> 3u) << 11 | (t.g >> 2u) << 5 | (t.b >> 3u));
                break;
            case TextureFormat::X1R5G5B5:
                put16(d, static_cast<std::uint32_t>((i + j) & 1) << 15 | (t.r >> 3u) << 10 |
                             (t.g >> 3u) << 5 | (t.b >> 3u));
                break;
            case TextureFormat::A1R5G5B5:
                put16(d, static_cast<std::uint32_t>(t.a >= 128) << 15 | (t.r >> 3u) << 10 | (t.g >> 3u) << 5 |
                             (t.b >> 3u));
                break;
            case TextureFormat::A4R4G4B4:
                put16(d, (t.a >> 4u) << 12 | (t.r >> 4u) << 8 | (t.g >> 4u) << 4 | (t.b >> 4u));
                break;
            case TextureFormat::L8:
                d.push_back(t.r);
                break;
            case TextureFormat::A8:
                d.push_back(t.a);
                break;
            case TextureFormat::A8L8:
                d.insert(d.end(), {t.r, t.a});
                break;
            case TextureFormat::P8:
                d.push_back(static_cast<std::uint8_t>((i * 8 + j) * 4 + 1));
                break;
            default:
                break;
            }
        }
    }
    return d;
}

void caseFormats(Ctx& c) {
    const TextureFormat formats[] = {
        TextureFormat::A8R8G8B8, TextureFormat::X8R8G8B8, TextureFormat::R5G6B5, TextureFormat::X1R5G5B5,
        TextureFormat::A1R5G5B5, TextureFormat::A4R4G4B4, TextureFormat::L8,     TextureFormat::A8,
        TextureFormat::A8L8,     TextureFormat::DXT1,     TextureFormat::DXT3,   TextureFormat::DXT5,
        TextureFormat::P8,       TextureFormat::RGBA8};
    const Rgb bg{64, 96, 128};
    const ShaderHandle sh = c.shader(Frag::Tex);
    c.scene(bg);
    PipelineState st = flat();
    st.blend = BlendState::d3d(BlendFactor::SrcAlpha, BlendFactor::InvSrcAlpha);
    for (std::size_t n = 0; n < std::size(formats); ++n) {
        const TextureFormat f = formats[n];
        std::vector<std::uint32_t> palette;
        const std::vector<std::uint8_t> data = encode8x8(f, palette);
        TextureDesc td;
        td.width = td.height = 8;
        td.format = f;
        td.debugName = formatInfo(f).name;
        const TextureData level{data.data(), 0, palette.empty() ? nullptr : palette.data()};
        const TextureHandle tex = c.texture(td, std::span(&level, 1));
        const float x0 = 8.0f + static_cast<float>(n % 5) * 62.0f,
                    y0 = 8.0f + static_cast<float>(n / 5) * 62.0f;
        const auto q = rect(x0, y0, 56, 56, argb(255, 255, 255));
        c.draw(q, st, sh, stage0(tex));
        // The expected picture: the CPU decoder, blended over the clear colour.
        std::vector<std::uint8_t> decoded(8 * 8 * 4);
        decodeToBgra8(f, data.data(), 8, 8, 0, palette.data(), decoded.data());
        for (int j = 0; j < 8; ++j) {
            for (int i = 0; i < 8; ++i) {
                const std::uint8_t* p = &decoded[static_cast<std::size_t>(j * 8 + i) * 4];
                const float a = p[3] / 255.0f;
                auto blend = [&](int src, int dst) {
                    return to8(src / 255.0f * a + dst / 255.0f * (1.0f - a));
                };
                c.probe(static_cast<int>(x0) + i * 7 + 3, static_cast<int>(y0) + j * 7 + 3,
                        {blend(p[2], bg.r), blend(p[1], bg.g), blend(p[0], bg.b)},
                        std::format("{} texel ({}, {})", formatInfo(f).name, i, j), 4);
            }
        }
    }
    c.dev().endScene();
}

// --- Case: texture updates, row pitches, compressed mips, address modes ----------------

// Texel (i, j) of decoded B, G, R, A bytes as an Rgb.
Rgb texelOf(const std::vector<std::uint8_t>& bgra, int i, int j, int width = 8) {
    const std::uint8_t* p = &bgra[static_cast<std::size_t>(j * width + i) * 4];
    return {p[2], p[1], p[0]};
}

void caseUpdates(Ctx& c) {
    Device& dev = c.dev();
    const ShaderHandle sh = c.shader(Frag::Tex);
    c.scene({0, 0, 0});
    auto make = [&](TextureFormat f, const std::vector<std::uint8_t>& data,
                    const std::vector<std::uint32_t>& palette, std::uint32_t pitch = 0) {
        TextureDesc td;
        td.width = td.height = 8;
        td.format = f;
        td.debugName = std::string("update ") + formatInfo(f).name;
        const TextureData level{data.data(), pitch, palette.empty() ? nullptr : palette.data()};
        return c.texture(td, std::span(&level, 1));
    };
    auto show = [&](TextureHandle t, float x, float y, SamplerDesc smp = pointClamp(), float size = 48) {
        c.draw(rect(x, y, size, size, argb(255, 255, 255)), flat(), sh, stage0(t, smp));
    };
    // A4R4G4B4: a 4x4 rectangle replaced.
    {
        std::vector<std::uint32_t> none;
        std::vector<std::uint8_t> data = encode8x8(TextureFormat::A4R4G4B4, none);
        const TextureHandle t = make(TextureFormat::A4R4G4B4, data, none);
        std::vector<std::uint8_t> patch;
        for (int i = 0; i < 16; ++i)
            put16(patch, 0xFF80); // A F, R F, G 8, B 0
        dev.updateTexture(t, 0, {2, 2, 4, 4}, patch.data());
        show(t, 8, 8);
        std::vector<std::uint8_t> ref(256);
        decodeToBgra8(TextureFormat::A4R4G4B4, data.data(), 8, 8, 0, nullptr, ref.data());
        c.probe(8 + 3 * 6 + 3, 8 + 3 * 6 + 3, {255, 136, 0}, "A4R4G4B4 updated texel");
        c.probe(8 + 3, 8 + 3, texelOf(ref, 0, 0), "A4R4G4B4 texel outside the update");
    }
    // DXT1: the top-right block replaced by a green one.
    {
        std::vector<std::uint32_t> none;
        std::vector<std::uint8_t> data = encode8x8(TextureFormat::DXT1, none);
        const TextureHandle t = make(TextureFormat::DXT1, data, none);
        const std::uint8_t green[8] = {0xE0, 0x07, 0xE0, 0x07, 0, 0, 0, 0};
        dev.updateTexture(t, 0, {4, 0, 4, 4}, green);
        show(t, 64, 8);
        std::vector<std::uint8_t> ref(256);
        decodeToBgra8(TextureFormat::DXT1, data.data(), 8, 8, 0, nullptr, ref.data());
        c.probe(64 + 5 * 6 + 3, 8 + 1 * 6 + 3, {0, 255, 0}, "DXT1 updated block");
        c.probe(64 + 1 * 6 + 3, 8 + 1 * 6 + 3, texelOf(ref, 1, 1), "DXT1 block outside the update", 4);
    }
    // P8: new indices with a new palette, then a corner with the kept palette.
    {
        std::vector<std::uint32_t> palette;
        std::vector<std::uint8_t> data = encode8x8(TextureFormat::P8, palette);
        const TextureHandle t = make(TextureFormat::P8, data, palette);
        std::vector<std::uint32_t> second(256);
        for (std::uint32_t k = 0; k < 256; ++k)
            second[k] =
                d3dColor(static_cast<std::uint8_t>(255 - k), static_cast<std::uint8_t>(k / 2), 200, 255);
        std::vector<std::uint8_t> indices(64);
        for (std::size_t i = 0; i < indices.size(); ++i)
            indices[i] = static_cast<std::uint8_t>(i * 3);
        dev.updateTexture(t, 0, {0, 0, 8, 8}, indices.data(), 0, 0, second.data());
        const std::uint8_t corner[4] = {250, 250, 250, 250};
        dev.updateTexture(t, 0, {0, 0, 2, 2}, corner);
        show(t, 120, 8);
        auto expect = [&](std::uint8_t index) {
            const std::uint32_t e = second[index];
            return Rgb{static_cast<int>((e >> 16) & 255), static_cast<int>((e >> 8) & 255),
                       static_cast<int>(e & 255)};
        };
        c.probe(120 + 5 * 6 + 3, 8 + 4 * 6 + 3, expect(static_cast<std::uint8_t>((4 * 8 + 5) * 3)),
                "P8 new palette");
        c.probe(120 + 3, 8 + 3, expect(250), "P8 update keeps the palette");
    }
    // A8R8G8B8 with padded rows, created and updated.
    {
        std::vector<std::uint32_t> none;
        const std::vector<std::uint8_t> tight = encode8x8(TextureFormat::A8R8G8B8, none);
        std::vector<std::uint8_t> padded(8 * 40, 0xEE);
        for (int y = 0; y < 8; ++y)
            std::memcpy(&padded[static_cast<std::size_t>(y) * 40], &tight[static_cast<std::size_t>(y) * 32],
                        32);
        const TextureHandle t = make(TextureFormat::A8R8G8B8, padded, none, 40);
        std::vector<std::uint8_t> patch(3 * 12, 0x11);
        for (int y = 0; y < 3; ++y)
            for (int x = 0; x < 2; ++x) {
                std::uint8_t* q = &patch[static_cast<std::size_t>(y) * 12 + static_cast<std::size_t>(x) * 4];
                q[0] = 0;
                q[1] = 0;
                q[2] = 255;
                q[3] = 255;
            }
        dev.updateTexture(t, 0, {6, 5, 2, 3}, patch.data(), 12);
        show(t, 176, 8);
        c.probe(176 + 2 * 6 + 3, 8 + 3 * 6 + 3, texelOf(tight, 2, 3), "row pitch at creation");
        c.probe(176 + 7 * 6 + 3, 8 + 7 * 6 + 3, {255, 0, 0}, "row pitch in an update");
    }
    // DXT1 mip tail: levels of 8, 4, 2 and 1 texels, one colour each.
    {
        const std::uint16_t colors[4] = {0xF800, 0x07E0, 0x001F, 0xFFE0};
        const Rgb expected[4] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 0}};
        std::vector<std::vector<std::uint8_t>> blocks(4);
        std::vector<TextureData> levels;
        for (std::size_t l = 0; l < 4; ++l) {
            const int count = l == 0 ? 4 : 1;
            for (int b = 0; b < count; ++b) {
                put16(blocks[l], colors[l]);
                put16(blocks[l], colors[l]);
                blocks[l].insert(blocks[l].end(), 4, 0);
            }
        }
        for (const auto& b : blocks)
            levels.push_back({b.data(), 0});
        TextureDesc td;
        td.width = td.height = 8;
        td.format = TextureFormat::DXT1;
        td.mipLevels = 4;
        td.debugName = "dxt1 mips";
        const TextureHandle t = c.texture(td, levels);
        SamplerDesc pp = pointClamp();
        pp.filter = Filter::Custom;
        pp.magFilter = pp.minFilter = pp.mipFilter = TexFilter::Point;
        for (int l = 0; l < 4; ++l) {
            // 8 texels over 16 pixels: lambda -1, plus the bias.
            SamplerDesc s = pp;
            s.mipLodBias = static_cast<float>(l + 1);
            const float x = 8.0f + static_cast<float>(l) * 24.0f;
            show(t, x, 72, s, 16);
            c.probe(static_cast<int>(x) + 8, 80, expected[l], std::format("DXT1 mip level {}", l));
        }
    }
    // Address modes on a 2x2 texture (red, green / blue, white), u and v 0..2.
    {
        const std::uint8_t px[16] = {0, 0, 255, 255, 0, 255, 0, 255, 255, 0, 0, 255, 255, 255, 255, 255};
        TextureDesc td;
        td.width = td.height = 2;
        td.format = TextureFormat::A8R8G8B8;
        td.debugName = "address";
        const TextureData level{px, 0};
        const TextureHandle t = c.texture(td, std::span(&level, 1));
        const AddressMode modes[4] = {AddressMode::Wrap, AddressMode::Mirror, AddressMode::Clamp,
                                      AddressMode::Border};
        const Rgb alongU[4] = {{0, 255, 0}, {255, 0, 0}, {0, 255, 0}, {0, 0, 0}};
        const Rgb alongV[4] = {{0, 0, 255}, {255, 0, 0}, {0, 0, 255}, {0, 0, 0}};
        for (int m = 0; m < 4; ++m) {
            SamplerDesc s = pointClamp();
            s.addressU = s.addressV = modes[m];
            s.border = BorderColor::OpaqueBlack;
            const float x = 120.0f + static_cast<float>(m) * 40.0f;
            c.draw(rect(x, 72, 32, 32, argb(255, 255, 255), 0.5f, 0, 0, 2, 2), flat(), sh, stage0(t, s));
            c.probe(static_cast<int>(x) + 24, 72 + 4, alongU[m], std::format("address mode {} along u", m));
            c.probe(static_cast<int>(x) + 4, 72 + 24, alongV[m], std::format("address mode {} along v", m));
        }
    }
    dev.endScene();
}

// --- Case: mip chains ------------------------------------------------------------------

void caseMips(Ctx& c) {
    const Rgb colors[7] = {{255, 0, 0},   {0, 255, 0},   {0, 0, 255},    {255, 255, 0},
                           {255, 0, 255}, {0, 255, 255}, {255, 255, 255}};
    std::vector<std::vector<std::uint8_t>> levels;
    std::vector<TextureData> data;
    for (std::uint32_t l = 0; l < 7; ++l) {
        const std::uint32_t s = 64u >> l;
        std::vector<std::uint8_t> px(static_cast<std::size_t>(s) * s * 4);
        for (std::size_t i = 0; i < px.size(); i += 4) {
            px[i] = static_cast<std::uint8_t>(colors[l].b);
            px[i + 1] = static_cast<std::uint8_t>(colors[l].g);
            px[i + 2] = static_cast<std::uint8_t>(colors[l].r);
            px[i + 3] = 255;
        }
        levels.push_back(std::move(px));
    }
    for (const auto& l : levels)
        data.push_back({l.data(), 0});
    TextureDesc td;
    td.width = td.height = 64;
    td.mipLevels = 7;
    td.format = TextureFormat::A8R8G8B8;
    td.debugName = "mips";
    const TextureHandle tex = c.texture(td, data);
    const ShaderHandle sh = c.shader(Frag::Tex);
    c.scene();
    SamplerDesc pp;
    pp.filter = Filter::Custom;
    pp.magFilter = pp.minFilter = pp.mipFilter = TexFilter::Point;
    float x = 8;
    for (int l = 0; l < 5; ++l) {
        const float size = static_cast<float>(64 >> l);
        c.draw(rect(x, 8, size, size, argb(255, 255, 255)), flat(), sh, stage0(tex, pp));
        c.probe(static_cast<int>(x + size / 2), static_cast<int>(8 + size / 2), colors[l],
                std::format("mip level {}", l));
        x += size + 8;
    }
    // MIPFILTER NONE: level 0 at any size; a LOD bias of +2 at 1:1: level 2.
    SamplerDesc none = pp;
    none.mipFilter = TexFilter::None;
    c.draw(rect(8, 90, 16, 16, argb(255, 255, 255)), flat(), sh, stage0(tex, none));
    c.probe(16, 98, colors[0], "MIPFILTER NONE");
    SamplerDesc biased = pp;
    biased.mipLodBias = 2.0f;
    c.draw(rect(40, 90, 64, 64, argb(255, 255, 255)), flat(), sh, stage0(tex, biased));
    c.probe(72, 122, colors[2], "LOD bias +2");
    // Filtering between levels (compared only).
    SamplerDesc tri;
    tri.filter = Filter::Trilinear;
    c.draw(rect(120, 90, 48, 48, argb(255, 255, 255)), flat(), sh, stage0(tex, tri));
    c.dev().endScene();
}

// --- Case: cube maps -------------------------------------------------------------------

void caseCube(Ctx& c) {
    // 2x2 texels per face: the face's colour scaled per quadrant.
    const Rgb base[6] = {{255, 64, 64},  {64, 255, 64},  {64, 64, 255},
                         {255, 255, 64}, {255, 64, 255}, {64, 255, 255}};
    const float scale[4] = {1.0f, 0.75f, 0.5f, 0.25f};
    std::vector<std::vector<std::uint8_t>> faces;
    auto texel = [&](int face, int q) {
        return Rgb{to8(base[face].r / 255.0f * scale[q]), to8(base[face].g / 255.0f * scale[q]),
                   to8(base[face].b / 255.0f * scale[q])};
    };
    for (int f = 0; f < 6; ++f) {
        std::vector<std::uint8_t> px;
        for (int q = 0; q < 4; ++q) {
            const Rgb t = texel(f, q);
            px.insert(px.end(), {static_cast<std::uint8_t>(t.b), static_cast<std::uint8_t>(t.g),
                                 static_cast<std::uint8_t>(t.r), 255});
        }
        faces.push_back(std::move(px));
    }
    std::vector<TextureData> data;
    for (const auto& f : faces)
        data.push_back({f.data(), 0});
    TextureDesc td;
    td.width = td.height = 2;
    td.type = TextureType::Cube;
    td.format = TextureFormat::A8R8G8B8;
    td.debugName = "cube";
    const TextureHandle tex = c.texture(td, data);
    const ShaderHandle sh = c.shader(Frag::Cube, TextureKind::Cube);
    c.scene();
    // Direction for face texture coordinates (s, t) in -1..1, from the cube
    // face selection table Direct3D and both APIs share.
    auto dir = [](int face, float s, float t) -> std::array<float, 3> {
        switch (face) {
        case 0:
            return {1, -t, -s};
        case 1:
            return {-1, -t, s};
        case 2:
            return {s, 1, t};
        case 3:
            return {s, -1, -t};
        case 4:
            return {s, -t, 1};
        default:
            return {-s, -t, -1};
        }
    };
    for (int f = 0; f < 6; ++f) {
        const float x = 10.0f + static_cast<float>(f % 3) * 100.0f,
                    y = 10.0f + static_cast<float>(f / 3) * 110.0f;
        std::array<TV3, 4> v{};
        const float corners[4][2] = {{-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
        for (int k = 0; k < 4; ++k) {
            const auto d = dir(f, corners[k][0], corners[k][1]);
            v[static_cast<std::size_t>(k)] = {x + (corners[k][0] + 1) * 45,
                                              y + (corners[k][1] + 1) * 45,
                                              0.5f,
                                              1,
                                              argb(255, 255, 255),
                                              d[0],
                                              d[1],
                                              d[2]};
        }
        c.drawVerts(std::span<const TV3>(v), kFvfT3, flat(), sh, stage0(tex));
        for (int q = 0; q < 4; ++q)
            c.probe(static_cast<int>(x) + 22 + (q % 2) * 45, static_cast<int>(y) + 22 + (q / 2) * 45,
                    texel(f, q), std::format("cube face {} texel {}", f, q));
    }
    c.dev().endScene();
}

// --- Case: render targets ---------------------------------------------------------------

void caseRenderTargets(Ctx& c) {
    Device& dev = c.dev();
    const ShaderHandle col = c.shader(Frag::Color);
    const ShaderHandle tex = c.shader(Frag::Tex);
    const ShaderHandle depthView = c.shader(Frag::Depth);
    const ShaderHandle cube = c.shader(Frag::Cube, TextureKind::Cube);

    TextureDesc td;
    td.width = td.height = 128;
    td.format = TextureFormat::A8R8G8B8;
    td.usage = TextureUsage::Sampled | TextureUsage::RenderTarget;
    td.debugName = "rt argb";
    const TextureHandle rtA = c.texture(td);
    td.format = TextureFormat::D24S8;
    td.usage = TextureUsage::Sampled | TextureUsage::DepthStencil;
    td.debugName = "rt depth";
    const TextureHandle rtDepth = c.texture(td);
    td.width = td.height = 64;
    td.format = TextureFormat::X8R8G8B8;
    td.usage = TextureUsage::Sampled | TextureUsage::RenderTarget;
    td.debugName = "rt xrgb";
    const TextureHandle rtX = c.texture(td);
    td.format = TextureFormat::R5G6B5;
    td.debugName = "rt 565";
    const TextureHandle rt565 = c.texture(td);
    td.format = TextureFormat::A8R8G8B8;
    td.mipLevels = 2;
    td.debugName = "rt mips";
    const TextureHandle rtMips = c.texture(td);
    td.mipLevels = 1;
    td.width = td.height = 16;
    td.type = TextureType::Cube;
    td.debugName = "rt cube";
    const TextureHandle rtCube = c.texture(td);

    // Pass 1: colour and depth; an asymmetric picture to catch flips.
    ClearValues cv;
    cv.color = {0, 0, 1, 0.5f};
    if (dev.beginRenderTarget({rtA, 0, 0, rtDepth}, cv)) {
        PipelineState st = flat();
        st.depthTest = true;
        st.depthWrite = true;
        st.depthCompare = CompareOp::Less;
        c.draw(rect(0, 0, 64, 32, argb(255, 0, 0), 0.5f), st, col);
        c.draw(rect(32, 0, 64, 64, argb(0, 255, 0), 0.75f), st, col);
    }
    dev.endRenderTarget();
    // An A8R8G8B8 target keeps the alpha written to it and DESTALPHA reads
    // it; an X8R8G8B8 target keeps alpha 1 whatever is written. The same two
    // pipeline states draw into both (the A8R8G8B8 target first, so a
    // pipeline shared between the two would show).
    PipelineState writeAll = flat();
    PipelineState destAlpha = flat();
    destAlpha.blend = BlendState::d3d(BlendFactor::DestAlpha, BlendFactor::Zero);
    TextureDesc ad;
    ad.width = ad.height = 32;
    ad.format = TextureFormat::A8R8G8B8;
    ad.usage = TextureUsage::Sampled | TextureUsage::RenderTarget;
    ad.debugName = "rt dest alpha";
    const TextureHandle rtAlpha = c.texture(ad);
    cv.color = {0, 0, 0, 1};
    if (dev.beginRenderTarget({rtAlpha, 0, 0, {}}, cv)) {
        c.draw(rect(0, 0, 32, 32, argb(0, 0, 0, 64)), writeAll, col);
        c.draw(rect(0, 0, 32, 32, argb(255, 255, 255)), destAlpha, col);
    }
    dev.endRenderTarget();
    cv.color = {1, 1, 0, 0};
    if (dev.beginRenderTarget({rtX, 0, 0, {}}, cv)) {
        c.draw(rect(0, 0, 32, 64, argb(0, 0, 0, 0)), writeAll, col);
        c.draw(rect(0, 0, 32, 64, argb(255, 255, 255)), destAlpha, col);
    }
    dev.endRenderTarget();
    // R5G6B5 stores 5/6 bits.
    cv.color = {1, 0.6f, 0, 1};
    dev.beginRenderTarget({rt565, 0, 0, {}}, cv);
    dev.endRenderTarget();
    cv.color = {0, 1, 1, 1};
    dev.beginRenderTarget({rtMips, 1, 0, {}}, cv);
    dev.endRenderTarget();
    cv.color = {1, 128 / 255.0f, 64 / 255.0f, 1};
    dev.beginRenderTarget({rtCube, 0, 0, {}}, cv); // +X
    dev.endRenderTarget();
    cv.color = {64 / 255.0f, 128 / 255.0f, 1, 1};
    dev.beginRenderTarget({rtCube, 0, 2, {}}, cv); // +Y
    dev.endRenderTarget();

    c.scene();
    c.draw(rect(8, 8, 128, 128, argb(255, 255, 255)), flat(), tex, stage0(rtA));
    c.probe(24, 24, {255, 0, 0}, "target: near quad");
    c.probe(56, 24, {255, 0, 0}, "target: depth test keeps the near quad");
    c.probe(88, 24, {0, 255, 0}, "target: far quad");
    c.probe(56, 56, {0, 255, 0}, "target: far quad below");
    c.probe(116, 116, {0, 0, 255}, "target: clear colour");
    c.draw(rect(144, 8, 64, 64, argb(255, 255, 255)), flat(), depthView, stage0(rtDepth));
    c.probe(144 + 8, 8 + 8, {128, 128, 128}, "depth texture: 0.5", 3);
    c.probe(144 + 40, 8 + 24, {191, 191, 191}, "depth texture: 0.75", 3);
    c.probe(144 + 56, 8 + 56, {255, 255, 255}, "depth texture: cleared 1.0", 3);
    PipelineState blend = flat();
    blend.blend = BlendState::d3d(BlendFactor::SrcAlpha, BlendFactor::InvSrcAlpha);
    c.draw(rect(216, 8, 40, 40, argb(255, 255, 255)), blend, tex, stage0(rtX));
    c.probe(226, 28, {255, 255, 255}, "X8R8G8B8 target: DESTALPHA reads 1 after an alpha 0 write");
    c.probe(246, 28, {255, 255, 0}, "X8R8G8B8 target samples alpha 1");
    c.draw(rect(264, 8, 40, 40, argb(255, 255, 255)), flat(), tex, stage0(rt565));
    c.probe(284, 28, {255, 154, 0}, "R5G6B5 target", 4);
    SamplerDesc mipPoint;
    mipPoint.filter = Filter::Custom;
    mipPoint.magFilter = mipPoint.minFilter = mipPoint.mipFilter = TexFilter::Point;
    c.draw(rect(216, 60, 32, 32, argb(255, 255, 255)), flat(), tex, stage0(rtMips, mipPoint));
    c.probe(232, 76, {0, 255, 255}, "render target mip level 1");
    c.draw(rect(264, 60, 32, 32, argb(255, 255, 255)), flat(), tex, stage0(rtAlpha));
    c.probe(280, 76, {64, 64, 64}, "destination alpha of an A8R8G8B8 target");
    std::array<TV3, 4> v{};
    const float pos[4][2] = {{0, 0}, {40, 0}, {0, 40}, {40, 40}};
    for (int k = 0; k < 4; ++k)
        v[static_cast<std::size_t>(k)] = {
            216 + pos[k][0], 150 + pos[k][1], 0.5f, 1, argb(255, 255, 255), 1, 0, 0};
    c.drawVerts(std::span<const TV3>(v), kFvfT3, flat(), cube, stage0(rtCube));
    c.probe(236, 170, {255, 128, 64}, "cube target face +X");
    for (int k = 0; k < 4; ++k)
        v[static_cast<std::size_t>(k)] = {
            264 + pos[k][0], 150 + pos[k][1], 0.5f, 1, argb(255, 255, 255), 0, 1, 0};
    c.drawVerts(std::span<const TV3>(v), kFvfT3, flat(), cube, stage0(rtCube));
    c.probe(284, 170, {64, 128, 255}, "cube target face +Y");
    dev.endScene();
}

// --- Case: copies from the scene --------------------------------------------------------

void caseCopy(Ctx& c) {
    Device& dev = c.dev();
    const ShaderHandle col = c.shader(Frag::Color);
    const ShaderHandle tex = c.shader(Frag::Tex);
    TextureDesc td;
    td.width = 80;
    td.height = 60;
    td.format = TextureFormat::A8R8G8B8;
    td.usage = TextureUsage::Sampled | TextureUsage::RenderTarget;
    td.debugName = "copy half";
    const TextureHandle half = c.texture(td);
    td.width = td.height = 32;
    td.debugName = "copy same";
    const TextureHandle same = c.texture(td);

    c.scene({0, 0, 0});
    c.draw(rect(0, 0, 80, 60, argb(255, 0, 0)), flat(), col);
    c.draw(rect(80, 0, 80, 60, argb(0, 255, 0)), flat(), col);
    c.draw(rect(0, 60, 80, 60, argb(0, 0, 255)), flat(), col);
    c.draw(rect(80, 60, 80, 60, argb(255, 255, 255)), flat(), col);
    c.draw(rect(8, 8, 16, 16, argb(255, 255, 0)), flat(), col);
    // Inside the pass: interrupted and resumed with its contents.
    dev.copyToTexture({0, 0, 160, 120}, half, 0, {0, 0, 80, 60});
    dev.copyToTexture({0, 0, 32, 32}, same, 0, {0, 0, 32, 32});
    c.draw(rect(180, 10, 80, 60, argb(255, 255, 255)), flat(), tex, stage0(half));
    c.probe(180 + 20, 10 + 22, {255, 0, 0}, "copy: top-left quadrant");
    c.probe(180 + 60, 10 + 15, {0, 255, 0}, "copy: top-right quadrant");
    c.probe(180 + 20, 10 + 45, {0, 0, 255}, "copy: bottom-left quadrant");
    c.probe(180 + 60, 10 + 45, {255, 255, 255}, "copy: bottom-right quadrant");
    c.probe(180 + 8, 10 + 8, {255, 255, 0}, "copy: marker (scaled down)", 40);
    c.draw(rect(180, 100, 64, 64, argb(255, 255, 255)), flat(), tex, stage0(same));
    c.probe(180 + 32, 100 + 32, {255, 255, 0}, "copy 1:1: marker");
    c.probe(180 + 4, 100 + 4, {255, 0, 0}, "copy 1:1: corner");
    c.probe(40, 30, {255, 0, 0}, "scene kept after the copy");
    dev.endScene();
    // Outside a pass: from the resolved scene.
    dev.copyToTexture({80, 60, 32, 32}, same, 0, {0, 0, 32, 32});
    ClearValues keep;
    keep.clearColor = keep.clearDepth = keep.clearStencil = false;
    dev.beginScene(keep);
    c.draw(rect(270, 100, 32, 32, argb(255, 255, 255)), flat(), tex, stage0(same));
    c.probe(286, 116, {255, 255, 255}, "copy between passes");
    c.probe(120, 90, {255, 255, 255}, "scene continued without a clear");
    dev.endScene();
}

// --- Case: depth -------------------------------------------------------------------------

void caseDepth(Ctx& c) {
    const ShaderHandle col = c.shader(Frag::Color);
    c.scene({0, 0, 0});
    const CompareOp ops[8] = {CompareOp::Never,        CompareOp::Less,    CompareOp::Equal,
                              CompareOp::LessEqual,    CompareOp::Greater, CompareOp::NotEqual,
                              CompareOp::GreaterEqual, CompareOp::Always};
    PipelineState base = flat();
    base.depthTest = true;
    base.depthWrite = true;
    base.depthCompare = CompareOp::Always;
    for (int n = 0; n < 8; ++n) {
        const float x = 8.0f + static_cast<float>(n) * 38.0f;
        c.draw(rect(x, 8, 32, 96, argb(80, 80, 80), 0.5f), base, col);
        PipelineState st = base;
        st.depthCompare = ops[n];
        const float zs[3] = {0.25f, 0.5f, 0.75f};
        for (int k = 0; k < 3; ++k) {
            c.draw(rect(x, 8.0f + static_cast<float>(k) * 32.0f, 32, 32, argb(255, 200, 0), zs[k]), st, col);
            const bool pass = [&] {
                const float in = zs[k], stored = 0.5f;
                switch (ops[n]) {
                case CompareOp::Never:
                    return false;
                case CompareOp::Less:
                    return in < stored;
                case CompareOp::Equal:
                    return in == stored;
                case CompareOp::LessEqual:
                    return in <= stored;
                case CompareOp::Greater:
                    return in > stored;
                case CompareOp::NotEqual:
                    return in != stored;
                case CompareOp::GreaterEqual:
                    return in >= stored;
                case CompareOp::Always:
                    return true;
                }
                return false;
            }();
            c.probe(static_cast<int>(x) + 16, 24 + k * 32, pass ? Rgb{255, 200, 0} : Rgb{80, 80, 80},
                    std::format("depth func {} at z {}", static_cast<int>(ops[n]), zs[k]));
        }
    }
    // Depth write off: a later farther quad still passes LESS.
    PipelineState noWrite = base;
    noWrite.depthCompare = CompareOp::Less;
    noWrite.depthWrite = false;
    c.draw(rect(8, 120, 64, 48, argb(0, 0, 255), 0.3f), noWrite, col);
    PipelineState less = base;
    less.depthCompare = CompareOp::Less;
    c.draw(rect(8, 120, 64, 48, argb(0, 255, 0), 0.6f), less, col);
    c.probe(40, 144, {0, 255, 0}, "depth write off");
    // ZBIAS: a coplanar decal wins with the Xbox's bias of 16, not without.
    c.draw(rect(90, 120, 100, 48, argb(80, 80, 80), 0.5f), less, col);
    PipelineState decal = less;
    decal.depthWrite = false;
    DrawCall proto;
    const DepthBias bias = DepthBias::fromXboxZBias(16.0f);
    proto.depthBias = bias.constant;
    proto.depthBiasSlope = bias.slope;
    PipelineState biased = decal;
    biased.depthBias = true;
    const auto d1 = rect(95, 125, 40, 38, argb(255, 0, 255), 0.5f);
    c.drawVerts(std::span<const TV>(d1), kFvfT, biased, col, {}, {}, {}, &proto);
    const auto d2 = rect(145, 125, 40, 38, argb(255, 0, 255), 0.5f);
    c.drawVerts(std::span<const TV>(d2), kFvfT, decal, col, {}, {}, {}, &proto);
    c.probe(115, 144, {255, 0, 255}, "ZBIAS 16 decal visible");
    c.probe(165, 144, {80, 80, 80}, "unbiased coplanar decal hidden");
    // Viewport depth range: the quad at z 0.5 lands at 0.75 in 0.5..1.
    Viewport vp{200, 120, 100, 48, 0.5f, 1.0f};
    c.dev().setViewport(vp);
    c.draw(rect(200, 120, 100, 48, argb(0, 255, 255), 0.5f), base, col); // writes 0.75
    c.dev().setViewport({0, 0, kW, kH, 0, 1});
    c.draw(rect(200, 120, 50, 48, argb(255, 0, 0), 0.7f), less, col); // 0.7 < 0.75: visible
    c.draw(rect(250, 120, 50, 48, argb(255, 0, 0), 0.8f), less, col); // hidden
    c.probe(225, 144, {255, 0, 0}, "depth range: nearer quad");
    c.probe(275, 144, {0, 255, 255}, "depth range: farther quad hidden");
    c.dev().endScene();
}

// --- Case: stencil -----------------------------------------------------------------------

void caseStencil(Ctx& c) {
    Device& dev = c.dev();
    const ShaderHandle col = c.shader(Frag::Color);
    const Rgb floorColor{200, 180, 120};
    c.scene({0, 0, 0});
    PipelineState floor = flat();
    floor.depthTest = true;
    floor.depthWrite = true;
    floor.depthCompare = CompareOp::LessEqual;
    c.draw(rect(0, 0, kW, 176, argb(floorColor.r, floorColor.g, floorColor.b), 0.5f), floor, col);

    // Shadow volumes as MA 0x0004f1e0 draws them: colour and depth writes
    // off, ZFUNC GREATER, STENCILFUNC ALWAYS, ref 1; the first pass culls CW
    // (back faces) with INCR, the second culls CCW (front faces) with DECR.
    PipelineState vol = flat();
    vol.colorWriteMask = 0;
    vol.depthTest = true;
    vol.depthWrite = false;
    vol.depthCompare = CompareOp::Greater;
    vol.stencil.enable = true;
    vol.stencil.reference = 1;
    vol.stencil.front.compare = CompareOp::Always;
    // Volumes per column: the floor (0.5) inside, in front of, behind.
    const float fronts[3] = {0.3f, 0.6f, 0.2f}, backs[3] = {0.7f, 0.8f, 0.4f};
    const bool shadowed[3] = {true, false, false};
    for (int row = 0; row < 2; ++row) {
        const float y = 8.0f + static_cast<float>(row) * 84.0f;
        for (int k = 0; k < 3; ++k) {
            const float x = 16.0f + static_cast<float>(k) * 100.0f;
            const auto front = rect(x, y, 80, 76, 0, fronts[k]);
            const auto back = rectCcw(x, y, 80, 76, 0, backs[k]);
            if (row == 0) {
                PipelineState p1 = vol;
                d3dCull(p1, D3DCull::CW);
                p1.stencil.front.pass = StencilOp::IncrementWrap;
                c.draw(back, p1, col);
                c.draw(front, p1, col);
                PipelineState p2 = vol;
                d3dCull(p2, D3DCull::CCW);
                p2.stencil.front.pass = StencilOp::DecrementWrap;
                c.draw(back, p2, col);
                c.draw(front, p2, col);
            } else {
                // The same in one two-sided pass.
                PipelineState ts = vol;
                d3dCull(ts, D3DCull::None);
                ts.stencil.twoSided = true;
                ts.stencil.front.pass = StencilOp::DecrementWrap;
                ts.stencil.back = ts.stencil.front;
                ts.stencil.back.pass = StencilOp::IncrementWrap;
                c.draw(back, ts, col);
                c.draw(front, ts, col);
            }
        }
    }
    // A stencil-only clear over the second row's first volume: no shadow
    // there, and the colour is untouched.
    dev.setViewport({16, 92, 80, 76, 0, 1});
    ClearValues sc;
    sc.clearColor = false;
    sc.clearDepth = false;
    sc.color = {1, 0, 0, 1};
    sc.stencil = 0;
    dev.clear(sc);
    dev.setViewport({0, 0, kW, kH, 0, 1});
    // The darkening rectangle where the stencil is not 0.
    PipelineState dark = flat();
    dark.stencil.enable = true;
    dark.stencil.reference = 0;
    dark.stencil.front.compare = CompareOp::NotEqual;
    dark.blend = BlendState::d3d(BlendFactor::SrcAlpha, BlendFactor::InvSrcAlpha);
    c.draw(rect(0, 0, kW, 176, argb(0, 0, 0, 128)), dark, col);
    const Rgb shade{to8(floorColor.r / 255.0f * (127.0f / 255.0f)),
                    to8(floorColor.g / 255.0f * (127.0f / 255.0f)),
                    to8(floorColor.b / 255.0f * (127.0f / 255.0f))};
    for (int row = 0; row < 2; ++row)
        for (int k = 0; k < 3; ++k) {
            const bool s = shadowed[k] && !(row == 1 && k == 0);
            c.probe(56 + k * 100, 46 + row * 84, s ? shade : floorColor,
                    std::format("shadow volume row {} column {}", row, k), 4);
        }

    // The stencil operations, read back by EQUAL tests: green where the
    // stencil holds the expected value, red elsewhere.
    struct OpCase {
        std::uint8_t initial;
        StencilOp op;
        std::uint8_t reference, writeMask, readMask;
        CompareOp compare;
        std::uint8_t expected;
        bool depthFail;
    };
    const OpCase ops[] = {
        {5, StencilOp::Keep, 0, 0xFF, 0xFF, CompareOp::Always, 5, false},
        {5, StencilOp::Zero, 0, 0xFF, 0xFF, CompareOp::Always, 0, false},
        {5, StencilOp::Replace, 9, 0xFF, 0xFF, CompareOp::Always, 9, false},
        {255, StencilOp::IncrementClamp, 0, 0xFF, 0xFF, CompareOp::Always, 255, false},
        {0, StencilOp::DecrementClamp, 0, 0xFF, 0xFF, CompareOp::Always, 0, false},
        {0x0F, StencilOp::Invert, 0, 0xFF, 0xFF, CompareOp::Always, 0xF0, false},
        {255, StencilOp::IncrementWrap, 0, 0xFF, 0xFF, CompareOp::Always, 0, false},
        {0, StencilOp::DecrementWrap, 0, 0xFF, 0xFF, CompareOp::Always, 255, false},
        {0, StencilOp::Replace, 0xFF, 0x0F, 0xFF, CompareOp::Always, 0x0F, false},   // write mask
        {0x3F, StencilOp::Replace, 0x0F, 0xFF, 0x0F, CompareOp::Equal, 0x0F, false}, // read mask passes
        {3, StencilOp::Replace, 7, 0xFF, 0xFF, CompareOp::Never, 7, false},          // fail op
        {3, StencilOp::Replace, 11, 0xFF, 0xFF, CompareOp::Always, 11, true},        // depth-fail op
    };
    for (std::size_t n = 0; n < std::size(ops); ++n) {
        const OpCase& o = ops[n];
        const float x = 4.0f + static_cast<float>(n) * 26.0f, y = 184.0f;
        // Set the initial value.
        PipelineState set = flat();
        set.colorWriteMask = 0;
        set.stencil.enable = true;
        set.stencil.reference = o.initial;
        set.stencil.front.pass = StencilOp::Replace;
        c.draw(rect(x, y, 22, 48, 0, 0.5f), set, col);
        // The operation under test.
        PipelineState op = flat();
        op.colorWriteMask = 0;
        op.stencil.enable = true;
        op.stencil.reference = o.reference;
        op.stencil.writeMask = o.writeMask;
        op.stencil.readMask = o.readMask;
        op.stencil.front.compare = o.compare;
        if (o.compare == CompareOp::Never)
            op.stencil.front.fail = o.op;
        else if (o.depthFail)
            op.stencil.front.depthFail = o.op;
        else
            op.stencil.front.pass = o.op;
        if (o.depthFail) {
            op.depthTest = true;
            op.depthCompare = CompareOp::Never;
        }
        c.draw(rect(x, y, 22, 48, 0, 0.5f), op, col);
        // Read back.
        PipelineState eq = flat();
        eq.stencil.enable = true;
        eq.stencil.reference = o.expected;
        eq.stencil.front.compare = CompareOp::Equal;
        c.draw(rect(x, y, 22, 48, argb(0, 255, 0)), eq, col);
        eq.stencil.front.compare = CompareOp::NotEqual;
        c.draw(rect(x, y, 22, 48, argb(255, 0, 0)), eq, col);
        c.probe(static_cast<int>(x) + 11, static_cast<int>(y) + 24, {0, 255, 0},
                std::format("stencil op case {}", n));
    }
    dev.endScene();
}

// --- Case: blending ------------------------------------------------------------------------

void caseBlend(Ctx& c) {
    const ShaderHandle col = c.shader(Frag::Color);
    const Rgb bgc{64, 128, 192};
    c.scene(bgc);
    const int sa = 153; // source alpha 0.6
    const Rgb src{204, 77, 51};
    const Vec4 constant{0.25f, 0.5f, 0.75f, 0.4f};
    const float s[4] = {src.r / 255.0f, src.g / 255.0f, src.b / 255.0f, sa / 255.0f};
    const float d[4] = {bgc.r / 255.0f, bgc.g / 255.0f, bgc.b / 255.0f, 1.0f}; // X8: destination alpha 1
    const float k[4] = {constant.x, constant.y, constant.z, constant.w};
    auto factor = [&](BlendFactor f, int ch) -> float {
        switch (f) {
        case BlendFactor::Zero:
            return 0;
        case BlendFactor::One:
            return 1;
        case BlendFactor::SrcColor:
            return s[ch];
        case BlendFactor::InvSrcColor:
            return 1 - s[ch];
        case BlendFactor::SrcAlpha:
            return s[3];
        case BlendFactor::InvSrcAlpha:
            return 1 - s[3];
        case BlendFactor::DestAlpha:
            return d[3];
        case BlendFactor::InvDestAlpha:
            return 1 - d[3];
        case BlendFactor::DestColor:
            return d[ch];
        case BlendFactor::InvDestColor:
            return 1 - d[ch];
        case BlendFactor::SrcAlphaSat:
            return ch == 3 ? 1.0f : std::min(s[3], 1 - d[3]);
        case BlendFactor::ConstantColor:
            return k[ch];
        case BlendFactor::InvConstantColor:
            return 1 - k[ch];
        case BlendFactor::ConstantAlpha:
            return k[3];
        case BlendFactor::InvConstantAlpha:
            return 1 - k[3];
        }
        return 0;
    };
    struct Test {
        BlendState state;
        std::uint8_t mask = ColorWrite::All;
    };
    std::vector<Test> tests;
    for (int f = 0; f < 15; ++f)
        tests.push_back({BlendState::d3d(static_cast<BlendFactor>(f), BlendFactor::Zero)});
    for (int f = 0; f < 15; ++f)
        tests.push_back({BlendState::d3d(BlendFactor::Zero, static_cast<BlendFactor>(f))});
    for (int op = 0; op < 5; ++op)
        tests.push_back(
            {BlendState::d3d(BlendFactor::SrcAlpha, BlendFactor::InvSrcColor, static_cast<BlendOp>(op))});
    for (std::uint8_t m : {ColorWrite::R, ColorWrite::G, ColorWrite::B,
                           static_cast<std::uint8_t>(ColorWrite::R | ColorWrite::B)})
        tests.push_back({BlendState{}, m});
    DrawCall proto;
    proto.blendConstant = constant;
    for (std::size_t n = 0; n < tests.size(); ++n) {
        const Test& t = tests[n];
        const float x = 6.0f + static_cast<float>(n % 10) * 31.0f,
                    y = 6.0f + static_cast<float>(n / 10) * 31.0f;
        PipelineState st = flat();
        st.blend = t.state;
        st.colorWriteMask = t.mask;
        const auto q = rect(x, y, 27, 27, argb(src.r, src.g, src.b, sa));
        c.drawVerts(std::span<const TV>(q), kFvfT, st, col, {}, {}, {}, &proto);
        int out[3];
        for (int ch = 0; ch < 3; ++ch) {
            float v = s[ch];
            if (t.state.enable) {
                const float a = s[ch] * factor(t.state.srcColor, ch),
                            b = d[ch] * factor(t.state.dstColor, ch);
                switch (t.state.colorOp) {
                case BlendOp::Add:
                    v = a + b;
                    break;
                case BlendOp::Subtract:
                    v = a - b;
                    break;
                case BlendOp::RevSubtract:
                    v = b - a;
                    break;
                case BlendOp::Min:
                    v = std::min(s[ch], d[ch]);
                    break;
                case BlendOp::Max:
                    v = std::max(s[ch], d[ch]);
                    break;
                }
            }
            const std::uint8_t bit = static_cast<std::uint8_t>(1u << ch);
            out[ch] = (t.mask & bit) ? to8(v) : to8(d[ch]);
        }
        c.probe(static_cast<int>(x) + 13, static_cast<int>(y) + 13, {out[0], out[1], out[2]},
                std::format("blend test {}", n), 3);
    }
    c.dev().endScene();
}

// --- Case: alpha test -----------------------------------------------------------------------

void caseAlphaTest(Ctx& c) {
    const ShaderHandle col = c.shader(Frag::Color);
    c.scene({0, 0, 0});
    for (int n = 0; n < 8; ++n) {
        const float y = 8.0f + static_cast<float>(n) * 28.0f;
        // Alpha 0 at x = 32 to 255 at x = 288.
        const std::array<TV, 4> q = {{{32, y, 0.5f, 1, argb(255, 255, 255, 0), 0, 0},
                                      {288, y, 0.5f, 1, argb(255, 255, 255, 255), 0, 0},
                                      {32, y + 24, 0.5f, 1, argb(255, 255, 255, 0), 0, 0},
                                      {288, y + 24, 0.5f, 1, argb(255, 255, 255, 255), 0, 0}}};
        FixedState fs;
        fs.alphaTest.enable = true;
        fs.alphaTest.compare = static_cast<CompareOp>(n);
        fs.alphaTest.reference = 128;
        c.draw(q, flat(), col, {}, fs);
        for (int px : {40, 280}) {
            const int alpha = px - 32; // about (x - 32) / 256 * 255
            bool pass = false;
            switch (fs.alphaTest.compare) {
            case CompareOp::Never:
                pass = false;
                break;
            case CompareOp::Less:
                pass = alpha < 128;
                break;
            case CompareOp::Equal:
                pass = alpha == 128;
                break;
            case CompareOp::LessEqual:
                pass = alpha <= 128;
                break;
            case CompareOp::Greater:
                pass = alpha > 128;
                break;
            case CompareOp::NotEqual:
                pass = alpha != 128;
                break;
            case CompareOp::GreaterEqual:
                pass = alpha >= 128;
                break;
            case CompareOp::Always:
                pass = true;
                break;
            }
            c.probe(px, static_cast<int>(y) + 12, pass ? Rgb{255, 255, 255} : Rgb{0, 0, 0},
                    std::format("alpha func {} at x {}", n, px));
        }
    }
    c.dev().endScene();
}

// --- Case: fog -------------------------------------------------------------------------------

void caseFog(Ctx& c) {
    Device& dev = c.dev();
    const ShaderHandle col = c.shader(Frag::Color);
    c.scene({0, 0, 0});
    FrameConstants fc;
    fc.view = Mat44::lookAtLH({0, 2, 0}, {0, 2, 10}, {0, 1, 0});
    fc.proj = Mat44::perspectiveFovLH(1.0f, static_cast<float>(kWidth) / kHeight, 1.0f, 200.0f);
    dev.setFrameConstants(fc);
    const Rgb fogColor{180, 200, 255};
    const FogMode modes[3] = {FogMode::Linear, FogMode::Exp, FogMode::Exp2};
    for (int m = 0; m < 3; ++m) {
        dev.setViewport({static_cast<float>(m) * 106.0f, 0, 106, kH, 0, 1});
        struct V {
            float x, y, z;
            std::uint32_t c;
        };
        const std::array<V, 4> floor = {{{-10, 0, 1.5f, argb(60, 160, 60)},
                                         {10, 0, 1.5f, argb(60, 160, 60)},
                                         {-10, 0, 150, argb(60, 160, 60)},
                                         {10, 0, 150, argb(60, 160, 60)}}};
        FixedState fs;
        fs.fog.mode = modes[m];
        fs.fog.color = {fogColor.r / 255.0f, fogColor.g / 255.0f, fogColor.b / 255.0f};
        fs.fog.start = 10.0f;
        fs.fog.end = 40.0f;
        fs.fog.density = 0.05f;
        PipelineState st = flat();
        c.drawVerts(std::span<const V>(floor), Fvf::XYZ | Fvf::Diffuse, st, col, {}, fs);
    }
    dev.setViewport({0, 0, kW, kH, 0, 1});
    // Linear: the bottom row is nearer than the fog start; just under the
    // horizon the floor is past the fog end.
    c.probe(53, 236, {60, 160, 60}, "linear fog: near floor unfogged");
    c.probe(53, 125, fogColor, "linear fog: far floor fully fogged", 6);
    c.probe(212 + 53, 125, fogColor, "exp2 fog: far floor", 10);
    dev.endScene();
}

// --- Case: culling and fill modes -------------------------------------------------------------

void caseRaster(Ctx& c) {
    Device& dev = c.dev();
    const ShaderHandle col = c.shader(Frag::Color);
    c.scene({0, 0, 0});
    const D3DCull culls[3] = {D3DCull::None, D3DCull::CW, D3DCull::CCW};
    for (int row = 0; row < 4; ++row) {
        const float y = 8.0f + static_cast<float>(row) * 44.0f;
        const D3DCull cull = row == 3 ? D3DCull::CCW : culls[row];
        PipelineState st = flat(Topology::TriangleList);
        d3dCull(st, cull);
        dev.setFrontFaceFlipped(row == 3); // CCW culling of a mirrored view
        const std::array<TV, 3> cw = {{{20, y, 0.5f, 1, argb(255, 0, 0), 0, 0},
                                       {80, y, 0.5f, 1, argb(255, 0, 0), 0, 0},
                                       {20, y + 40, 0.5f, 1, argb(255, 0, 0), 0, 0}}};
        const std::array<TV, 3> ccw = {{{100, y, 0.5f, 1, argb(0, 255, 0), 0, 0},
                                        {100, y + 40, 0.5f, 1, argb(0, 255, 0), 0, 0},
                                        {160, y, 0.5f, 1, argb(0, 255, 0), 0, 0}}};
        c.draw(cw, st, col);
        c.draw(ccw, st, col);
        const bool flipped = row == 3;
        const bool cwVisible = cull == D3DCull::None || (cull == D3DCull::CCW) != flipped;
        const bool ccwVisible = cull == D3DCull::None || (cull == D3DCull::CW) != flipped;
        c.probe(35, static_cast<int>(y) + 10, cwVisible ? Rgb{255, 0, 0} : Rgb{0, 0, 0},
                std::format("cull row {}: clockwise triangle", row));
        c.probe(115, static_cast<int>(y) + 10, ccwVisible ? Rgb{0, 255, 0} : Rgb{0, 0, 0},
                std::format("cull row {}: counter-clockwise triangle", row));
    }
    dev.setFrontFaceFlipped(false);
    if (dev.info().fillModes) {
        PipelineState wire = flat(Topology::TriangleList);
        wire.fill = FillMode::Wireframe;
        const std::array<TV, 3> t1 = {{{190, 20, 0.5f, 1, argb(255, 255, 0), 0, 0},
                                       {300, 30, 0.5f, 1, argb(255, 255, 0), 0, 0},
                                       {200, 100, 0.5f, 1, argb(255, 255, 0), 0, 0}}};
        c.draw(t1, wire, col);
        c.probe(240, 50, {0, 0, 0}, "wireframe interior empty");
        PipelineState pts = flat(Topology::TriangleList);
        pts.fill = FillMode::Point;
        const std::array<TV, 3> t2 = {{{190.5f, 140.5f, 0.5f, 1, argb(0, 255, 255), 0, 0},
                                       {300.5f, 150.5f, 0.5f, 1, argb(0, 255, 255), 0, 0},
                                       {200.5f, 220.5f, 0.5f, 1, argb(0, 255, 255), 0, 0}}};
        c.draw(t2, pts, col);
        c.probe(190, 140, {0, 255, 255}, "point fill vertex");
        c.probe(240, 170, {0, 0, 0}, "point fill interior empty");
    }
    // The scissor rectangle.
    const Rect scissor{250, 190, 20, 20};
    dev.setScissor(&scissor);
    c.draw(rect(240, 180, 60, 50, argb(255, 0, 255)), flat(), col);
    dev.setScissor(nullptr);
    c.probe(260, 200, {255, 0, 255}, "inside the scissor");
    c.probe(245, 185, {0, 0, 0}, "outside the scissor");
    dev.endScene();
}

// --- Case: points and sprites ------------------------------------------------------------------

void casePoints(Ctx& c) {
    Device& dev = c.dev();
    const ShaderHandle col = c.shader(Frag::Color);
    const ShaderHandle tex = c.shader(Frag::Tex);
    // 2x2: red, green / blue, white.
    const std::uint8_t px[16] = {0, 0, 255, 255, 0, 255, 0, 255, 255, 0, 0, 255, 255, 255, 255, 255};
    TextureDesc td;
    td.width = td.height = 2;
    td.format = TextureFormat::A8R8G8B8;
    td.debugName = "quadrants";
    const TextureData level{px, 0};
    const TextureHandle quad = c.texture(td, std::span(&level, 1));
    c.scene({0, 0, 0});
    struct PV {
        float x, y, z, rhw, size;
        std::uint32_t c;
    };
    const std::uint32_t fvf = Fvf::XYZRHW | Fvf::PSize | Fvf::Diffuse;
    // Sizes from the vertices (D3DFVF_PSIZE), in target pixels.
    const std::array<PV, 4> sized = {{{20.5f, 20.5f, 0.5f, 1, 1, argb(255, 255, 255)},
                                      {50, 20, 0.5f, 1, 4, argb(255, 255, 255)},
                                      {90, 20, 0.5f, 1, 10, argb(255, 255, 255)},
                                      {140, 20, 0.5f, 1, 24, argb(255, 255, 255)}}};
    c.drawVerts(std::span<const PV>(sized), fvf, flat(Topology::PointList), col);
    c.probe(140, 20, {255, 255, 255}, "point size 24 centre");
    c.probe(140 + 10, 20 + 10, {255, 255, 255}, "point size 24 inside");
    c.probe(140 + 14, 20, {0, 0, 0}, "point size 24 outside");
    c.probe(90 + 6, 20, {0, 0, 0}, "point size 10 outside");
    // D3DRS_POINTSIZE when the vertices have none, in a 640x480 rhw space:
    // 20 there is 10 target pixels.
    struct V {
        float x, y, z, rhw;
        std::uint32_t c;
    };
    FixedState half;
    half.rhwViewport = {0, 0, 640, 480, 0, 1};
    half.point.size = 20;
    half.point.maxSize = 64;
    const std::array<V, 1> one = {{{400, 120, 0.5f, 1, argb(255, 255, 0)}}};
    c.drawVerts(std::span<const V>(one), Fvf::XYZRHW | Fvf::Diffuse, flat(Topology::PointList), col, {},
                half);
    c.probe(200 + 4, 60 + 4, {255, 255, 0}, "640x480 point inside");
    c.probe(200 + 7, 60, {0, 0, 0}, "640x480 point outside");
    // Point sprites: texture coordinates across the point, (0,0) top-left.
    FixedState sprite;
    sprite.point.spriteEnable = true;
    sprite.point.size = 32;
    sprite.point.maxSize = 64;
    const std::array<V, 1> s1 = {{{60, 120, 0.5f, 1, argb(255, 255, 255)}}};
    c.drawVerts(std::span<const V>(s1), Fvf::XYZRHW | Fvf::Diffuse, flat(Topology::PointList), tex,
                stage0(quad), sprite);
    c.probe(60 - 8, 120 - 8, {255, 0, 0}, "sprite top-left");
    c.probe(60 + 8, 120 - 8, {0, 255, 0}, "sprite top-right");
    c.probe(60 - 8, 120 + 8, {0, 0, 255}, "sprite bottom-left");
    c.probe(60 + 8, 120 + 8, {255, 255, 255}, "sprite bottom-right");
    // Fixed-function scaled points in perspective (compared only), and a
    // sprite into a render target (sprite origin on an offscreen target).
    FrameConstants fc;
    fc.view = Mat44::lookAtLH({0, 0, -5}, {0, 0, 0}, {0, 1, 0});
    fc.proj = Mat44::perspectiveFovLH(1.0f, static_cast<float>(kWidth) / kHeight, 1.0f, 100.0f);
    dev.setFrameConstants(fc);
    FixedState scaled;
    scaled.point.scaleEnable = true;
    scaled.point.size = 0.2f;
    scaled.point.scaleA = 0;
    scaled.point.scaleB = 0;
    scaled.point.scaleC = 1;
    scaled.point.maxSize = 64;
    struct W {
        float x, y, z;
        std::uint32_t c;
    };
    const std::array<W, 3> world = {
        {{-1, -1, 0, argb(255, 128, 0)}, {0, -1, 5, argb(255, 128, 0)}, {1, -1, 20, argb(255, 128, 0)}}};
    c.drawVerts(std::span<const W>(world), Fvf::XYZ | Fvf::Diffuse, flat(Topology::PointList), col, {},
                scaled);
    dev.endScene();
}

// --- Case: primitive types and indices -------------------------------------------------------------

void casePrimitives(Ctx& c) {
    Device& dev = c.dev();
    const ShaderHandle col = c.shader(Frag::Color);
    c.scene({0, 0, 0});
    const std::uint32_t white = argb(255, 255, 255);
    auto v = [&](float x, float y) { return TV{x, y, 0.5f, 1, white, 0, 0}; };
    // Triangle list, strip, fan.
    const std::array<TV, 6> list = {{v(8, 8), v(68, 8), v(8, 68), v(68, 8), v(68, 68), v(8, 68)}};
    c.draw(list, flat(Topology::TriangleList), col);
    c.probe(38, 38, {255, 255, 255}, "triangle list");
    const std::array<TV, 4> strip = {{v(80, 8), v(140, 8), v(80, 68), v(140, 68)}};
    c.draw(strip, flat(Topology::TriangleStrip), col);
    c.probe(110, 38, {255, 255, 255}, "triangle strip");
    const std::array<TV, 5> fan = {{v(182, 38), v(152, 8), v(212, 8), v(212, 68), v(152, 68)}};
    c.draw(fan, flat(Topology::TriangleFan), col);
    c.probe(170, 38, {0, 0, 0}, "triangle fan open side");
    c.probe(200, 38, {255, 255, 255}, "triangle fan");
    // Lines and points (positions at pixel centres).
    const std::array<TV, 4> lines = {{v(8.5f, 80.5f), v(68.5f, 80.5f), v(8.5f, 90.5f), v(68.5f, 90.5f)}};
    c.draw(lines, flat(Topology::LineList), col);
    c.probe(38, 80, {255, 255, 255}, "line list");
    c.probe(38, 85, {0, 0, 0}, "line list gap");
    const std::array<TV, 3> lstrip = {{v(80.5f, 80.5f), v(140.5f, 80.5f), v(140.5f, 120.5f)}};
    c.draw(lstrip, flat(Topology::LineStrip), col);
    c.probe(110, 80, {255, 255, 255}, "line strip first segment");
    c.probe(140, 100, {255, 255, 255}, "line strip second segment");
    // Quad lists: non-indexed and indexed (16 and 32-bit).
    const std::array<TV, 8> quads = {
        {v(8, 130), v(48, 130), v(48, 170), v(8, 170), v(56, 130), v(96, 130), v(96, 170), v(56, 170)}};
    c.draw(quads, flat(Topology::QuadList), col);
    c.probe(28, 150, {255, 255, 255}, "quad list quad 0");
    c.probe(76, 150, {255, 255, 255}, "quad list quad 1");
    const std::array<TV, 4> corners = {{v(110, 130), v(150, 130), v(150, 170), v(110, 170)}};
    const std::uint16_t idx16[4] = {0, 1, 2, 3};
    c.drawVerts(std::span<const TV>(corners), kFvfT, flat(Topology::QuadList), col, {}, {},
                std::span<const std::uint16_t>(idx16));
    c.probe(130, 150, {255, 255, 255}, "indexed quad list");
    // 32-bit indices with a base vertex and a first index.
    const std::array<TV, 6> six = {{v(0, 0), v(0, 0), v(160, 130), v(200, 130), v(160, 170), v(200, 170)}};
    const std::uint32_t idx32[7] = {99, 0, 1, 2, 1, 3, 2};
    DrawCall dc;
    dc.state = flat(Topology::TriangleList);
    dc.shader = col;
    dc.layout = *VertexLayout::fromFvf(kFvfT);
    dc.vertices = dev.uploadTransient(BufferKind::Vertex, std::span<const TV>(six));
    dc.indices = dev.uploadTransient(BufferKind::Index, std::span<const std::uint32_t>(idx32));
    dc.indexType = IndexType::U32;
    dc.first = 1;
    dc.count = 6;
    dc.baseVertex = 2;
    dev.draw(dc);
    c.probe(180, 150, {255, 255, 255}, "32-bit indices, base vertex");
    // A persistent index buffer drawn as a quad list from an offset.
    const std::uint16_t idxQ[6] = {7, 7, 0, 1, 2, 3};
    const BufferHandle ib = c.buffer(BufferKind::Index, std::as_bytes(std::span<const std::uint16_t>(idxQ)));
    const std::array<TV, 4> q2 = {{v(210, 130), v(250, 130), v(250, 170), v(210, 170)}};
    DrawCall dq;
    dq.state = flat(Topology::QuadList);
    dq.shader = col;
    dq.layout = *VertexLayout::fromFvf(kFvfT);
    dq.vertices = dev.uploadTransient(BufferKind::Vertex, std::span<const TV>(q2));
    dq.indices = {ib, 0};
    dq.first = 2;
    dq.count = 4;
    dev.draw(dq);
    c.probe(230, 150, {255, 255, 255}, "indexed quad list from a persistent buffer");
    dev.endScene();
}

// --- Case: vertex layouts -------------------------------------------------------------------------

void caseLayouts(Ctx& c) {
    Device& dev = c.dev();
    c.scene({0, 0, 0});
    const ShaderHandle col = c.shader(Frag::Color);
    // XYZRHW | DIFFUSE.
    struct A {
        float x, y, z, rhw;
        std::uint32_t c;
    };
    const std::uint32_t red = argb(255, 0, 0);
    std::array<A, 4> a = {
        {{8, 8, 0.5f, 1, red}, {48, 8, 0.5f, 1, red}, {8, 48, 0.5f, 1, red}, {48, 48, 0.5f, 1, red}}};
    c.drawVerts(std::span<const A>(a), Fvf::XYZRHW | Fvf::Diffuse, flat(), col);
    c.probe(28, 28, {255, 0, 0}, "XYZRHW|DIFFUSE");
    // No diffuse: white.
    struct B {
        float x, y, z, rhw, u, v;
    };
    std::array<B, 4> b = {
        {{56, 8, 0.5f, 1, 0, 0}, {96, 8, 0.5f, 1, 0, 0}, {56, 48, 0.5f, 1, 0, 0}, {96, 48, 0.5f, 1, 0, 0}}};
    c.drawVerts(std::span<const B>(b), Fvf::XYZRHW | Fvf::texCount(1), flat(), col);
    c.probe(76, 28, {255, 255, 255}, "missing diffuse reads white");
    // Specular.
    struct C {
        float x, y, z, rhw;
        std::uint32_t diffuse, specular;
    };
    const std::uint32_t d1 = argb(100, 0, 50), s1 = argb(0, 120, 60);
    std::array<C, 4> cc = {{{104, 8, 0.5f, 1, d1, s1},
                            {144, 8, 0.5f, 1, d1, s1},
                            {104, 48, 0.5f, 1, d1, s1},
                            {144, 48, 0.5f, 1, d1, s1}}};
    c.drawVerts(std::span<const C>(cc), Fvf::XYZRHW | Fvf::Diffuse | Fvf::Specular, flat(),
                c.shader(Frag::Specular));
    c.probe(124, 28, {100, 120, 110}, "diffuse + specular");
    // Two coordinate sets: 3 and 1 components.
    struct D {
        float x, y, z, rhw;
        float t0[3];
        float t1;
    };
    std::array<D, 4> dd{};
    const float dpos[4][2] = {{152, 8}, {192, 8}, {152, 48}, {192, 48}};
    for (int i = 0; i < 4; ++i)
        dd[static_cast<std::size_t>(i)] = {dpos[i][0], dpos[i][1], 0.5f, 1, {0.2f, 0.4f, 0.6f}, 0.8f};
    const std::uint32_t fvfD =
        Fvf::XYZRHW | Fvf::texCount(2) | Fvf::texCoordSize(0, 3) | Fvf::texCoordSize(1, 1);
    c.drawVerts(std::span<const D>(dd), fvfD, flat(), c.shader(Frag::Uv0));
    c.probe(172, 28, {51, 102, 153}, "TEXCOORDSIZE3 set 0");
    for (auto& v : dd)
        v.x += 48;
    c.drawVerts(std::span<const D>(dd), fvfD, flat(), c.shader(Frag::Uv1));
    c.probe(220, 28, {204, 0, 0}, "TEXCOORDSIZE1 set 1 (y, z read 0)");
    for (auto& v : dd)
        v.x += 48;
    c.drawVerts(std::span<const D>(dd), fvfD, flat(), c.shader(Frag::Uv0w));
    c.probe(268, 28, {255, 255, 255}, "missing w reads 1");
    // XYZ | NORMAL | DIFFUSE with an orthographic projection to pixels,
    // and XYZB2 (blend weights skipped by the offsets).
    FrameConstants fc;
    fc.proj = Mat44::orthoOffCenterLH(0, kWidth, kHeight, 0, 0, 1);
    dev.setFrameConstants(fc);
    struct E {
        float x, y, z, n[3];
        std::uint32_t c;
    };
    const std::uint32_t g = argb(0, 255, 0);
    std::array<E, 4> e = {{{8, 60, 0.5f, {1, 0, -1}, g},
                           {48, 60, 0.5f, {1, 0, -1}, g},
                           {8, 100, 0.5f, {1, 0, -1}, g},
                           {48, 100, 0.5f, {1, 0, -1}, g}}};
    c.drawVerts(std::span<const E>(e), Fvf::XYZ | Fvf::Normal | Fvf::Diffuse, flat(), c.shader(Frag::Normal));
    c.probe(28, 80, {255, 128, 0}, "XYZ|NORMAL normal", 2);
    struct F {
        float x, y, z, w[2];
        std::uint32_t c;
    };
    const std::uint32_t blue = argb(0, 0, 255);
    std::array<F, 4> f = {{{56, 60, 0.5f, {0.1f, 0.2f}, blue},
                           {96, 60, 0.5f, {0.1f, 0.2f}, blue},
                           {56, 100, 0.5f, {0.1f, 0.2f}, blue},
                           {96, 100, 0.5f, {0.1f, 0.2f}, blue}}};
    c.drawVerts(std::span<const F>(f), Fvf::XYZB2 | Fvf::Diffuse, flat(), col);
    c.probe(76, 80, {0, 0, 255}, "XYZB2|DIFFUSE");
    // A hand-made layout with RGBA byte colours (UByte4N).
    VertexLayout custom;
    custom.add(VertexSemantic::Position, VertexAttribFormat::Float4)
        .add(VertexSemantic::Diffuse, VertexAttribFormat::UByte4N);
    custom.pretransformed = true;
    std::array<A, 4> u = {{{104, 60, 0.5f, 1, packColor(10, 200, 90)},
                           {144, 60, 0.5f, 1, packColor(10, 200, 90)},
                           {104, 100, 0.5f, 1, packColor(10, 200, 90)},
                           {144, 100, 0.5f, 1, packColor(10, 200, 90)}}};
    DrawCall dc;
    dc.state = flat();
    dc.shader = col;
    dc.layout = custom;
    dc.vertices = dev.uploadTransient(BufferKind::Vertex, std::span<const A>(u));
    dc.count = 4;
    dev.draw(dc);
    c.probe(124, 80, {10, 200, 90}, "UByte4N colours");
    // User constants (USER_BLOCK).
    const ShaderHandle user = c.shader(Frag::User, TextureKind::Tex2D, "USER_BLOCK { vec4 tint[2]; } u;\n");
    const float tint[8] = {0.1f, 0.0f, 0.2f, 0.0f, 0.5f, 1.0f, 0.25f, 1.0f};
    std::array<A, 4> w = {{{152, 60, 0.5f, 1, argb(200, 100, 200)},
                           {192, 60, 0.5f, 1, argb(200, 100, 200)},
                           {152, 100, 0.5f, 1, argb(200, 100, 200)},
                           {192, 100, 0.5f, 1, argb(200, 100, 200)}}};
    DrawCall du;
    du.state = flat();
    du.shader = user;
    du.layout = *VertexLayout::fromFvf(Fvf::XYZRHW | Fvf::Diffuse);
    du.vertices = dev.uploadTransient(BufferKind::Vertex, std::span<const A>(w));
    du.count = 4;
    du.userConstants = std::as_bytes(std::span(tint));
    dev.draw(du);
    c.probe(172, 80, {to8(200 / 255.0f * 0.5f + 0.1f), to8(100 / 255.0f), to8(200 / 255.0f * 0.25f + 0.2f)},
            "user constants", 3);
    // The Xbox's screen-space offset moves XYZRHW vertices.
    FixedState shifted;
    shifted.screenOffset = {10, 5};
    std::array<A, 4> s = {{{200, 60, 0.5f, 1, red},
                           {240, 60, 0.5f, 1, red},
                           {200, 100, 0.5f, 1, red},
                           {240, 100, 0.5f, 1, red}}};
    c.drawVerts(std::span<const A>(s), Fvf::XYZRHW | Fvf::Diffuse, flat(), col, {}, shifted);
    c.probe(205, 62, {0, 0, 0}, "screen offset: left edge moved");
    c.probe(245, 102, {255, 0, 0}, "screen offset: right edge moved");
    dev.endScene();
}

// --- Case: the built-in shaders and the overlay ----------------------------------------------

void caseBuiltin(Ctx& c) {
    Device& dev = c.dev();
    Image checker;
    checker.width = checker.height = 16;
    checker.pixels.resize(16 * 16 * 4);
    for (std::uint32_t y = 0; y < 16; ++y)
        for (std::uint32_t x = 0; x < 16; ++x) {
            std::uint8_t* p = &checker.pixels[(y * 16 + x) * 4];
            const bool odd = ((x / 4) + (y / 4)) & 1;
            p[0] = odd ? 230 : 40;
            p[1] = odd ? 180 : 90;
            p[2] = odd ? 40 : 200;
            p[3] = (x / 4) == 1 && (y / 4) == 1 ? 0 : 255;
        }
    const auto chain = buildMipChain(checker);
    std::vector<TextureData> mips;
    for (const auto& m : chain)
        mips.push_back({m.pixels.data(), 0});
    TextureDesc td;
    td.width = td.height = 16;
    td.mipLevels = static_cast<std::uint32_t>(chain.size());
    td.debugName = "builtin checker";
    const TextureHandle tex = c.texture(td, mips);
    c.scene({30, 40, 50});
    FrameConstants fc;
    const Vec3 eye{0, 1.5f, -4};
    fc.view = Mat44::lookAtLH(eye, {0, 0, 0}, {0, 1, 0});
    fc.proj = Mat44::perspectiveFovLH(1.0f, static_cast<float>(kWidth) / kHeight, 0.5f, 100.0f);
    fc.cameraPosition = eye;
    fc.fogMode = FogMode::Linear;
    fc.fogColor = {0.5f, 0.5f, 0.6f};
    fc.fogStart = 4;
    fc.fogEnd = 12;
    fc.ambient = {0.3f, 0.3f, 0.3f};
    fc.lights[0] = {{-0.3f, -1, 0.5f}, {0.8f, 0.8f, 0.7f}};
    dev.setFrameConstants(fc);
    std::vector<Vertex3D> v;
    const float corners[4][2] = {{-2, 2}, {2, 2}, {2, -2}, {-2, -2}};
    for (const auto& k : corners) {
        Vertex3D x{};
        x.position[0] = k[0];
        x.position[2] = k[1];
        x.normal[1] = 1;
        x.color = 0xFFFFFFFFu;
        x.uv0[0] = (k[0] + 2) / 4;
        x.uv0[1] = (2 - k[1]) / 4;
        v.push_back(x);
    }
    const std::uint16_t idx[6] = {0, 1, 2, 0, 2, 3};
    DrawCall dc;
    dc.state.frontFace = FrontFace::Clockwise;
    dc.vertices = dev.uploadTransient(BufferKind::Vertex, std::span<const Vertex3D>(v));
    dc.indices = dev.uploadTransient(BufferKind::Index, std::span<const std::uint16_t>(idx));
    dc.count = 6;
    dc.textures[0] = {tex, {Filter::Trilinear, AddressMode::Wrap, AddressMode::Wrap}};
    dc.constants.flags =
        DrawFlag::Texture0 | DrawFlag::VertexColor | DrawFlag::Fog | DrawFlag::Lighting | DrawFlag::AlphaTest;
    dev.draw(dc);
    dev.endScene();
    dev.beginOverlay({0, 0, 0, 1});
    Overlay2D overlay(dev);
    overlay.begin(UiScaleMode::Stretch);
    overlay.rect(0, 0, 640, 40, packColor(255, 255, 255, 128));
    overlay.image(tex, 560, 400, 64, 64, {0, 0}, {1, 1});
    overlay.end();
    c.probe(160, 5, {143, 148, 153}, "overlay over the clear colour", 3);
}

struct Case {
    const char* name;
    void (*fn)(Ctx&);
    double maxDifferent = 0.001; // fraction of pixels allowed to differ between backends
};

const Case kCases[] = {
    {"formats", caseFormats},
    {"mips", caseMips},
    {"updates", caseUpdates},
    {"cube", caseCube},
    {"rendertargets", caseRenderTargets},
    {"copy", caseCopy},
    {"depth", caseDepth},
    {"stencil", caseStencil},
    {"blend", caseBlend},
    {"alphatest", caseAlphaTest},
    {"fog", caseFog, 0.002},
    {"raster", caseRaster, 0.01},
    {"points", casePoints, 0.002},
    {"primitives", casePrimitives, 0.005},
    {"layouts", caseLayouts},
    {"builtin", caseBuiltin, 0.002},
};

struct CaseResult {
    Image image;
    std::vector<std::string> failures;
};

Rgb pixel(const Image& img, int x, int y) {
    if (x < 0 || y < 0 || x >= static_cast<int>(img.width) || y >= static_cast<int>(img.height))
        return {-1000, -1000, -1000};
    const std::uint8_t* p =
        &img.pixels[(static_cast<std::size_t>(y) * img.width + static_cast<std::size_t>(x)) * 4];
    return {p[0], p[1], p[2]};
}

// Runs every case on one backend. Returns false if the backend is unavailable.
bool runBackend(Backend backend, const ConformanceOptions& opt, std::vector<CaseResult>& results,
                std::uint32_t& apiErrors) {
    RendererConfig rc;
    rc.settings = opt.settings;
    rc.settings.backend = backend;
    rc.settings.windowMode = platform::WindowMode::Windowed;
    rc.settings.windowWidth = static_cast<int>(kWidth);
    rc.settings.windowHeight = static_cast<int>(kHeight);
    rc.settings.msaa = opt.msaa;
    rc.settings.renderScale = 1.0f;
    rc.settings.vsync = VsyncMode::Off;
    rc.settings.anisotropy = 1;
    rc.title = "OpenMA conformance";
    rc.hiddenWindow = true;
    std::string err;
    auto renderer = createRenderer(rc, &err);
    if (!renderer || renderer->device->backend() != backend) {
        std::println(stderr, "conformance: {} unavailable{}{}", backendName(backend), err.empty() ? "" : ": ",
                     err);
        return false;
    }
    Device& dev = *renderer->device;
    const DeviceInfo& info = dev.info();
    std::println("conformance: {} on {} (depth-stencil {}, BCn {}, MSAA {})", info.apiVersion,
                 info.deviceName, info.depthStencilFormat, info.nativeBlockCompression ? "native" : "CPU",
                 opt.msaa);
    for (const Case& k : kCases) {
        CaseResult r;
        if (!opt.only.empty() && opt.only != k.name) {
            results.push_back(std::move(r));
            continue;
        }
        bool done = false;
        for (int attempt = 0; attempt < 10 && !done; ++attempt) {
            if (!dev.beginFrame())
                continue;
            Ctx ctx(dev);
            k.fn(ctx);
            // Cases that did not open the overlay get the plain composite.
            dev.beginOverlay({0, 0, 0, 1});
            dev.endOverlay();
            dev.requestCapture();
            dev.endFrame();
            if (!dev.readCapture(r.image)) {
                r.failures.push_back("no capture");
            }
            for (const std::string& e : ctx.errors())
                r.failures.push_back(e);
            for (const Probe& p : ctx.probes()) {
                const Rgb got = pixel(r.image, p.x, p.y);
                const int diff = std::max({std::abs(got.r - p.expected.r), std::abs(got.g - p.expected.g),
                                           std::abs(got.b - p.expected.b)});
                if (diff > p.tolerance)
                    r.failures.push_back(std::format("{} at ({}, {}): got {} {} {}, expected {} {} {}",
                                                     p.what, p.x, p.y, got.r, got.g, got.b, p.expected.r,
                                                     p.expected.g, p.expected.b));
            }
            done = true;
            dev.waitIdle();
        }
        if (!done)
            r.failures.push_back("no frame");
        results.push_back(std::move(r));
    }
    dev.waitIdle();
    apiErrors = dev.stats().apiErrors;
    return true;
}

} // namespace

int runConformance(const ConformanceOptions& opt) {
    std::vector<Backend> backends;
    if (opt.backendGiven && opt.settings.backend != Backend::Auto)
        backends = {opt.settings.backend};
    else
        backends = {Backend::Vulkan, Backend::OpenGL};
#ifndef OPENMA_HAS_VULKAN
    std::erase(backends, Backend::Vulkan);
#endif
#ifndef OPENMA_HAS_OPENGL
    std::erase(backends, Backend::OpenGL);
#endif
    if (!opt.outDir.empty())
        std::filesystem::create_directories(str::toPath(opt.outDir));

    std::vector<std::vector<CaseResult>> all;
    std::uint32_t apiErrors = 0;
    for (Backend b : backends) {
        std::vector<CaseResult> results;
        std::uint32_t errors = 0;
        if (!runBackend(b, opt, results, errors))
            return 77;
        apiErrors += errors;
        all.push_back(std::move(results));
    }

    int failures = 0;
    for (std::size_t n = 0; n < std::size(kCases); ++n) {
        const Case& k = kCases[n];
        if (!opt.only.empty() && opt.only != k.name)
            continue;
        std::vector<std::string> problems;
        for (std::size_t b = 0; b < backends.size(); ++b) {
            const CaseResult& r = all[b][n];
            for (const std::string& f : r.failures)
                problems.push_back(std::format("{}: {}", backendName(backends[b]), f));
            if (!opt.outDir.empty() && r.image.width)
                writePng(str::toPath(opt.outDir) / std::format("{}_{}.png", k.name, backendName(backends[b])),
                         r.image);
        }
        std::string comparison;
        if (backends.size() == 2) {
            const Image& a = all[0][n].image;
            const Image& b = all[1][n].image;
            if (a.width != b.width || a.height != b.height || a.pixels.empty()) {
                problems.push_back("images differ in size");
            } else {
                Image diff = a;
                std::size_t different = 0;
                int maxDiff = 0;
                for (std::size_t i = 0; i < a.pixels.size(); i += 4) {
                    int d = 0;
                    for (int ch = 0; ch < 3; ++ch)
                        d = std::max(d, std::abs(static_cast<int>(a.pixels[i + ch]) -
                                                 static_cast<int>(b.pixels[i + ch])));
                    maxDiff = std::max(maxDiff, d);
                    if (d > opt.tolerance)
                        ++different;
                    const auto v = static_cast<std::uint8_t>(std::min(255, d * 8));
                    diff.pixels[i] = diff.pixels[i + 1] = diff.pixels[i + 2] = v;
                    diff.pixels[i + 3] = 255;
                }
                const double fraction = static_cast<double>(different) / (a.pixels.size() / 4);
                comparison = std::format(", backends differ at {} pixels (max {})", different, maxDiff);
                if (fraction > k.maxDifferent)
                    problems.push_back(
                        std::format("backends differ at {} pixels ({:.3f}%), max difference {}", different,
                                    fraction * 100.0, maxDiff));
                if (!opt.outDir.empty())
                    writePng(str::toPath(opt.outDir) / std::format("{}_diff.png", k.name), diff);
            }
        }
        if (problems.empty()) {
            std::println("PASS {}{}", k.name, comparison);
        } else {
            ++failures;
            std::println("FAIL {}{}", k.name, comparison);
            for (const std::string& p : problems)
                std::println("     {}", p);
        }
    }
    std::println("conformance: {} failed, API errors {}", failures, apiErrors);
    if (apiErrors)
        return 3;
    return failures ? 1 : 0;
}
