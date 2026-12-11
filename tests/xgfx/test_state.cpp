// Device state to RHI state, vertex declarations, the swizzled layout, the
// Xbox format table and the XBE reader (on a synthetic image).

#include "xgfx/EmbeddedShaders.h"
#include "xgfx/Resources.h"
#include "xgfx/StateMapping.h"
#include "xgfx/Swizzle.h"
#include "xgfx/VertexDeclaration.h"
#include "xgfx/Xbe.h"

#include <gtest/gtest.h>

#include <bit>
#include <cmath>
#include <cstring>
#include <limits>
#include <vector>

using namespace ma;
using namespace ma::xgfx;
using namespace ma::render;

namespace {

std::vector<std::uint32_t> defaults() {
    std::vector<std::uint32_t> rs(D3DRS_MAX);
    defaultRenderStates(rs);
    return rs;
}

} // namespace

TEST(StateMapping, DefaultsAreDirect3Ds) {
    const auto rs = defaults();
    const PipelineState s = pipelineState(rs, true);
    EXPECT_FALSE(s.blend.enable);
    EXPECT_EQ(s.colorWriteMask, ColorWrite::All);
    EXPECT_EQ(s.cull, CullMode::Back); // CCW culled, clockwise front faces
    EXPECT_EQ(s.frontFace, FrontFace::Clockwise);
    EXPECT_TRUE(s.depthTest);
    EXPECT_TRUE(s.depthWrite);
    EXPECT_EQ(s.depthCompare, CompareOp::LessEqual);
    EXPECT_FALSE(s.depthBias);
    EXPECT_FALSE(s.stencil.enable);
    EXPECT_FALSE(pipelineState(rs, false).depthTest);
}

TEST(StateMapping, BlendCullFillAndColorMask) {
    auto rs = defaults();
    rs[D3DRS_ALPHABLENDENABLE] = 1;
    rs[D3DRS_SRCBLEND] = D3DBLEND_SRCALPHA;
    rs[D3DRS_DESTBLEND] = D3DBLEND_ONE;
    rs[D3DRS_BLENDOP] = D3DBLENDOP_REVSUBTRACT;
    rs[D3DRS_CULLMODE] = D3DCULL_CW;
    rs[D3DRS_FILLMODE] = D3DFILL_WIREFRAME;
    rs[D3DRS_COLORWRITEENABLE] = D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_ALPHA;
    const PipelineState s = pipelineState(rs, true);
    EXPECT_EQ(s.blend, BlendState::d3d(BlendFactor::SrcAlpha, BlendFactor::One, BlendOp::RevSubtract));
    EXPECT_EQ(s.cull, CullMode::Front);
    EXPECT_EQ(s.fill, FillMode::Wireframe);
    EXPECT_EQ(s.colorWriteMask, ColorWrite::R | ColorWrite::A);
    rs[D3DRS_CULLMODE] = D3DCULL_NONE;
    EXPECT_EQ(pipelineState(rs, true).cull, CullMode::None);
}

TEST(StateMapping, ShadowVolumeStencil) {
    // MA 0x0004f1e0: z-fail volumes, INCR/DECR wrapping, ZFUNC GREATER.
    auto rs = defaults();
    rs[D3DRS_STENCILENABLE] = 1;
    rs[D3DRS_STENCILFUNC] = D3DCMP_ALWAYS;
    rs[D3DRS_STENCILPASS] = D3DSTENCILOP_INCR;
    rs[D3DRS_STENCILZFAIL] = D3DSTENCILOP_DECR;
    rs[D3DRS_STENCILFAIL] = D3DSTENCILOP_KEEP;
    rs[D3DRS_STENCILREF] = 1;
    rs[D3DRS_ZFUNC] = D3DCMP_GREATER;
    rs[D3DRS_ZWRITEENABLE] = 0;
    const PipelineState s = pipelineState(rs, true);
    EXPECT_TRUE(s.stencil.enable);
    EXPECT_EQ(s.stencil.front.pass, StencilOp::IncrementWrap);
    EXPECT_EQ(s.stencil.front.depthFail, StencilOp::DecrementWrap);
    EXPECT_EQ(s.stencil.front.compare, CompareOp::Always);
    EXPECT_EQ(s.stencil.reference, 1);
    EXPECT_EQ(s.depthCompare, CompareOp::Greater);
    EXPECT_FALSE(s.depthWrite);
}

