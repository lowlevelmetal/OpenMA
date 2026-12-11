// The fixed-function shader generator: every vertex and pixel feature
// compiles for both backends, and the keys select what they should.

#include "ShaderCheck.h"
#include "xgfx/FixedFunction.h"
#include "xgfx/ShaderGen.h"
#include "xgfx/XboxD3D.h"

#include <gtest/gtest.h>

#include <format>

using namespace ma;
using namespace ma::xgfx;
namespace Fvf = render::Fvf;
using render::TextureKind;

namespace {

FixedPixelKey modulateTexture() {
    FixedPixelKey pk;
    pk.stages[0].colorOp = D3DTOP_MODULATE;
    pk.stages[0].colorArg1 = D3DTA_TEXTURE;
    pk.stages[0].colorArg2 = D3DTA_DIFFUSE;
    pk.stages[0].alphaOp = D3DTOP_SELECTARG1;
    pk.stages[0].alphaArg1 = D3DTA_TEXTURE;
    pk.stages[0].texture = TextureKind::Tex2D;
    return pk;
}

render::ShaderDesc build(const FixedVertexKey& vk, const FixedPixelKey& pk, bool flat = false) {
    std::array<TextureKind, 4> kinds{};
    for (std::uint32_t s = 0; s < 4; ++s)
        kinds[s] = pk.stages[s].texture;
    return buildShader(fixedVertexPart(vk), fixedPixelPart(pk), kinds, flat, "fixed");
}

} // namespace

TEST(FixedFunction, LightingWithEveryLightTypeCompiles) {
    FixedVertexKey vk;
    vk.fvf = Fvf::XYZ | Fvf::Normal | Fvf::Diffuse | Fvf::Specular | Fvf::texCount(1);
    vk.lighting = true;
    vk.specular = true;
    vk.normalizeNormals = true;
    vk.lights = {D3DLIGHT_DIRECTIONAL, D3DLIGHT_POINT, D3DLIGHT_SPOT,  D3DLIGHT_DIRECTIONAL,
                 D3DLIGHT_POINT,       D3DLIGHT_SPOT,  D3DLIGHT_POINT, D3DLIGHT_SPOT};
    vk.stagesUsed = 1;
    const VertexPart v = fixedVertexPart(vk);
    EXPECT_NE(v.statements.find("light 7 (spot)"), std::string::npos);
    EXPECT_NE(v.statements.find("normalize(xN)"), std::string::npos);
    EXPECT_NE(v.statements.find("vec4 mD = vDiffuse;"), std::string::npos); // COLOR1 with a diffuse colour
    EXPECT_TRUE(ma::test::compilesForBothBackends(build(vk, modulateTexture(), true)));

    // Without vertex colours the material is used, and no specular term.
    vk.fvf = Fvf::XYZ | Fvf::Normal;
    vk.specular = false;
    vk.localViewer = false;
    const VertexPart m = fixedVertexPart(vk);
    EXPECT_NE(m.statements.find("vec4 mD = xU.xVs[11];"), std::string::npos);
    EXPECT_EQ(m.statements.find("lSpecular +="), std::string::npos);
    EXPECT_TRUE(ma::test::compilesForBothBackends(build(vk, modulateTexture())));
}

