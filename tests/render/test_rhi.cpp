// The RHI's CPU-side rules: vertex layouts from FVF codes, texture format
// sizes and decoders, quad list conversion, pipeline keys, the constant
// blocks, and the runtime shader sources (compiled with glslang, no GPU).

#include "render/GpuConstants.h"
#include "render/Primitives.h"
#include "render/ShaderSource.h"
#include "render/TextureFormats.h"
#include "render/Types.h"
#ifdef OPENMA_HAS_VULKAN
#include "render/ShaderCompiler.h"
#endif

#include <gtest/gtest.h>

#include <array>
#include <cstring>
#include <set>
#include <vector>

using namespace ma;
using namespace ma::render;

// --- Vertex layouts ------------------------------------------------------------------

TEST(VertexLayout, RetailMeshFormats) {
    // The .geomVert flag sets census.md 4.3 lists, converted by MA 0x00033b20
    // FVFFlagsToD3DFVF: position + normal + 1 or 2 UV sets, or none.
    auto l = VertexLayout::fromFvf(Fvf::XYZ | Fvf::Normal | Fvf::texCount(1));
    ASSERT_TRUE(l);
    EXPECT_EQ(l->stride, 32);
    EXPECT_EQ(l->count, 3);
    EXPECT_EQ(l->find(VertexSemantic::Normal)->offset, 12);
    EXPECT_EQ(l->find(VertexSemantic::TexCoord0)->offset, 24);
    EXPECT_FALSE(l->pretransformed);
    EXPECT_EQ(VertexLayout::fromFvf(Fvf::XYZ | Fvf::Normal | Fvf::texCount(2))->stride, 40);
    EXPECT_EQ(VertexLayout::fromFvf(Fvf::XYZ | Fvf::Normal)->stride, 24);
}

TEST(VertexLayout, FvfOrderAndSizes) {
    const std::uint32_t fvf = Fvf::XYZRHW | Fvf::PSize | Fvf::Diffuse | Fvf::Specular | Fvf::texCount(3) |
                              Fvf::texCoordSize(0, 3) | Fvf::texCoordSize(1, 1) | Fvf::texCoordSize(2, 4);
    auto l = VertexLayout::fromFvf(fvf);
    ASSERT_TRUE(l);
    EXPECT_TRUE(l->pretransformed);
    const VertexAttribute& pos = l->attributes[0];
    EXPECT_EQ(pos.semantic, VertexSemantic::Position);
    EXPECT_EQ(pos.format, VertexAttribFormat::Float4);
    EXPECT_EQ(l->find(VertexSemantic::PointSize)->offset, 16);
    EXPECT_EQ(l->find(VertexSemantic::Diffuse)->offset, 20);
    EXPECT_EQ(l->find(VertexSemantic::Diffuse)->format, VertexAttribFormat::D3DColor);
    EXPECT_EQ(l->find(VertexSemantic::Specular)->offset, 24);
    EXPECT_EQ(l->find(VertexSemantic::TexCoord0)->format, VertexAttribFormat::Float3);
    EXPECT_EQ(l->find(VertexSemantic::TexCoord0)->offset, 28);
    EXPECT_EQ(l->find(VertexSemantic::TexCoord1)->format, VertexAttribFormat::Float1);
    EXPECT_EQ(l->find(VertexSemantic::TexCoord1)->offset, 40);
    EXPECT_EQ(l->find(VertexSemantic::TexCoord2)->format, VertexAttribFormat::Float4);
    EXPECT_EQ(l->stride, 60);
    EXPECT_EQ(l->find(VertexSemantic::Normal), nullptr);
    EXPECT_EQ(l->semanticMask(),
              (1u << 0) | (1u << 3) | (1u << 4) | (1u << 5) | (1u << 6) | (1u << 7) | (1u << 8));
}