TEST(StateMapping, ZBiasSetsThePolygonOffsetStates) {
    auto rs = defaults();
    applyZBias(rs, 16);
    EXPECT_EQ(DWtoF(rs[D3DRS_POLYGONOFFSETZSLOPESCALE]), -4.0f);
    EXPECT_EQ(DWtoF(rs[D3DRS_POLYGONOFFSETZOFFSET]), -16.0f);
    EXPECT_EQ(rs[D3DRS_SOLIDOFFSETENABLE], 1u);
    const DepthBiasValues b = depthBias(rs);
    EXPECT_TRUE(b.enable);
    EXPECT_EQ(b.constant, 16.0f);
    EXPECT_EQ(b.slope, 4.0f);
    EXPECT_TRUE(pipelineState(rs, true).depthBias);
    applyZBias(rs, 0);
    EXPECT_FALSE(depthBias(rs).enable);
}

TEST(StateMapping, PixelShaderConstantsRoundAsTheLibraryDoes) {
    // ARGB packing, limits, and a NaN taken as 1 (the limit to 1 comes first).
    const float a[4] = {1.0f, 0.0f, 2.0f, -1.0f};
    EXPECT_EQ(pixelShaderConstantColor(a), 0x00FF00FFu);
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float b[4] = {nan, 0.6f, 0.5f, 1.0f};
    EXPECT_EQ(pixelShaderConstantColor(b), 0xFFFF9980u); // 0.6 * 255 = 153, 127.5 -> 128
    // Exact halves round to even, not up: 0.5 -> 0 and 2.5 -> 2.
    const float half = std::bit_cast<float>(989888641u);
    const float twoAndAHalf = std::bit_cast<float>(1008771233u);
    ASSERT_EQ(half * 255.0f, 0.5f);
    ASSERT_EQ(twoAndAHalf * 255.0f, 2.5f);
    const float c[4] = {half, twoAndAHalf, 0.0f, 1.0f};
    EXPECT_EQ(pixelShaderConstantColor(c), 0xFF000200u);
}

TEST(StateMapping, FixedStateFogAlphaTestAndPoints) {
    auto rs = defaults();
    rs[D3DRS_ALPHATESTENABLE] = 1;
    rs[D3DRS_ALPHAFUNC] = D3DCMP_GREATER;
    rs[D3DRS_ALPHAREF] = 0xE0;
    rs[D3DRS_FOGENABLE] = 1;
    rs[D3DRS_FOGTABLEMODE] = D3DFOG_LINEAR;
    rs[D3DRS_FOGSTART] = FtoDW(20.0f);
    rs[D3DRS_FOGEND] = FtoDW(150.0f);
    rs[D3DRS_FOGCOLOR] = 0x00808080;
    rs[D3DRS_POINTSPRITEENABLE] = 1;
    rs[D3DRS_POINTSIZE] = FtoDW(8.0f);
    FixedState f = fixedState(rs);
    EXPECT_TRUE(f.alphaTest.enable);
    EXPECT_EQ(f.alphaTest.compare, CompareOp::Greater);
    EXPECT_EQ(f.alphaTest.reference, 0xE0);
    EXPECT_EQ(f.fog.mode, FogMode::Linear);
    EXPECT_EQ(f.fog.start, 20.0f);
    EXPECT_EQ(f.fog.end, 150.0f);
    EXPECT_NEAR(f.fog.color.x, 128.0f / 255.0f, 1e-6f);
    EXPECT_TRUE(f.point.spriteEnable);
    EXPECT_EQ(f.point.size, 8.0f);
    // No table mode: the distance is the factor (linear from 1 to 0).
    rs[D3DRS_FOGTABLEMODE] = D3DFOG_NONE;
    f = fixedState(rs);
    EXPECT_EQ(f.fog.mode, FogMode::Linear);
    EXPECT_EQ(f.fog.start, 1.0f);
    EXPECT_EQ(f.fog.end, 0.0f);
    rs[D3DRS_FOGENABLE] = 0;
    EXPECT_EQ(fixedState(rs).fog.mode, FogMode::None);
}

