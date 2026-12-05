// The register combiner emulator on hand-built D3DPIXELSHADERDEFs: decoding,
// the CPU reference and the GLSL translation.

#include "ShaderCheck.h"
#include "xgfx/Combiners.h"
#include "xgfx/FixedFunction.h"
#include "xgfx/ShaderGen.h"
#include "xgfx/XboxD3D.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstring>

using namespace ma;
using namespace ma::xgfx;
using namespace ma::xgfx::combiners;

namespace {

// Registers and mappings of the combiner encoding (Combiners.h).
enum Reg : std::uint32_t {
    Zero = 0,
    C0 = 1,
    C1 = 2,
    Fog = 3,
    V0 = 4,
    V1 = 5,
    T0 = 8,
    T1 = 9,
    T2 = 10,
    T3 = 11,
    R0 = 12,
    R1 = 13
};
enum Map : std::uint32_t {
    Unsigned = 0,
    Invert = 1,
    Expand = 2,
    ExpandNeg = 3,
    Half = 4,
    HalfNeg = 5,
    Signed = 6,
    Neg = 7
};

constexpr std::uint32_t in(Reg r, bool alpha = false, Map m = Signed) {
    return r | (alpha ? 0x10u : 0u) | (static_cast<std::uint32_t>(m) << 5);
}
constexpr std::uint32_t one() {
    return in(Zero, false, Invert);
}
constexpr std::uint32_t inputs(std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d) {
    return (a << 24) | (b << 16) | (c << 8) | d;
}
// flags: 1 CD dot, 2 AB dot, 4 mux, scale/bias in bits 3-5 (1 bias, 2 x2, 3 x2 bias, 4 x4, 6 /2), 0x40 CD
// blue to alpha, 0x80 AB blue to alpha.
constexpr std::uint32_t outputs(Reg ab, Reg cd, Reg sum, std::uint32_t flags = 0) {
    return (flags << 12) | (static_cast<std::uint32_t>(sum) << 8) | (static_cast<std::uint32_t>(ab) << 4) |
           static_cast<std::uint32_t>(cd);
}

D3DPIXELSHADERDEF emptyDef(std::uint32_t stages) {
    D3DPIXELSHADERDEF d{};
    d.PSCombinerCount = stages | 0x100 | 0x1000 | 0x10000; // MSB mux, unique C0/C1
    d.PSTextureModes = 1 | (1 << 5) | (1 << 10) | (1 << 15);
    d.PSC0Mapping = 0xFFFFFFFF;
    d.PSC1Mapping = 0xFFFFFFFF;
    d.PSFinalCombinerConstants = 0x1FF;
    return d;
}

void expectNear4(const Float4& got, const Float4& want, float eps = 1e-5f) {
    for (std::size_t i = 0; i < 4; ++i)
        EXPECT_NEAR(got[i], want[i], eps) << "component " << i;
}

EvalInputs someInputs() {
    EvalInputs in;
    in.textures[0] = {0.2f, 0.4f, 0.6f, 0.25f};
    in.textures[1] = {1.0f, 0.5f, 0.0f, 0.75f};
    in.textures[2] = {0.0f, 0.25f, 1.0f, 0.5f};
    in.textures[3] = {0.5f, 0.5f, 0.5f, 1.0f};
    in.v0 = {0.5f, 1.0f, 0.25f, 1.0f};
    in.v1 = {0.1f, 0.2f, 0.3f, 0.0f};
    in.fog = {0.5f, 0.5f, 0.5f, 1.0f};
    return in;
}

} // namespace

TEST(Combiners, DecodesTheDefinition) {
    D3DPIXELSHADERDEF d = emptyDef(2);
    d.PSRGBInputs[1] = 0x12345678;
    d.PSAlphaOutputs[0] = 0xABC;
    d.PSFinalCombinerInputsABCD = 7;
    const Program p = fromDefinition(d);
    EXPECT_EQ(p.stageCount(), 2u);
    EXPECT_EQ(p.rgbInputs[1], 0x12345678u);
    EXPECT_EQ(p.alphaOutputs[0], 0xABCu);
    EXPECT_EQ(p.textureMode(3), kTexModeProject2D);

    // The same program through render states (SetPixelShader's copy).
    std::vector<std::uint32_t> rs(D3DRS_MAX, 0);
    std::memcpy(rs.data(), &d, 57 * 4);
    rs[D3DRS_PSTEXTUREMODES] = d.PSTextureModes;
    EXPECT_EQ(fromRenderStates(rs, d.PSFinalCombinerConstants), p);
}