TEST(FixedFunction, TexCoordGenerationAndTransformsCompile) {
    FixedVertexKey vk;
    vk.fvf = Fvf::XYZ | Fvf::Normal | Fvf::texCount(3) | Fvf::texCoordSize(0, 2) | Fvf::texCoordSize(1, 3) |
             Fvf::texCoordSize(2, 1);
    vk.stagesUsed = 0xF;
    vk.texCoordIndex = {0, 1 | D3DTSS_TCI_CAMERASPACEREFLECTIONVECTOR, 2 | D3DTSS_TCI_CAMERASPACENORMAL,
                        1 | D3DTSS_TCI_SPHEREMAP};
    vk.transformFlags = {D3DTTFF_COUNT2, D3DTTFF_COUNT3, D3DTTFF_COUNT4 | D3DTTFF_PROJECTED, D3DTTFF_DISABLE};
    vk.fogSource = FogSource::Radial;
    const VertexPart v = fixedVertexPart(vk);
    // 2D coordinates go through the matrix as (u, v, 1, 0).
    EXPECT_NE(v.statements.find("vec4(maInTexCoord0.xy, 1.0, 0.0)"), std::string::npos);
    EXPECT_NE(v.statements.find("vec3 xR = "), std::string::npos);
    EXPECT_NE(v.statements.find("xT2 = vec4(t.xyz, t[3]);"), std::string::npos);
    EXPECT_NE(v.statements.find("xFog = length(xEye);"), std::string::npos);
    FixedPixelKey pk;
    for (std::uint32_t s = 0; s < 4; ++s) {
        pk.stages[s].colorOp = D3DTOP_MODULATE;
        pk.stages[s].colorArg1 = D3DTA_TEXTURE;
        pk.stages[s].colorArg2 = D3DTA_CURRENT;
        pk.stages[s].alphaOp = D3DTOP_SELECTARG2;
        pk.stages[s].texture = s == 1 ? TextureKind::Cube : TextureKind::Tex2D;
    }
    EXPECT_TRUE(ma::test::compilesForBothBackends(build(vk, pk)));
}

TEST(FixedFunction, PretransformedVerticesSkipTransformAndLighting) {
    FixedVertexKey vk;
    vk.fvf = Fvf::XYZRHW | Fvf::Diffuse | Fvf::texCount(1);
    vk.lighting = true;
    vk.lights[0] = D3DLIGHT_DIRECTIONAL;
    vk.stagesUsed = 1;
    const VertexPart v = fixedVertexPart(vk);
    EXPECT_NE(v.statements.find("ma_rhwToClip"), std::string::npos);
    EXPECT_EQ(v.statements.find("lDiffuse"), std::string::npos);
    EXPECT_TRUE(ma::test::compilesForBothBackends(build(vk, modulateTexture())));
}

TEST(FixedFunction, EveryTextureOperationCompiles) {
    FixedVertexKey vk;
    vk.fvf = Fvf::XYZ | Fvf::Diffuse | Fvf::Specular | Fvf::texCount(2);
    vk.stagesUsed = 3;
    for (std::uint32_t op = D3DTOP_DISABLE + 1; op <= D3DTOP_LERP; ++op) {
        FixedPixelKey pk;
        for (std::uint32_t s = 0; s < 3; ++s) {
            StageKey& k = pk.stages[s];
            k.colorOp = static_cast<std::uint8_t>(op);
            k.colorArg0 = D3DTA_TFACTOR | D3DTA_COMPLEMENT;
            k.colorArg1 = s == 2 ? D3DTA_TEMP : D3DTA_TEXTURE;
            k.colorArg2 = D3DTA_CURRENT | D3DTA_ALPHAREPLICATE;
            k.alphaOp = static_cast<std::uint8_t>(s == 1 ? D3DTOP_DISABLE : op);
            k.alphaArg0 = D3DTA_SPECULAR;
            k.alphaArg1 = D3DTA_DIFFUSE;
            k.alphaArg2 = D3DTA_TEXTURE;
            k.resultArg = s == 0 ? D3DTA_TEMP : D3DTA_CURRENT;
            k.texture = s == 2 ? TextureKind::None : TextureKind::Tex2D;
        }
        pk.specular = (op & 1) != 0;
        EXPECT_TRUE(ma::test::compilesForBothBackends(build(vk, pk))) << "D3DTOP " << op;
    }
}