TEST(VertexLayout, BlendWeights) {
    // D3DFVF_XYZB1 (0x006) holds one weight, XYZB4 (0x00C) four.
    const VertexAttribFormat expected[4] = {VertexAttribFormat::Float1, VertexAttribFormat::Float2,
                                            VertexAttribFormat::Float3, VertexAttribFormat::Float4};
    const std::uint32_t codes[4] = {Fvf::XYZB1, Fvf::XYZB2, Fvf::XYZB3, Fvf::XYZB4};
    for (int i = 0; i < 4; ++i) {
        auto l = VertexLayout::fromFvf(codes[i] | Fvf::Diffuse);
        ASSERT_TRUE(l);
        EXPECT_EQ(l->find(VertexSemantic::BlendWeight)->format, expected[i]);
        EXPECT_EQ(l->find(VertexSemantic::Diffuse)->offset, 12 + 4 * (i + 1));
    }
}

TEST(VertexLayout, RejectsWhatCannotBeDrawn) {
    EXPECT_FALSE(VertexLayout::fromFvf(Fvf::Normal));                 // no position
    EXPECT_FALSE(VertexLayout::fromFvf(0x00E));                       // XYZB5
    EXPECT_FALSE(VertexLayout::fromFvf(Fvf::XYZ | Fvf::texCount(5))); // five sets
}

TEST(VertexLayout, EqualityAndHash) {
    auto a = VertexLayout::fromFvf(Fvf::XYZ | Fvf::Diffuse);
    VertexLayout b;
    b.add(VertexSemantic::Position, VertexAttribFormat::Float3)
        .add(VertexSemantic::Diffuse, VertexAttribFormat::D3DColor);
    EXPECT_EQ(*a, b);
    EXPECT_EQ(a->hash(), b.hash());
    b.pretransformed = true;
    EXPECT_FALSE(*a == b);
    EXPECT_NE(a->hash(), b.hash());
}

// --- Texture formats --------------------------------------------------------------------

TEST(TextureFormats, Sizes) {
    EXPECT_EQ(formatRowBytes(TextureFormat::A8R8G8B8, 7), 28u);
    EXPECT_EQ(formatRowBytes(TextureFormat::R5G6B5, 7), 14u);
    EXPECT_EQ(formatRowBytes(TextureFormat::L8, 7), 7u);
    EXPECT_EQ(formatRowBytes(TextureFormat::DXT1, 8), 16u);
    EXPECT_EQ(formatRowBytes(TextureFormat::DXT5, 5), 32u);
    EXPECT_EQ(formatRows(TextureFormat::DXT3, 1), 1u);
    EXPECT_EQ(formatLevelBytes(TextureFormat::DXT1, 1, 1), 8u);
    EXPECT_EQ(formatLevelBytes(TextureFormat::DXT5, 128, 256), 128u * 256u);
    EXPECT_EQ(formatLevelBytes(TextureFormat::DXT3, 128, 256), 0x8000u); // render.md 6.1's example
    EXPECT_EQ(mipDim(128, 3), 16u);
    EXPECT_EQ(mipDim(128, 9), 1u);
    EXPECT_FALSE(formatInfo(TextureFormat::X8R8G8B8).hasAlpha);
    EXPECT_TRUE(formatInfo(TextureFormat::D24S8).depthStencil);
}

namespace {
std::array<std::uint8_t, 4> decodeOne(TextureFormat f, std::vector<std::uint8_t> data,
                                      const std::uint32_t* palette = nullptr) {
    std::array<std::uint8_t, 4> out{};
    EXPECT_TRUE(decodeToBgra8(f, data.data(), 1, 1, 0, palette, out.data()));
    return out;
}
using Bgra = std::array<std::uint8_t, 4>;
} // namespace

