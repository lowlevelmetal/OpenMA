// The game's embedded shaders, read from the user's executable
// (OPENMA_GAME_DATA): all 14 vertex programs decode, re-encode to the same
// words, end with the XDK's screen-space epilogue and translate to GLSL that
// compiles for both backends; both declarations bind; the four register
// combiner programs translate and compute the detail blend render.md 7
// describes.

#include "ShaderCheck.h"
#include "TestData.h"
#include "xgfx/Combiners.h"
#include "xgfx/EmbeddedShaders.h"
#include "xgfx/FixedFunction.h"
#include "xgfx/ShaderGen.h"
#include "xgfx/VertexDeclaration.h"
#include "xgfx/Xbe.h"

#include <gtest/gtest.h>

#include <format>
#include <optional>

using namespace ma;
using namespace ma::xgfx;

namespace {

const XbeImage* gameXbe() {
    static const std::optional<XbeImage> xbe = []() -> std::optional<XbeImage> {
        const auto* gd = ma::test::gameData();
        if (!gd || gd->isImage)
            return std::nullopt;
        const auto path = XbeImage::findGameXbe(gd->path);
        if (!path)
            return std::nullopt;
        return XbeImage::load(*path);
    }();
    return xbe ? &*xbe : nullptr;
}

#define REQUIRE_XBE()                                                                                        \
    MA_REQUIRE_GAME_DATA();                                                                                  \
    if (!gameXbe())                                                                                          \
        GTEST_SKIP()                                                                                         \
            << "needs OPENMA_GAME_DATA to be a folder holding default.bak or default.xbe (disc images "      \
               "need the vfs module)";

FixedPixelKey diffuseOnly() {
    FixedPixelKey pk;
    pk.stages[0].colorOp = D3DTOP_MODULATE;
    pk.stages[0].colorArg1 = D3DTA_TEXTURE;
    pk.stages[0].colorArg2 = D3DTA_DIFFUSE;
    pk.stages[0].alphaOp = D3DTOP_MODULATE;
    pk.stages[0].alphaArg1 = D3DTA_TEXTURE;
    pk.stages[0].alphaArg2 = D3DTA_DIFFUSE;
    pk.stages[0].texture = render::TextureKind::Tex2D;
    return pk;
}

} // namespace

TEST(RetailShaders, AllFourteenVertexProgramsTranslate) {
    REQUIRE_XBE();
    const XbeImage& xbe = *gameXbe();
    for (const EmbeddedVertexProgram& e : kEmbeddedVertexPrograms) {
        SCOPED_TRACE(std::format("program 0x{:08x} ({})", e.address, e.use));
        std::string error;
        const auto words = loadEmbeddedVertexProgramWords(xbe, e.address, &error);
        ASSERT_TRUE(words) << error;
        const auto program = nv2a::parseVertexProgram(std::span<const std::uint32_t>(*words), &error);
        ASSERT_TRUE(program) << error;
        ASSERT_EQ(program->instructions.size(), e.instructions);
        // Every field of every word is understood: decoding and encoding
        // gives the same words back.
        for (std::size_t n = 0; n < program->instructions.size(); ++n) {
            const nv2a::Words w{(*words)[1 + n * 4], (*words)[2 + n * 4], (*words)[3 + n * 4],
                                (*words)[4 + n * 4]};
            EXPECT_EQ(nv2a::encodeInstruction(program->instructions[n]), w) << "instruction " << n;
        }
        // The screen-space epilogue: oPos.xyz through c[-38] and c[-37].
        const std::string text = nv2a::disassemble(*program);
        EXPECT_NE(text.find("mul oPos.xyz, r12, c-38 + rcc r1.x, r12.wwww"), std::string::npos) << text;
        EXPECT_NE(text.find("mad oPos.xyz, r12, r1.xxxx, c-37"), std::string::npos) << text;

        const auto glsl = nv2a::translateToGlsl(*program, &error);
        ASSERT_TRUE(glsl) << error;
        EXPECT_NE(glsl->outputsWritten & (1u << nv2a::Out::Pos), 0u);
        // FVF programs read v0 (position), v2 (normal), v9 (texture 0).
        const auto binding = bindFvf(render::Fvf::XYZ | render::Fvf::Normal | render::Fvf::texCount(1));
        ASSERT_TRUE(binding);
        const auto desc = buildShader(vertexProgramPart(*glsl, *binding), fixedPixelPart(diffuseOnly()),
                                      {render::TextureKind::Tex2D}, false, "retail");
        EXPECT_TRUE(ma::test::compilesForBothBackends(desc));
    }
}