TEST(FixedFunction, ActiveStagesStopAtTheFirstDisable) {
    FixedPixelKey pk = modulateTexture();
    pk.stages[2].colorOp = D3DTOP_MODULATE;
    pk.stages[2].colorArg1 = D3DTA_TEXTURE;
    EXPECT_EQ(pk.stageEnd(), 1u);
    EXPECT_EQ(pk.stagesUsingTextures(), 1u);
    pk.stages[1].colorOp = D3DTOP_SELECTARG1;
    pk.stages[1].colorArg1 = D3DTA_DIFFUSE;
    pk.stages[1].alphaOp = D3DTOP_BLENDTEXTUREALPHA;
    EXPECT_EQ(pk.stageEnd(), 3u);
    EXPECT_EQ(pk.stagesUsingTextures(), 0b111u);
    const PixelPart p = fixedPixelPart(pk);
    EXPECT_EQ(p.statements.find("stage 3"), std::string::npos);
    EXPECT_TRUE(p.applyFog);
}

// With point sprites the D3D library's texture stages start at stage 3 (MA
// 0x00270ed0): the game's particles bind their texture and operations there
// and leave stages 0-2 as the previous draw set them.
TEST(FixedFunction, PointSpriteStagesStartAtStageThree) {
    FixedPixelKey pk = modulateTexture(); // stage 0: what an earlier draw left
    pk.stages[3] = pk.stages[0];
    pk.stages[3].colorOp = D3DTOP_MODULATE2X;
    pk.firstStage = kPointSpriteFirstStage;
    EXPECT_EQ(pk.stageEnd(), 4u);
    EXPECT_EQ(pk.stagesUsingTextures(), 0b1000u);
    const PixelPart p = fixedPixelPart(pk);
    EXPECT_EQ(p.statements.find("stage 0"), std::string::npos) << p.statements;
    EXPECT_NE(p.statements.find("stage 3"), std::string::npos) << p.statements;
    EXPECT_NE(p.statements.find("2.0 * x1.rgb * x2.rgb"), std::string::npos) << p.statements;
    // Stage 3 disabled: no stage runs, the diffuse colour is drawn.
    pk.stages[3].colorOp = D3DTOP_DISABLE;
    EXPECT_EQ(pk.stageEnd(), 3u);
    EXPECT_EQ(pk.stagesUsingTextures(), 0u);
    EXPECT_EQ(fixedPixelPart(pk).statements.find("stage"), std::string::npos);
    FixedVertexKey vk;
    vk.fvf = Fvf::XYZ | Fvf::Diffuse;
    vk.stagesUsed = 0b1000;
    pk.stages[3].colorOp = D3DTOP_MODULATE2X;
    pk.stages[3].texture = TextureKind::Tex2D;
    EXPECT_TRUE(ma::test::compilesForBothBackends(build(vk, pk)));
}

// The arguments each operation reads, as the D3D library maps them to
// combiner inputs (MA 0x00270ed0): only those count for a missing texture.
TEST(FixedFunction, OperationsReadTheArgumentsTheLibraryMaps) {
    constexpr std::uint8_t T = D3DTA_TEXTURE, C = D3DTA_CURRENT, D = D3DTA_DIFFUSE;
    EXPECT_TRUE(operationReadsTexture(D3DTOP_SELECTARG1, D, T, C, false));
    EXPECT_FALSE(operationReadsTexture(D3DTOP_SELECTARG1, T, C, T, false));
    EXPECT_TRUE(operationReadsTexture(D3DTOP_SELECTARG2, D, C, T, false));
    EXPECT_FALSE(operationReadsTexture(D3DTOP_SELECTARG2, T, T, C, false));
    EXPECT_FALSE(operationReadsTexture(D3DTOP_MODULATE2X, T, C, D, false));
    EXPECT_TRUE(operationReadsTexture(D3DTOP_MODULATE2X, D, C, T | D3DTA_COMPLEMENT, false));
    EXPECT_TRUE(operationReadsTexture(D3DTOP_LERP, T | D3DTA_ALPHAREPLICATE, C, D, false));
    EXPECT_TRUE(operationReadsTexture(D3DTOP_MULTIPLYADD, T, C, D, false));
    EXPECT_TRUE(operationReadsTexture(D3DTOP_BLENDTEXTUREALPHA, C, D, C, false));
    EXPECT_TRUE(operationReadsTexture(D3DTOP_BLENDTEXTUREALPHAPM, C, D, C, false));
    EXPECT_FALSE(operationReadsTexture(D3DTOP_BLENDFACTORALPHA, T, C, D, false));
    EXPECT_TRUE(operationReadsTexture(D3DTOP_PREMODULATE, D, C, D, true));
    EXPECT_FALSE(operationReadsTexture(D3DTOP_PREMODULATE, D, C, T, false));
    EXPECT_FALSE(operationReadsTexture(D3DTOP_DISABLE, T, T, T, true));
    EXPECT_FALSE(operationReadsTexture(D3DTOP_BUMPENVMAP, T, T, T, false));
}