TEST(StateMapping, PointSizesStopAtTheNv2asLargestPoint) {
    // The point size register is u6.3 (MA 0x0026d7f0 limits it to 0x1ff):
    // POINTSIZE_MAX's default of 64 and anything above draw 63.875 pixels.
    auto rs = defaults();
    EXPECT_EQ(DWtoF(rs[D3DRS_POINTSIZE_MAX]), 64.0f);
    EXPECT_EQ(fixedState(rs).point.maxSize, 63.875f);
    EXPECT_EQ(kMaxPointSize, 63.875f);
    rs[D3DRS_POINTSIZE_MAX] = FtoDW(256.0f);
    EXPECT_EQ(fixedState(rs).point.maxSize, 63.875f);
    rs[D3DRS_POINTSIZE_MAX] = FtoDW(20.0f);
    EXPECT_EQ(fixedState(rs).point.maxSize, 20.0f);
    rs[D3DRS_POINTSIZE_MIN] = FtoDW(2.0f);
    EXPECT_EQ(fixedState(rs).point.minSize, 2.0f);
}

TEST(StateMapping, Samplers) {
    std::vector<std::uint32_t> tss(D3DTSS_MAX);
    defaultTextureStageStates(1, tss);
    EXPECT_EQ(tss[D3DTSS_COLOROP], D3DTOP_DISABLE);
    EXPECT_EQ(tss[D3DTSS_TEXCOORDINDEX], 1u);
    tss[D3DTSS_ADDRESSU] = D3DTADDRESS_MIRROR;
    tss[D3DTSS_ADDRESSV] = D3DTADDRESS_CLAMP;
    tss[D3DTSS_MAGFILTER] = D3DTEXF_LINEAR;
    tss[D3DTSS_MINFILTER] = D3DTEXF_ANISOTROPIC;
    tss[D3DTSS_MIPFILTER] = D3DTEXF_LINEAR;
    tss[D3DTSS_MAXANISOTROPY] = 2;
    tss[D3DTSS_MIPMAPLODBIAS] = FtoDW(-0.5f);
    const SamplerDesc s = samplerState(tss);
    EXPECT_EQ(s.filter, Filter::Custom);
    EXPECT_EQ(s.addressU, AddressMode::Mirror);
    EXPECT_EQ(s.addressV, AddressMode::Clamp);
    EXPECT_EQ(s.magFilter, TexFilter::Linear);
    EXPECT_EQ(s.minFilter, TexFilter::Anisotropic);
    EXPECT_EQ(s.mipFilter, TexFilter::Linear);
    EXPECT_EQ(s.maxAnisotropy, 2);
    EXPECT_EQ(s.mipLodBias, -0.5f);
}

TEST(StateMapping, PrimitiveTypes) {
    EXPECT_EQ(topology(D3DPT_POINTLIST)->topology, Topology::PointList);
    EXPECT_EQ(topology(D3DPT_LINESTRIP)->topology, Topology::LineStrip);
    EXPECT_EQ(topology(D3DPT_TRIANGLELIST)->topology, Topology::TriangleList);
    EXPECT_EQ(topology(D3DPT_TRIANGLESTRIP)->topology, Topology::TriangleStrip);
    EXPECT_EQ(topology(D3DPT_QUADLIST)->topology, Topology::QuadList);
    EXPECT_TRUE(topology(D3DPT_LINELOOP)->closeLoop);
    EXPECT_FALSE(topology(0));
    EXPECT_FALSE(topology(11));
}