TEST(Combiners, LerpStageAndLibraryFinalCombiner) {
    // r1 = t1; r0 = t0.a * r1 + (1 - t0.a) * t2 (the game's detail blend shape).
    D3DPIXELSHADERDEF d = emptyDef(2);
    d.PSRGBInputs[0] = inputs(in(T1), one(), 0, 0);
    d.PSAlphaInputs[0] = inputs(in(T1, true), one(), 0, 0);
    d.PSRGBOutputs[0] = outputs(R1, Zero, Zero);
    d.PSAlphaOutputs[0] = outputs(R1, Zero, Zero);
    d.PSRGBInputs[1] = inputs(in(T0, true, Unsigned), in(R1), in(T2), in(T0, true, Invert));
    d.PSAlphaInputs[1] = inputs(in(T0, true, Unsigned), in(R1, true), in(T2, true), in(T0, true, Invert));
    d.PSRGBOutputs[1] = outputs(Zero, Zero, R0);
    d.PSAlphaOutputs[1] = outputs(Zero, Zero, R0);
    const EvalInputs e = someInputs();
    const float a = e.textures[0][3];
    const Float4 lerp = {a * 1.0f + (1 - a) * 0.0f, a * 0.5f + (1 - a) * 0.25f, a * 0.0f + (1 - a) * 1.0f,
                         a * 0.75f + (1 - a) * 0.5f};
    const Program p = fromDefinition(d);
    // No fog, no specular: the colour is r0.
    expectNear4(evaluate(withLibraryFinalCombiner(p, false, false), e), lerp);
    // Specular: r0 + v1 (clamped), alpha r0.
    const Float4 spec = evaluate(withLibraryFinalCombiner(p, false, true), e);
    expectNear4(spec, {lerp[0] + 0.1f, lerp[1] + 0.2f, std::min(1.0f, lerp[2] + 0.3f), lerp[3]});
    // Fog: lerp(fog colour, r0, fog factor).
    EvalInputs fogged = e;
    fogged.fog = {0.0f, 1.0f, 0.0f, 0.25f};
    const Float4 f = evaluate(withLibraryFinalCombiner(p, true, false), fogged);
    expectNear4(f, {0.25f * lerp[0], 0.25f * lerp[1] + 0.75f, 0.25f * lerp[2], lerp[3]});
    // A program's own final combiner is kept.
    Program own = p;
    own.finalABCD = inputs(0, 0, 0, in(T3, false, Unsigned));
    own.finalEFG = inputs(0, 0, in(T3, true, Unsigned), 0);
    EXPECT_EQ(withLibraryFinalCombiner(own, true, true), own);
    expectNear4(evaluate(own, e), e.textures[3]);
}

TEST(Combiners, MappingsScaleBiasMuxDotAndBlueToAlpha) {
    const EvalInputs e = someInputs();
    auto run = [&](std::uint32_t rgbIn, std::uint32_t rgbOut, std::uint32_t alphaIn = 0,
                   std::uint32_t alphaOut = 0) {
        D3DPIXELSHADERDEF d = emptyDef(1);
        d.PSRGBInputs[0] = rgbIn;
        d.PSRGBOutputs[0] = rgbOut;
        d.PSAlphaInputs[0] = alphaIn;
        d.PSAlphaOutputs[0] = alphaOut;
        return evaluate(withLibraryFinalCombiner(fromDefinition(d), false, false), e);
    };
    // expand(t0) * 1 = 2 t0 - 1, clamped at 0 by the final output.
    expectNear4(run(inputs(in(T0, false, Expand), one(), 0, 0), outputs(R0, Zero, Zero)),
                {0.0f, 0.0f, 0.2f, 0.25f});
    // x2 with bias: (t1 - 0.5) * 2.
    expectNear4(run(inputs(in(T1), one(), 0, 0), outputs(R0, Zero, Zero, 3 << 3)), {1.0f, 0.0f, 0.0f, 0.25f});
    // /2: (t1 + t2) / 2 as AB + CD.
    expectNear4(run(inputs(in(T1), one(), in(T2), one()), outputs(Zero, Zero, R0, 6 << 3)),
                {0.5f, 0.375f, 0.5f, 0.25f});
    // Mux on r0.alpha (t0.a = 0.25 < 0.5): AB.
    expectNear4(run(inputs(in(T1), one(), in(T2), one()), outputs(Zero, Zero, R0, 4)),
                {1.0f, 0.5f, 0.0f, 0.25f});
    // Dot product AB = t0 . t1, replicated.
    const float dot = 0.2f * 1.0f + 0.4f * 0.5f + 0.6f * 0.0f;
    expectNear4(run(inputs(in(T0), in(T1), 0, 0), outputs(R0, Zero, Zero, 2)), {dot, dot, dot, 0.25f});
    // AB blue to alpha: r0.a = AB.b.
    expectNear4(run(inputs(in(T2), one(), 0, 0), outputs(R0, Zero, Zero, 0x80)), {0.0f, 0.25f, 1.0f, 1.0f});
    // Alpha portion: r0.a = 1 - t1.a, negative values clamp to 0 at the end.
    expectNear4(run(0, 0, inputs(in(T1, true, Invert), one(), 0, 0), outputs(R0, Zero, Zero)),
                {0, 0, 0, 0.25f});
    expectNear4(run(0, 0, inputs(in(T1, true, Neg), one(), 0, 0), outputs(R0, Zero, Zero)), {0, 0, 0, 0.0f});
}