// A stage reading a texture that is not set passes CURRENT on with the
// operation's scale (MA 0x00270e30, 0x00270ed0): Mission01's leaf cards,
// whose stages 1 and 3 an earlier draw left on without textures.
TEST(FixedFunction, StagesWithoutTheirTexturePassCurrentOn) {
    FixedPixelKey pk;
    auto set = [&](std::uint32_t s, std::uint8_t op, std::uint8_t a1, std::uint8_t a2, TextureKind t) {
        pk.stages[s].colorOp = pk.stages[s].alphaOp = op;
        pk.stages[s].colorArg1 = pk.stages[s].alphaArg1 = a1;
        pk.stages[s].colorArg2 = pk.stages[s].alphaArg2 = a2;
        pk.stages[s].texture = t;
    };
    set(0, D3DTOP_MODULATE2X, D3DTA_TEXTURE, D3DTA_DIFFUSE, TextureKind::Tex2D);
    set(1, D3DTOP_BLENDFACTORALPHA, D3DTA_TEXTURE, D3DTA_CURRENT, TextureKind::None);
    set(2, D3DTOP_MODULATE2X, D3DTA_CURRENT, D3DTA_DIFFUSE, TextureKind::None);
    set(3, D3DTOP_MODULATE2X, D3DTA_TEXTURE, D3DTA_DIFFUSE, TextureKind::None);
    EXPECT_EQ(pk.stagesUsingTextures(), 0b1011u);
    const std::string s = fixedPixelPart(pk).statements;
    EXPECT_EQ(s.find("maTex1"), std::string::npos) << s;
    EXPECT_EQ(s.find("maTex3"), std::string::npos) << s;
    EXPECT_EQ(s.find("vec4(1.0)"), std::string::npos) << s; // nothing reads white
    const auto stage = [&](int n) {
        const std::size_t b = s.find(std::format("// stage {}", n));
        return b == std::string::npos ? std::string() : s.substr(b, s.find("    }\n", b) - b);
    };
    EXPECT_NE(stage(1).find("vec3 rgb = pCur.rgb;"), std::string::npos) << stage(1);
    EXPECT_NE(stage(1).find("float alpha = pCur.a;"), std::string::npos) << stage(1);
    EXPECT_NE(stage(3).find("vec3 rgb = 2.0 * pCur.rgb;"), std::string::npos) << stage(3);
    EXPECT_NE(stage(3).find("float alpha = 2.0 * pCur.a;"), std::string::npos) << stage(3);
    // A stage whose texture is set reads it.
    EXPECT_NE(stage(0).find("2.0 * x1.rgb * x2.rgb"), std::string::npos) << stage(0);
    FixedVertexKey vk;
    vk.fvf = Fvf::XYZ | Fvf::Diffuse | Fvf::texCount(1);
    vk.stagesUsed = pk.stagesUsingTextures();
    EXPECT_TRUE(ma::test::compilesForBothBackends(build(vk, pk)));
}