TEST(VertexDeclaration, TheGamesShapes) {
    // v0 FLOAT3, v1 FLOAT1, v2 D3DCOLOR (the particle declaration's shape).
    const std::uint32_t tokens[] = {D3DVSD_STREAM(0), D3DVSD_REG(0, D3DVSDT_FLOAT3),
                                    D3DVSD_REG(1, D3DVSDT_FLOAT1), D3DVSD_REG(2, D3DVSDT_D3DCOLOR),
                                    D3DVSD_END};
    std::string error;
    const auto d = parseVertexDeclaration(tokens, &error);
    ASSERT_TRUE(d) << error;
    EXPECT_EQ(d->stride, 20);
    ASSERT_EQ(d->elements.size(), 3u);
    EXPECT_EQ(d->elements[2].offset, 16);
    const auto b = bindDeclaration(*d, &error);
    ASSERT_TRUE(b) << error;
    EXPECT_EQ(b->slot[0], static_cast<int>(VertexSemantic::Position));
    EXPECT_EQ(b->slot[1], static_cast<int>(VertexSemantic::BlendWeight));
    // v2 is the normal register, but a colour needs four components.
    EXPECT_EQ(b->slot[2], static_cast<int>(VertexSemantic::Diffuse));
    EXPECT_EQ(b->slot[3], -1);
    EXPECT_EQ(b->layout.stride, 20);
    EXPECT_EQ(b->layout.count, 3);

    const std::uint32_t skip[] = {D3DVSD_STREAM(0), D3DVSD_SKIP(2), D3DVSD_REG(9, D3DVSDT_FLOAT2),
                                  D3DVSD_END};
    const auto s = parseVertexDeclaration(skip);
    ASSERT_TRUE(s);
    EXPECT_EQ(s->elements[0].offset, 8);
    EXPECT_EQ(bindDeclaration(*s)->slot[9], static_cast<int>(VertexSemantic::TexCoord0));
}

TEST(VertexDeclaration, RejectsWhatItCannotFeed) {
    const std::uint32_t stream1[] = {D3DVSD_STREAM(1), D3DVSD_END};
    EXPECT_FALSE(parseVertexDeclaration(stream1));
    const std::uint32_t shorts[] = {D3DVSD_STREAM(0), D3DVSD_REG(0, D3DVSDT_SHORT2), D3DVSD_END};
    EXPECT_FALSE(parseVertexDeclaration(shorts));
    const std::uint32_t noEnd[] = {D3DVSD_STREAM(0), D3DVSD_REG(0, D3DVSDT_FLOAT3)};
    EXPECT_FALSE(parseVertexDeclaration(noEnd));
    const std::uint32_t constants[] = {D3DVSD_CONST(0, 1), D3DVSD_END};
    EXPECT_FALSE(parseVertexDeclaration(constants));
    // Eleven registers do not fit the RHI's ten inputs.
    std::vector<std::uint32_t> many = {D3DVSD_STREAM(0)};
    for (std::uint32_t r = 0; r < 11; ++r)
        many.push_back(D3DVSD_REG(r, D3DVSDT_FLOAT1));
    many.push_back(D3DVSD_END);
    const auto d = parseVertexDeclaration(many);
    ASSERT_TRUE(d);
    EXPECT_FALSE(bindDeclaration(*d));
}

TEST(VertexDeclaration, FvfRegisters) {
    const auto b = bindFvf(Fvf::XYZ | Fvf::Normal | Fvf::texCount(1));
    ASSERT_TRUE(b);
    EXPECT_EQ(b->slot[0], static_cast<int>(VertexSemantic::Position));
    EXPECT_EQ(b->slot[2], static_cast<int>(VertexSemantic::Normal));
    EXPECT_EQ(b->slot[9], static_cast<int>(VertexSemantic::TexCoord0));
    EXPECT_EQ(b->slot[3], -1);
    EXPECT_FALSE(bindFvf(Fvf::XYZRHW));
}