TEST(TextureFormats, DecodesAsDirect3DSamples) {
    EXPECT_EQ(decodeOne(TextureFormat::A8R8G8B8, {1, 2, 3, 4}), (Bgra{1, 2, 3, 4}));
    EXPECT_EQ(decodeOne(TextureFormat::X8R8G8B8, {1, 2, 3, 4}), (Bgra{1, 2, 3, 255}));
    EXPECT_EQ(decodeOne(TextureFormat::RGBA8, {1, 2, 3, 4}), (Bgra{3, 2, 1, 4}));
    EXPECT_EQ(decodeOne(TextureFormat::R5G6B5, {0x00, 0xF8}), (Bgra{0, 0, 255, 255}));
    EXPECT_EQ(decodeOne(TextureFormat::R5G6B5, {0xE0, 0x07}), (Bgra{0, 255, 0, 255}));
    EXPECT_EQ(decodeOne(TextureFormat::R5G6B5, {0x10, 0x00}),
              (Bgra{132, 0, 0, 255})); // 16 of 31: replicated bits
    EXPECT_EQ(decodeOne(TextureFormat::A1R5G5B5, {0x1F, 0x80}), (Bgra{255, 0, 0, 255}));
    EXPECT_EQ(decodeOne(TextureFormat::A1R5G5B5, {0x1F, 0x00}), (Bgra{255, 0, 0, 0}));
    EXPECT_EQ(decodeOne(TextureFormat::X1R5G5B5, {0x1F, 0x00}), (Bgra{255, 0, 0, 255}));
    EXPECT_EQ(decodeOne(TextureFormat::A4R4G4B4, {0x21, 0x43}), (Bgra{0x11, 0x22, 0x33, 0x44}));
    EXPECT_EQ(decodeOne(TextureFormat::L8, {77}), (Bgra{77, 77, 77, 255}));
    EXPECT_EQ(decodeOne(TextureFormat::A8, {77}), (Bgra{255, 255, 255, 77}));
    EXPECT_EQ(decodeOne(TextureFormat::A8L8, {77, 99}), (Bgra{77, 77, 77, 99}));
    std::uint32_t palette[256] = {};
    palette[5] = d3dColor(10, 20, 30, 40);
    EXPECT_EQ(decodeOne(TextureFormat::P8, {5}, palette), (Bgra{30, 20, 10, 40}));
    std::uint8_t out[4];
    const std::uint8_t p8 = 5;
    EXPECT_FALSE(decodeToBgra8(TextureFormat::P8, &p8, 1, 1, 0, nullptr, out));
    EXPECT_FALSE(decodeToBgra8(TextureFormat::D24S8, &p8, 1, 1, 0, nullptr, out));
}

TEST(TextureFormats, Dxt1Modes) {
    // colour0 > colour1: four colours; index 2 is 2/3 c0 + 1/3 c1.
    const std::uint8_t four[8] = {0x00, 0xF8, 0x1F, 0x00, 0b11100100, 0, 0, 0};
    std::uint8_t t[64];
    decodeDxtBlock(TextureFormat::DXT1, four, t);
    EXPECT_EQ((Bgra{t[0], t[1], t[2], t[3]}), (Bgra{0, 0, 255, 255}));      // c0 red
    EXPECT_EQ((Bgra{t[4], t[5], t[6], t[7]}), (Bgra{255, 0, 0, 255}));      // c1 blue
    EXPECT_EQ((Bgra{t[8], t[9], t[10], t[11]}), (Bgra{85, 0, 170, 255}));   // 2/3 red
    EXPECT_EQ((Bgra{t[12], t[13], t[14], t[15]}), (Bgra{170, 0, 85, 255})); // 1/3 red
    // colour0 <= colour1: three colours and transparent black (D3D's 1-bit alpha).
    const std::uint8_t three[8] = {0x1F, 0x00, 0x00, 0xF8, 0b11100100, 0, 0, 0};
    decodeDxtBlock(TextureFormat::DXT1, three, t);
    EXPECT_EQ((Bgra{t[8], t[9], t[10], t[11]}), (Bgra{128, 0, 128, 255}));
    EXPECT_EQ((Bgra{t[12], t[13], t[14], t[15]}), (Bgra{0, 0, 0, 0}));
}