TEST(Combiners, StageConstantsFollowUniqueC0) {
    EvalInputs e = someInputs();
    e.c0[0] = {1, 0, 0, 1};
    e.c0[1] = {0, 1, 0, 1};
    D3DPIXELSHADERDEF d = emptyDef(2);
    d.PSRGBInputs[1] = inputs(in(C0), one(), 0, 0);
    d.PSRGBOutputs[1] = outputs(R0, Zero, Zero);
    Program p = withLibraryFinalCombiner(fromDefinition(d), false, false);
    expectNear4(evaluate(p, e), {0, 1, 0, 0.25f});
    p.combinerCount &= ~0x1000u; // same C0 for every stage
    expectNear4(evaluate(p, e), {1, 0, 0, 0.25f});
}

TEST(Combiners, TextureModesFollowTheBoundTextures) {
    using render::TextureKind;
    D3DPIXELSHADERDEF d = emptyDef(1);
    d.PSTextureModes =
        kTexModeProject2D | (kTexModeCubeMap << 5) | (kTexModeNone << 10) | (kTexModePassThru << 15);
    const auto kinds = stageTextures(
        fromDefinition(d), {TextureKind::Cube, TextureKind::Tex2D, TextureKind::Tex2D, TextureKind::Tex2D});
    EXPECT_EQ(kinds[0], TextureKind::Cube);
    EXPECT_EQ(kinds[1], TextureKind::Tex2D);
    EXPECT_EQ(kinds[2], TextureKind::None);
    EXPECT_EQ(kinds[3], TextureKind::None);
}

TEST(Combiners, GlslCompilesForBothBackends) {
    D3DPIXELSHADERDEF d = emptyDef(4);
    d.PSTextureModes =
        kTexModeProject2D | (kTexModeCubeMap << 5) | (kTexModePassThru << 10) | (kTexModeClipPlane << 15);
    d.PSCompareMode = 0x5000;
    d.PSRGBInputs[0] = inputs(in(T0), in(T1, true, Expand), in(V0, false, HalfNeg), in(Fog, true, Unsigned));
    d.PSRGBOutputs[0] = outputs(R0, R1, Zero, 2 | (3 << 3));
    d.PSAlphaInputs[0] = inputs(in(T2, true), in(V1, false), in(C0, true), in(C1, true));
    d.PSAlphaOutputs[0] = outputs(Zero, Zero, R1, 4 | (1 << 3));
    d.PSRGBInputs[1] = inputs(in(R0), in(R1), in(T2), in(T3));
    d.PSRGBOutputs[1] = outputs(T2, V0, R0, 1 | 0xC0 | 4);
    d.PSRGBInputs[2] = inputs(in(R0, true, ExpandNeg), in(V1, false, Neg), 0, 0);
    d.PSRGBOutputs[2] = outputs(R0, Zero, Zero, 4 << 3);
    d.PSRGBInputs[3] = inputs(in(R0), one(), 0, 0);
    d.PSRGBOutputs[3] = outputs(R0, Zero, Zero, 6 << 3);
    d.PSFinalCombinerInputsABCD = inputs(in(Fog, true, Unsigned), in(Reg(14), false, Unsigned),
                                         in(Fog, false, Unsigned), in(Reg(15), false, Unsigned));
    d.PSFinalCombinerInputsEFG =
        inputs(in(R0, false, Invert), in(C0, false, Unsigned), in(R0, true, Unsigned), 0xE0);
    const Program p = fromDefinition(d);
    using render::TextureKind;
    const std::array<TextureKind, 4> kinds =
        stageTextures(p, {TextureKind::Tex2D, TextureKind::Cube, TextureKind::None, TextureKind::None});
    std::string error;
    const auto glsl = generateGlsl(p, kinds, &error);
    ASSERT_TRUE(glsl) << error;
    FixedVertexKey vk;
    vk.fvf = render::Fvf::XYZ | render::Fvf::Diffuse | render::Fvf::texCount(4);
    vk.stagesUsed = 0xF;
    PixelPart pp;
    pp.statements = *glsl;
    pp.applyFog = false;
    EXPECT_TRUE(
        ma::test::compilesForBothBackends(buildShader(fixedVertexPart(vk), pp, kinds, true, "combiners")));
}

TEST(Combiners, RejectsWhatCannotBeTranslated) {
    D3DPIXELSHADERDEF d = emptyDef(1);
    d.PSTextureModes = 6; // BUMPENVMAP
    std::string error;
    EXPECT_FALSE(generateGlsl(fromDefinition(d), {}, &error));
    d = emptyDef(1);
    d.PSRGBOutputs[0] = outputs(C0, Zero, Zero); // a constant is not writable
    EXPECT_FALSE(generateGlsl(fromDefinition(d), {}, &error));
    d = emptyDef(1);
    d.PSRGBInputs[0] = inputs(in(Reg(14)), one(), 0, 0); // V1+R0 outside the final combiner
    EXPECT_FALSE(generateGlsl(fromDefinition(d), {}, &error));
}