TEST(VertexDeclaration, StreamFitDrawsAVertexShaderWiderThanTheStride) {
    // The salvage aura: 43 XYZ | NORMAL vertices (24 bytes, 1032 in all)
    // drawn with ModifierShaderA's FVF 0x1003 vertex (32 bytes). The last
    // vertex's texture coordinate runs 8 bytes past the buffer; the NV2A
    // draws it.
    const auto wide = bindFvf(Fvf::XYZ | Fvf::Normal | Fvf::texCount(1));
    ASSERT_TRUE(wide);
    EXPECT_EQ(wide->layout.stride, 32);
    EXPECT_EQ(streamFit(42, 24, 32, 1032), StreamFit::TailPastEnd);
    EXPECT_EQ(streamFit(41, 24, 32, 1032), StreamFit::Inside); // reads vertex 42's first 8 bytes
    EXPECT_EQ(streamFit(42, 24, 24, 1032), StreamFit::Inside);
    // Vertices past the end do not match their data.
    EXPECT_EQ(streamFit(43, 24, 32, 1032), StreamFit::VerticesPastEnd);
    EXPECT_EQ(streamFit(43, 24, 24, 1032), StreamFit::VerticesPastEnd);
    EXPECT_EQ(streamFit(42, 24, 32, 1031), StreamFit::VerticesPastEnd);
    // A narrower vertex shader needs the last vertex only to its width.
    EXPECT_EQ(streamFit(3, 32, 12, 3 * 32 + 12), StreamFit::Inside);
    EXPECT_EQ(streamFit(3, 32, 12, 3 * 32 + 11), StreamFit::VerticesPastEnd);
}

TEST(StateMapping, ScreenSpaceOffsetBias) {
    // MA 0x00265560 adds the float at 0x002717b4 (0x3f080000) to the
    // offset it is given, and the NV2A cuts the moved position towards zero
    // to 1/16 pixel (kSubpixelGrid; ma_finishPosition does it on the GPU):
    // the 1/32 makes the cut a rounding, so Direct3D's integer pixel centres
    // land on the NV2A's (i + 0.5), DrawRect's rectangle from 0 covering
    // column 0 by the top-left rule, and the 2D layer's corners at -0.5 on
    // the pixel edges, so that a copy samples each texel's centre; positions
    // a rounding error off land there too.
    EXPECT_EQ(std::bit_cast<std::uint32_t>(kScreenSpaceOffsetBias), 0x3f080000u);
    EXPECT_EQ(kSubpixelGrid, 16.0f);
    const auto cut = [](float d) {
        return std::trunc((d + kScreenSpaceOffsetBias) * kSubpixelGrid) / kSubpixelGrid;
    };
    EXPECT_EQ(cut(0.0f), 0.5f);
    EXPECT_EQ(cut(639.0f), 639.5f);
    EXPECT_EQ(cut(640.0f), 640.5f);
    EXPECT_EQ(cut(-0.5f), 0.0f);
    EXPECT_EQ(cut(255.5f), 256.0f);
    EXPECT_EQ(cut(std::nextafter(0.0f, -1.0f)), 0.5f);
    EXPECT_EQ(cut(std::nextafter(-0.5f, 0.0f)), 0.0f);
    EXPECT_EQ(cut(0.03f), 0.5f);
    EXPECT_EQ(cut(0.04f), 0.5625f);
}