TEST(TextureFormats, Dxt3And5Alpha) {
    std::uint8_t block[16] = {};
    block[0] = 0xF0; // texel 0 alpha 0, texel 1 alpha 15
    std::uint8_t t[64];
    decodeDxtBlock(TextureFormat::DXT3, block, t);
    EXPECT_EQ(t[3], 0);
    EXPECT_EQ(t[7], 255);
    // DXT5, a0 > a1: eight values; a0 < a1: six values plus 0 and 255.
    std::uint8_t b5[16] = {200, 100, 0b00'010'001, 0, 0, 0, 0, 0};
    decodeDxtBlock(TextureFormat::DXT5, b5, t);
    EXPECT_EQ(t[3], 100);                         // index 1 = a1
    EXPECT_EQ(t[7], (6 * 200 + 1 * 100 + 3) / 7); // index 2
    std::uint8_t b6[16] = {100, 200, 0b00'111'110, 0, 0, 0, 0, 0};
    decodeDxtBlock(TextureFormat::DXT5, b6, t);
    EXPECT_EQ(t[3], 0);
    EXPECT_EQ(t[7], 255);
}

// --- Primitives ------------------------------------------------------------------------

TEST(Primitives, Counts) {
    EXPECT_EQ(primitiveCount(Topology::TriangleList, 9), 3u);
    EXPECT_EQ(primitiveCount(Topology::TriangleStrip, 5), 3u);
    EXPECT_EQ(primitiveCount(Topology::TriangleFan, 2), 0u);
    EXPECT_EQ(primitiveCount(Topology::LineList, 6), 3u);
    EXPECT_EQ(primitiveCount(Topology::LineStrip, 6), 5u);
    EXPECT_EQ(primitiveCount(Topology::PointList, 6), 6u);
    EXPECT_EQ(primitiveCount(Topology::QuadList, 9), 2u);
}

TEST(Primitives, QuadLists) {
    const auto p = quadListPattern(2);
    EXPECT_EQ(p, (std::vector<std::uint16_t>{0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7}));
    const std::uint32_t q[9] = {10, 11, 12, 13, 20, 21, 22, 23, 99};
    EXPECT_EQ(expandQuadIndices<std::uint32_t>(q),
              (std::vector<std::uint32_t>{10, 11, 12, 10, 12, 13, 20, 21, 22, 20, 22, 23}));
}

// --- Pipeline state --------------------------------------------------------------------

TEST(PipelineState, BlendAndStencilKeys) {
    std::set<std::pair<std::uint64_t, std::uint64_t>> keys;
    int count = 0;
    for (int src = 0; src < 15; ++src)
        for (int op = 0; op < 5; ++op) {
            PipelineState s;
            s.blend = BlendState::d3d(static_cast<BlendFactor>(src), BlendFactor::InvSrcAlpha,
                                      static_cast<BlendOp>(op));
            keys.insert({s.key().state, s.key().stencil});
            ++count;
        }
    for (int o = 0; o < 8; ++o)
        for (int f = 0; f < 8; ++f) {
            PipelineState s;
            s.stencil.enable = true;
            s.stencil.twoSided = true;
            s.stencil.back.pass = static_cast<StencilOp>(o);
            s.stencil.front.compare = static_cast<CompareOp>(f);
            keys.insert({s.key().state, s.key().stencil});
            ++count;
        }
    EXPECT_EQ(static_cast<int>(keys.size()), count);
    // Reference and masks are dynamic: not in the key.
    PipelineState a;
    a.stencil.enable = true;
    PipelineState b = a;
    b.stencil.reference = 7;
    b.stencil.readMask = 3;
    b.stencil.writeMask = 1;
    EXPECT_EQ(a.key(), b.key());
    // One-sided stencil ignores `back`.
    b.stencil.back.pass = StencilOp::Invert;
    EXPECT_EQ(a.key(), b.key());
}