TEST(RetailShaders, ParticleProgramComputesPointSizes) {
    // 0x00345cb0 (render.md parity: oPts = size * c4.x / w, oFog = w, oD0 = v2).
    REQUIRE_XBE();
    std::string error;
    const auto program = loadEmbeddedVertexProgram(*gameXbe(), 0x00345cb0, &error);
    ASSERT_TRUE(program) << error;
    nv2a::ExecutionState st;
    st.inputs[0] = {1.0f, 2.0f, 10.0f, 1.0f};
    st.inputs[1] = {0.5f, 0.0f, 0.0f, 1.0f};
    st.inputs[2] = {0.25f, 0.5f, 0.75f, 1.0f};
    // c0..c3: an identity "view-projection" with w = z.
    const float rows[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 1, 0}};
    for (int r = 0; r < 4; ++r)
        st.constants[static_cast<std::size_t>(96 + r)] = {rows[r][0], rows[r][1], rows[r][2], rows[r][3]};
    st.constants[96 + 4] = {480.0f, 0, 0, 1};
    st.constants[96 - 38] = {320, -240, 16777215.0f, 1};
    st.constants[96 - 37] = {320, 240, 0, 0};
    nv2a::execute(*program, st);
    EXPECT_FLOAT_EQ(st.outputs[nv2a::Out::Pts][0], 0.5f * 480.0f / 10.0f);
    EXPECT_FLOAT_EQ(st.outputs[nv2a::Out::Fog][0], 10.0f);
    EXPECT_EQ(st.outputs[nv2a::Out::D0], st.inputs[2]);
}

TEST(RetailShaders, DeclarationsBind) {
    REQUIRE_XBE();
    for (std::uint32_t address : kEmbeddedDeclarations) {
        SCOPED_TRACE(std::format("declaration 0x{:08x}", address));
        std::string error;
        const auto tokens = loadEmbeddedDeclaration(*gameXbe(), address, &error);
        ASSERT_TRUE(tokens) << error;
        const auto decl = parseVertexDeclaration(*tokens, &error);
        ASSERT_TRUE(decl) << error;
        const auto binding = bindDeclaration(*decl, &error);
        ASSERT_TRUE(binding) << error;
        EXPECT_EQ(binding->slot[0], static_cast<int>(render::VertexSemantic::Position));
    }
}

TEST(RetailShaders, DetailBlendPixelShadersTranslateAndBlend) {
    REQUIRE_XBE();
    for (const EmbeddedPixelShader& e : kEmbeddedPixelShaders) {
        SCOPED_TRACE(std::format("pixel shader 0x{:08x} ({})", e.address, e.use));
        std::string error;
        const auto def = loadEmbeddedPixelShader(*gameXbe(), e.address, &error);
        ASSERT_TRUE(def) << error;
        // No final combiner of their own: the library's adds fog.
        EXPECT_EQ(def->PSFinalCombinerInputsABCD, 0u);
        EXPECT_EQ(def->PSFinalCombinerInputsEFG, 0u);
        const combiners::Program p =
            combiners::withLibraryFinalCombiner(combiners::fromDefinition(*def), true, false);
        const auto kinds =
            combiners::stageTextures(p, {render::TextureKind::Tex2D, render::TextureKind::Tex2D,
                                         render::TextureKind::Tex2D, render::TextureKind::Tex2D});
        const auto glsl = combiners::generateGlsl(p, kinds, &error);
        ASSERT_TRUE(glsl) << error;
        FixedVertexKey vk;
        vk.fvf = render::Fvf::XYZ | render::Fvf::Diffuse | render::Fvf::texCount(4);
        vk.stagesUsed = 0xF;
        PixelPart pp;
        pp.statements = *glsl;
        pp.applyFog = false;
        EXPECT_TRUE(
            ma::test::compilesForBothBackends(buildShader(fixedVertexPart(vk), pp, kinds, false, "retail")));

        // Every program starts with r1 = t1, r0 = lerp(t2, r1, t0.a) (render.md 7)
        // and ends by doubling a product with the diffuse colour. With the
        // detail blend level c0.a = 1 and no fourth texture term, the default
        // program gives 2 * v0 * lerp(t2, t1, t0.a).
        if (e.address == 0x00345e68) {
            combiners::EvalInputs in;
            in.textures[0] = {0.0f, 0.0f, 0.0f, 0.25f};
            in.textures[1] = {0.8f, 0.4f, 0.0f, 1.0f};
            in.textures[2] = {0.0f, 0.4f, 0.8f, 1.0f};
            in.v0 = {0.5f, 0.5f, 0.5f, 1.0f};
            in.c0[2] = {0, 0, 0, 1};
            in.fog = {0, 0, 0, 1}; // fog factor 1: no fog
            const auto out = combiners::evaluate(p, in);
            for (std::size_t c = 0; c < 3; ++c) {
                const float lerp = 0.25f * in.textures[1][c] + 0.75f * in.textures[2][c];
                EXPECT_NEAR(out[c], 2.0f * 0.5f * lerp, 1e-5f) << c;
            }
        }
    }
}