TEST(Swizzle, MortonOrderXFirst) {
    const Swizzler s(4, 4);
    EXPECT_EQ(s.offset(0, 0), 0u);
    EXPECT_EQ(s.offset(1, 0), 1u);
    EXPECT_EQ(s.offset(0, 1), 2u);
    EXPECT_EQ(s.offset(1, 1), 3u);
    EXPECT_EQ(s.offset(2, 0), 4u);
    EXPECT_EQ(s.offset(3, 3), 15u);
    // A wide level: the extra x bits come last.
    const Swizzler w(8, 2);
    EXPECT_EQ(w.offset(0, 1), 2u);
    EXPECT_EQ(w.offset(2, 0), 4u);
    EXPECT_EQ(w.offset(4, 0), 8u);
    EXPECT_EQ(w.offset(7, 1), 15u);
    // A tall one: the extra y bits.
    const Swizzler t(2, 8);
    EXPECT_EQ(t.offset(1, 0), 1u);
    EXPECT_EQ(t.offset(0, 2), 4u);
    EXPECT_EQ(t.offset(0, 4), 8u);

    std::vector<std::uint32_t> linear(16 * 8), swz(16 * 8), back(16 * 8);
    for (std::uint32_t i = 0; i < linear.size(); ++i)
        linear[i] = i * 2654435761u;
    swizzle(linear.data(), 16, 8, 4, swz.data());
    unswizzle(swz.data(), 16, 8, 4, back.data());
    EXPECT_EQ(back, linear);
    EXPECT_NE(swz, linear);
}

TEST(Formats, XboxFormatTable) {
    const XboxFormatInfo* a = xboxFormatInfo(D3DFMT_A8R8G8B8);
    ASSERT_TRUE(a);
    EXPECT_TRUE(a->swizzled);
    EXPECT_EQ(a->storage, TextureFormat::A8R8G8B8);
    const XboxFormatInfo* l = xboxFormatInfo(D3DFMT_LIN_X8R8G8B8);
    ASSERT_TRUE(l);
    EXPECT_FALSE(l->swizzled);
    EXPECT_TRUE(xboxFormatInfo(D3DFMT_DXT1)->compressed);
    EXPECT_TRUE(xboxFormatInfo(D3DFMT_LIN_D24S8)->depth);
    EXPECT_EQ(xboxFormatInfo(D3DFMT_R6G5B5)->storage, TextureFormat::A8R8G8B8); // converted
    const XboxFormatInfo* yuy2 = xboxFormatInfo(D3DFMT_YUY2);
    ASSERT_TRUE(yuy2);
    EXPECT_FALSE(yuy2->swizzled);
    EXPECT_EQ(yuy2->bytesPerTexel, 2);
    EXPECT_EQ(yuy2->storage, TextureFormat::A8R8G8B8); // converted
    ASSERT_TRUE(xboxFormatInfo(D3DFMT_UYVY));
    EXPECT_EQ(xboxFormatInfo(D3DFMT_P8), nullptr);
}

TEST(Formats, YuvPairsShareTheirChroma) {
    // Two pairs: black and white (no chroma), then a mid grey with strong
    // red difference (V) and blue difference (U).
    const std::uint8_t yuy2[8] = {16, 128, 235, 128, 126, 90, 126, 240};
    std::byte bgra[16];
    yuvRowToBgra(false, reinterpret_cast<const std::byte*>(yuy2), 4, bgra);
    auto at = [&](int i) { return static_cast<int>(bgra[i]); };
    for (int i = 0; i < 3; ++i) {
        EXPECT_EQ(at(i), 0);       // Y 16: black
        EXPECT_EQ(at(4 + i), 255); // Y 235: white
    }
    EXPECT_EQ(at(3), 255);
    // C = 110, D = -38, E = 112: B = (32780 - 19608 + 128) >> 8, G = (32780 + 3800 - 23296 + 128) >> 8,
    // R = (32780 + 45808 + 128) >> 8 clipped.
    EXPECT_EQ(at(8), 51);
    EXPECT_EQ(at(9), 52);
    EXPECT_EQ(at(10), 255);
    for (int i = 0; i < 4; ++i)
        EXPECT_EQ(at(12 + i), at(8 + i)); // the second texel of the pair: the same Y and chroma

    // UYVY: the same texels with the bytes of each pair as U Y0 V Y1.
    const std::uint8_t uyvy[8] = {128, 16, 128, 235, 90, 126, 240, 126};
    std::byte bgra2[16];
    yuvRowToBgra(true, reinterpret_cast<const std::byte*>(uyvy), 4, bgra2);
    for (int i = 0; i < 16; ++i)
        EXPECT_EQ(bgra2[i], bgra[i]) << i;
}