TEST(PipelineState, BlendPresets) {
    const BlendState alpha = BlendMode::Alpha;
    EXPECT_TRUE(alpha.enable);
    EXPECT_EQ(alpha.srcColor, BlendFactor::SrcAlpha);
    EXPECT_EQ(alpha.dstColor, BlendFactor::InvSrcAlpha);
    EXPECT_EQ(alpha.srcAlpha, BlendFactor::One);
    EXPECT_FALSE(BlendState(BlendMode::Opaque).enable);
    const BlendState d3d = BlendState::d3d(BlendFactor::SrcAlpha, BlendFactor::One, BlendOp::RevSubtract);
    EXPECT_EQ(d3d.srcAlpha, BlendFactor::SrcAlpha);
    EXPECT_EQ(d3d.alphaOp, BlendOp::RevSubtract);
}

TEST(PipelineState, D3DCullModes) {
    PipelineState s;
    d3dCull(s, D3DCull::CCW);
    EXPECT_EQ(s.frontFace, FrontFace::Clockwise);
    EXPECT_EQ(s.cull, CullMode::Back);
    d3dCull(s, D3DCull::CW);
    EXPECT_EQ(s.cull, CullMode::Front);
    d3dCull(s, D3DCull::None);
    EXPECT_EQ(s.cull, CullMode::None);
}

TEST(PipelineState, XboxZBias) {
    // The XDK's ZBIAS handler: offset -zbias, slope scale -0.25 * zbias.
    const DepthBias b = DepthBias::fromXboxZBias(16.0f);
    EXPECT_FLOAT_EQ(b.constant, 16.0f);
    EXPECT_FLOAT_EQ(b.slope, 4.0f);
}

TEST(SamplerDesc, KeysCoverEveryField) {
    std::set<std::uint64_t> keys;
    SamplerDesc s;
    keys.insert(s.key());
    s.mipLodBias = 0.5f;
    keys.insert(s.key());
    s.addressW = AddressMode::Mirror;
    keys.insert(s.key());
    s.filter = Filter::Custom;
    keys.insert(s.key());
    s.mipFilter = TexFilter::None;
    keys.insert(s.key());
    s.maxAnisotropy = 2;
    keys.insert(s.key());
    s.border = BorderColor::OpaqueWhite;
    keys.insert(s.key());
    EXPECT_EQ(keys.size(), 7u);
}

// --- Constant blocks -------------------------------------------------------------------

TEST(GpuConstants, FixedBlock) {
    FixedState fs;
    fs.alphaTest = {true, CompareOp::Greater, 0xE0};
    fs.fog.mode = FogMode::Linear;
    fs.point.spriteEnable = true;
    fs.rhwViewport = {0, 0, 640, 480, 0, 1};
    const Viewport pass{0, 0, 1280, 960, 0, 1};
    const auto g = detail::toGpu(fs, 0x11, true, pass, -1.0f, 256.0f);
    EXPECT_EQ(g.info[0], 0x11);
    EXPECT_EQ(g.info[1], detail::FixedFlag::Pretransformed | detail::FixedFlag::PointSprite |
                             detail::FixedFlag::AlphaTest);
    EXPECT_EQ(g.info[2], static_cast<int>(CompareOp::Greater));
    EXPECT_EQ(g.info[3], static_cast<int>(FogMode::Linear));
    EXPECT_FLOAT_EQ(g.misc[0], -1.0f);
    EXPECT_FLOAT_EQ(g.misc[1], 2.0f); // point sizes: 480-line pixels to 960-line pixels
    EXPECT_FLOAT_EQ(g.misc[2], 224.0f);
    EXPECT_FLOAT_EQ(g.rhwViewport[2], 640.0f);
    // Without an rhw viewport, the pass viewport is the space.
    const auto h = detail::toGpu(FixedState{}, 0, false, pass, 1.0f, 64.0f);
    EXPECT_FLOAT_EQ(h.rhwViewport[3], 960.0f);
    EXPECT_FLOAT_EQ(h.misc[1], 1.0f);
    EXPECT_EQ(offsetof(detail::GpuFixedBlock, pointScale), 128u);
}

// --- Runtime shaders ------------------------------------------------------------------------

namespace {
ShaderDesc testShader() {
    ShaderDesc d;
    d.vertexSource = R"(
DRAW_BLOCK { mat4 world; vec4 color; float alphaRef; uint flags; vec4 emissive; } draw;
OUT(0) vec4 vColor;
OUT(1) vec4 vUv;
OUT(2) float vDepth;
void main() {
    vec4 clip = ma_pretransformed() ? ma_rhwToClip(maInPosition) : draw.world * vec4(maInPosition.xyz, 1.0);
    gl_Position = ma_finishPosition(clip);
    gl_PointSize = ma_pointSize(ma_inPointSize(), clip.xyz);
    vColor = maInDiffuse + maInSpecular + maInBlendWeight + vec4(maInNormal, 0.0);
    vUv = maInTexCoord0 + maInTexCoord1 + maInTexCoord2 + maInTexCoord3;
    vDepth = clip.w;
}
)";
    d.fragmentSource = R"(
USER_BLOCK { vec4 tint; } u;
IN(0) vec4 vColor;
IN(1) vec4 vUv;
IN(2) float vDepth;
layout(location = 0) out vec4 oColor;
void main() {
    vec4 c = vColor * texture(maTex0, ma_spriteCoord(vUv.xy)) * texture(maTex1, vUv.xyz) * u.tint;
    ma_alphaTest(c.a);
    oColor = ma_applyFog(c, vDepth);
}
)";
    d.textures = {TextureKind::Tex2D, TextureKind::Cube, TextureKind::None, TextureKind::None};
    d.debugName = "test";
    return d;
}
} // namespace

TEST(ShaderSource, AssemblesBothBackends) {
    const ShaderDesc d = testShader();
    const std::string vk = assembleShaderSource(Backend::Vulkan, ShaderStage::Fragment, d);
    EXPECT_NE(vk.find("#version 450"), std::string::npos);
    EXPECT_NE(vk.find("TEXTURE_CUBE(1) maTex1;"), std::string::npos);
    EXPECT_EQ(vk.find("maTex2"), std::string::npos);
    const std::string gl = assembleShaderSource(Backend::OpenGL, ShaderStage::Vertex, d);
    EXPECT_NE(gl.find("#version 330 core"), std::string::npos);
    EXPECT_NE(gl.find("#define MA_STANDARD_INPUTS"), std::string::npos);
}

TEST(ShaderSource, HashIgnoresTheName) {
    ShaderDesc a = testShader(), b = testShader();
    b.debugName = "other";
    EXPECT_EQ(shaderHash(a), shaderHash(b));
    b.textures[1] = TextureKind::Tex2D;
    EXPECT_NE(shaderHash(a), shaderHash(b));
    b = a;
    b.fragmentSource += " ";
    EXPECT_NE(shaderHash(a), shaderHash(b));
}

#ifdef OPENMA_HAS_VULKAN
TEST(ShaderCompiler, CompilesTheRuntimeShadersForBothBackends) {
    const ShaderDesc d = testShader();
    for (ShaderStage stage : {ShaderStage::Vertex, ShaderStage::Fragment}) {
        std::string error;
        const auto spirv = compileSpirv(stage, assembleShaderSource(Backend::Vulkan, stage, d), &error);
        ASSERT_TRUE(spirv) << error;
        EXPECT_EQ((*spirv)[0], 0x07230203u); // the SPIR-V magic
        EXPECT_TRUE(checkGlsl(stage, assembleShaderSource(Backend::OpenGL, stage, d), &error)) << error;
    }
}

TEST(ShaderCompiler, ReportsErrors) {
    ShaderDesc d = testShader();
    d.fragmentSource = "void main() { undefined_call(); }";
    std::string error;
    EXPECT_FALSE(compileSpirv(ShaderStage::Fragment,
                              assembleShaderSource(Backend::Vulkan, ShaderStage::Fragment, d), &error));
    EXPECT_NE(error.find("undefined_call"), std::string::npos);
    EXPECT_FALSE(checkGlsl(ShaderStage::Fragment,
                           assembleShaderSource(Backend::OpenGL, ShaderStage::Fragment, d), &error));
}
#endif