namespace {

// A minimal XBE: header, one section header and its data.
std::vector<std::byte> syntheticXbe(std::span<const std::uint32_t> sectionData) {
    std::vector<std::byte> b(0x400 + sectionData.size() * 4);
    auto put = [&](std::size_t o, std::uint32_t v) { std::memcpy(b.data() + o, &v, 4); };
    std::memcpy(b.data(), "XBEH", 4);
    const std::uint32_t base = 0x10000;
    put(0x104, base);
    put(0x11C, 1);
    put(0x120, base + 0x200);
    put(0x200 + 4, 0x20000);                                             // virtual address
    put(0x200 + 8, static_cast<std::uint32_t>(sectionData.size() * 4));  // virtual size
    put(0x200 + 12, 0x400);                                              // file offset
    put(0x200 + 16, static_cast<std::uint32_t>(sectionData.size() * 4)); // file size
    put(0x200 + 20, base + 0x300);
    std::memcpy(b.data() + 0x300, ".data", 6);
    std::memcpy(b.data() + 0x400, sectionData.data(), sectionData.size() * 4);
    return b;
}

} // namespace

TEST(Xbe, ReadsSectionDataByAddress) {
    // A one-instruction program (mov oPos, v0, last) and a declaration.
    nv2a::Instruction mov;
    mov.mac = nv2a::MacOp::Mov;
    mov.a.file = nv2a::RegisterFile::Input;
    mov.outMask = 0xF;
    mov.outAddress = nv2a::Out::Pos;
    mov.last = true;
    const nv2a::Words w = nv2a::encodeInstruction(mov);
    const std::uint32_t data[] = {
        kVertexProgramType | (1u << 16), w[0],      w[1], w[2], w[3], D3DVSD_STREAM(0),
        D3DVSD_REG(0, D3DVSDT_FLOAT3),   D3DVSD_END};
    std::string error;
    const auto xbe = XbeImage::parse(syntheticXbe(data), &error);
    ASSERT_TRUE(xbe) << error;
    ASSERT_EQ(xbe->sections().size(), 1u);
    EXPECT_EQ(xbe->sections()[0].name, ".data");
    EXPECT_EQ(xbe->read(0x20000, 4).size(), 4u);
    EXPECT_TRUE(xbe->read(0x20000, sizeof(data) + 1).empty());
    EXPECT_TRUE(xbe->read(0x1FFFF, 4).empty());

    const auto p = loadEmbeddedVertexProgram(*xbe, 0x20000, &error);
    ASSERT_TRUE(p) << error;
    EXPECT_EQ(p->instructions.size(), 1u);
    const auto decl = loadEmbeddedDeclaration(*xbe, 0x20000 + 20, &error);
    ASSERT_TRUE(decl) << error;
    EXPECT_EQ(decl->size(), 3u);
    // Not a program header.
    EXPECT_FALSE(loadEmbeddedVertexProgram(*xbe, 0x20000 + 20, &error));
    EXPECT_FALSE(loadEmbeddedPixelShader(*xbe, 0x20000, &error)); // runs past the data
}

TEST(Xbe, RejectsBrokenImages) {
    std::string error;
    EXPECT_FALSE(XbeImage::parse(std::vector<std::byte>(16), &error));
    std::vector<std::byte> b = syntheticXbe(std::array<std::uint32_t, 1>{0});
    b[0] = std::byte{'Y'};
    EXPECT_FALSE(XbeImage::parse(b, &error));
    b = syntheticXbe(std::array<std::uint32_t, 1>{0});
    const std::uint32_t far = 0x7FFFFFFF;
    std::memcpy(b.data() + 0x200 + 12, &far, 4); // section data outside the file
    EXPECT_FALSE(XbeImage::parse(b, &error));
    b = syntheticXbe(std::array<std::uint32_t, 1>{0});
    const std::uint32_t many = 100000;
    std::memcpy(b.data() + 0x11C, &many, 4);
    EXPECT_FALSE(XbeImage::parse(b, &error));
}
