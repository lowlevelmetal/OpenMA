#include "xgfx/Combiners.h"

#include "xgfx/ShaderGen.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace ma::xgfx::combiners {

namespace {

using render::TextureKind;

constexpr std::uint32_t kRegZero = 0;
constexpr std::uint32_t kRegC0 = 1;
constexpr std::uint32_t kRegC1 = 2;
constexpr std::uint32_t kRegFog = 3;
constexpr std::uint32_t kRegV0 = 4;
constexpr std::uint32_t kRegV1 = 5;
constexpr std::uint32_t kRegT0 = 8;
constexpr std::uint32_t kRegR0 = 12;
constexpr std::uint32_t kRegR1 = 13;
constexpr std::uint32_t kRegV1R0Sum = 14;
constexpr std::uint32_t kRegEFProd = 15;

constexpr std::uint32_t kFlagCdDot = 0x01;
constexpr std::uint32_t kFlagAbDot = 0x02;
constexpr std::uint32_t kFlagMux = 0x04;
constexpr std::uint32_t kFlagCdBlueToAlpha = 0x40;
constexpr std::uint32_t kFlagAbBlueToAlpha = 0x80;

constexpr std::uint32_t kCountMuxMsb = 0x100;
constexpr std::uint32_t kCountUniqueC0 = 0x1000;
constexpr std::uint32_t kCountUniqueC1 = 0x10000;

constexpr std::uint32_t kFinalClampSum = 0x80;
constexpr std::uint32_t kFinalComplementV1 = 0x40;
constexpr std::uint32_t kFinalComplementR0 = 0x20;

// Scale and bias of an output word's bits 15-17 ((x + bias) * scale).
struct ScaleBias {
    float scale, bias;
};
ScaleBias scaleBias(std::uint32_t outputWord) {
    switch ((outputWord >> 15) & 7) {
    case 1:
        return {1.0f, -0.5f};
    case 2:
        return {2.0f, 0.0f};
    case 3:
        return {2.0f, -0.5f};
    case 4:
        return {4.0f, 0.0f};
    case 6:
        return {0.5f, 0.0f};
    default:
        return {1.0f, 0.0f};
    }
}

bool readable(std::uint32_t reg, bool final) {
    if (reg == kRegV1R0Sum || reg == kRegEFProd)
        return final;
    return reg <= kRegV1 || (reg >= kRegT0 && reg <= kRegR1);
}
bool writable(std::uint32_t reg) {
    return reg == kRegZero || reg == kRegV0 || reg == kRegV1 || (reg >= kRegT0 && reg <= kRegR1);
}

bool fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
    return false;
}

// --- GLSL pieces ---

std::string regName(std::uint32_t reg, std::uint32_t stage, const Program& p, bool final) {
    switch (reg) {
    case kRegZero:
        return "vec4(0.0)";
    case kRegC0:
        if (final)
            return "xU.xPs[17]";
        return std::format("xU.xPs[{}]", 1 + ((p.combinerCount & kCountUniqueC0) ? stage : 0));
    case kRegC1:
        if (final)
            return "xU.xPs[18]";
        return std::format("xU.xPs[{}]", 9 + ((p.combinerCount & kCountUniqueC1) ? stage : 0));
    case kRegFog:
        return "pFog";
    case kRegV0:
        return "pV0";
    case kRegV1:
        return "pV1";
    case kRegR0:
        return "pR0";
    case kRegR1:
        return "pR1";
    case kRegV1R0Sum:
        return "pV1R0";
    case kRegEFProd:
        return "pEF";
    default:
        return std::format("pT{}", reg - kRegT0);
    }
}

std::string mapped(const std::string& x, std::uint32_t mapping) {
    switch (mapping) {
    case 0:
        return std::format("max({}, 0.0)", x);
    case 1:
        return std::format("(1.0 - clamp({}, 0.0, 1.0))", x);
    case 2:
        return std::format("(2.0 * max({}, 0.0) - 1.0)", x);
    case 3:
        return std::format("(1.0 - 2.0 * max({}, 0.0))", x);
    case 4:
        return std::format("(max({}, 0.0) - 0.5)", x);
    case 5:
        return std::format("(0.5 - max({}, 0.0))", x);
    case 6:
        return x;
    default:
        return std::format("(-{})", x);
    }
}

// An input byte as a vec3 (RGB use) or float (alpha use).
std::string input(std::uint32_t byte, bool rgb, std::uint32_t stage, const Program& p, bool final) {
    const std::uint32_t reg = byte & 0xF;
    const bool alpha = (byte & 0x10) != 0;
    std::string x = regName(reg, stage, p, final);
    if (rgb)
        x += alpha ? ".aaa" : ".rgb";
    else
        x += alpha ? ".a" : ".b";
    return mapped(x, byte >> 5);
}

std::string sampleExpr(std::uint32_t stage, std::uint32_t mode, TextureKind kind) {
    if (kind == TextureKind::Cube)
        return std::format("texture(maTex{0}, xT{0}.xyz)", stage);
    if (kind == TextureKind::Tex2D)
        return std::format("texture(maTex{0}, ma_spriteCoord(xT{0}.xy / xT{0}.w * xU.xPs[{1}].xy))", stage,
                           PsConst::TexScale + static_cast<int>(stage));
    if (mode == kTexModePassThru)
        return std::format("clamp(xT{}, 0.0, 1.0)", stage);
    return "vec4(0.0)";
}

// --- CPU pieces ---

float mapValue(float x, std::uint32_t mapping) {
    switch (mapping) {
    case 0:
        return std::max(x, 0.0f);
    case 1:
        return 1.0f - std::clamp(x, 0.0f, 1.0f);
    case 2:
        return 2.0f * std::max(x, 0.0f) - 1.0f;
    case 3:
        return 1.0f - 2.0f * std::max(x, 0.0f);
    case 4:
        return std::max(x, 0.0f) - 0.5f;
    case 5:
        return 0.5f - std::max(x, 0.0f);
    case 6:
        return x;
    default:
        return -x;
    }
}

struct Regs {
    std::array<Float4, 16> r{};
};

Float4 readReg(const Regs& regs, std::uint32_t reg, std::uint32_t stage, const Program& p,
               const EvalInputs& in, bool final) {
    switch (reg) {
    case kRegZero:
        return {};
    case kRegC0:
        return final ? in.finalC0 : in.c0[(p.combinerCount & kCountUniqueC0) ? stage : 0];
    case kRegC1:
        return final ? in.finalC1 : in.c1[(p.combinerCount & kCountUniqueC1) ? stage : 0];
    default:
        return regs.r[reg];
    }
}

// The three components (RGB use) or one (alpha use, in [0]) of an input.
std::array<float, 3> inputValue(const Regs& regs, std::uint32_t byte, bool rgb, std::uint32_t stage,
                                const Program& p, const EvalInputs& in, bool final) {
    const Float4 v = readReg(regs, byte & 0xF, stage, p, in, final);
    const bool alpha = (byte & 0x10) != 0;
    std::array<float, 3> r{};
    for (int c = 0; c < 3; ++c) {
        const float x = rgb ? (alpha ? v[3] : v[static_cast<std::size_t>(c)]) : (alpha ? v[3] : v[2]);
        r[static_cast<std::size_t>(c)] = mapValue(x, byte >> 5);
    }
    return r;
}

} // namespace

Program fromDefinition(const D3DPIXELSHADERDEF& d) {
    Program p;
    for (int i = 0; i < 8; ++i) {
        p.rgbInputs[static_cast<std::size_t>(i)] = d.PSRGBInputs[i];
        p.alphaInputs[static_cast<std::size_t>(i)] = d.PSAlphaInputs[i];
        p.rgbOutputs[static_cast<std::size_t>(i)] = d.PSRGBOutputs[i];
        p.alphaOutputs[static_cast<std::size_t>(i)] = d.PSAlphaOutputs[i];
    }
    p.finalABCD = d.PSFinalCombinerInputsABCD;
    p.finalEFG = d.PSFinalCombinerInputsEFG;
    p.combinerCount = d.PSCombinerCount;
    p.textureModes = d.PSTextureModes;
    p.compareMode = d.PSCompareMode;
    p.dotMapping = d.PSDotMapping;
    p.inputTexture = d.PSInputTexture;
    p.finalConstants = d.PSFinalCombinerConstants;
    return p;
}

Program fromRenderStates(std::span<const std::uint32_t> rs, std::uint32_t finalConstants) {
    Program p;
    if (rs.size() < D3DRS_MAX)
        return p;
    for (std::size_t i = 0; i < 8; ++i) {
        p.alphaInputs[i] = rs[D3DRS_PSALPHAINPUTS0 + i];
        p.alphaOutputs[i] = rs[D3DRS_PSALPHAOUTPUTS0 + i];
        p.rgbInputs[i] = rs[D3DRS_PSRGBINPUTS0 + i];
        p.rgbOutputs[i] = rs[D3DRS_PSRGBOUTPUTS0 + i];
    }
    p.finalABCD = rs[D3DRS_PSFINALCOMBINERINPUTSABCD];
    p.finalEFG = rs[D3DRS_PSFINALCOMBINERINPUTSEFG];
    p.combinerCount = rs[D3DRS_PSCOMBINERCOUNT];
    p.textureModes = rs[D3DRS_PSTEXTUREMODES];
    p.compareMode = rs[D3DRS_PSCOMPAREMODE];
    p.dotMapping = rs[D3DRS_PSDOTMAPPING];
    p.inputTexture = rs[D3DRS_PSINPUTTEXTURE];
    p.finalConstants = finalConstants;
    return p;
}

Program withLibraryFinalCombiner(Program p, bool fog, bool specular) {
    if (p.finalABCD != 0 || p.finalEFG != 0)
        return p;
    // D3D library 0x0026dcb0: B (or D) is R0, or V1+R0 with specular.
    if (fog)
        p.finalABCD = 0x130C0300u + (specular ? 0x20000u : 0u);
    else
        p.finalABCD = 0x0000000Cu + (specular ? 2u : 0u);
    p.finalEFG = 0x00001C80u;
    return p;
}

std::array<TextureKind, 4> stageTextures(const Program& p, const std::array<TextureKind, 4>& bound) {
    std::array<TextureKind, 4> kinds{};
    for (std::uint32_t s = 0; s < 4; ++s) {
        switch (p.textureMode(s)) {
        case kTexModeProject2D:
        case kTexModeProject3D:
        case kTexModeCubeMap:
            kinds[s] = bound[s] == TextureKind::Cube ? TextureKind::Cube : TextureKind::Tex2D;
            break;
        default:
            kinds[s] = TextureKind::None;
            break;
        }
    }
    return kinds;
}

std::optional<std::string> generateGlsl(const Program& p, const std::array<TextureKind, 4>& textures,
                                        std::string* error) {
    const std::uint32_t stages = p.stageCount();
    if (stages > 8) {
        fail(error, std::format("{} combiner stages", stages));
        return std::nullopt;
    }
    std::string s;
    // Texture stages.
    for (std::uint32_t t = 0; t < 4; ++t) {
        const std::uint32_t mode = p.textureMode(t);
        if (mode > kTexModeClipPlane) {
            fail(error, std::format("texture mode {} on stage {} is not supported", mode, t));
            return std::nullopt;
        }
        if (mode == kTexModeClipPlane) {
            // Discards where a coordinate is negative (or, with its compare
            // bit set, not negative).
            for (int c = 0; c < 4; ++c) {
                const bool ge = (p.compareMode >> (t * 4 + static_cast<std::uint32_t>(c))) & 1;
                s += std::format("    if (xT{}.{} {} 0.0) discard;\n", t, "xyzw"[c], ge ? ">=" : "<");
            }
        }
        s += std::format("    vec4 pT{} = {};\n", t,
                         mode == kTexModeNone ? "vec4(0.0)" : sampleExpr(t, mode, textures[t]));
    }
    s += "    vec4 pV0 = xD0;\n    vec4 pV1 = xD1;\n";
    s += "    vec4 pR0 = vec4(0.0, 0.0, 0.0, pT0.a);\n    vec4 pR1 = vec4(0.0);\n";
    s += "    vec4 pFog = vec4(maFixed.fogColor.rgb, ma_fogFactor(xFog));\n";

    for (std::uint32_t st = 0; st < stages; ++st) {
        const std::uint32_t rgbIn = p.rgbInputs[st], alphaIn = p.alphaInputs[st];
        const std::uint32_t rgbOut = p.rgbOutputs[st], alphaOut = p.alphaOutputs[st];
        for (std::uint32_t word : {rgbIn, alphaIn})
            for (int sh = 0; sh < 32; sh += 8)
                if (!readable((word >> sh) & 0xF, false)) {
                    fail(error, std::format("stage {} reads register {}", st, (word >> sh) & 0xF));
                    return std::nullopt;
                }
        for (std::uint32_t word : {rgbOut, alphaOut})
            for (int sh = 0; sh < 12; sh += 4)
                if (!writable((word >> sh) & 0xF)) {
                    fail(error, std::format("stage {} writes register {}", st, (word >> sh) & 0xF));
                    return std::nullopt;
                }
        s += std::format("    // stage {}\n    {{\n", st);
        const char* names = "ABCD";
        for (int k = 0; k < 4; ++k) {
            const std::uint32_t sh = static_cast<std::uint32_t>(24 - 8 * k);
            s += std::format("        vec3 c{} = {};\n", names[k],
                             input((rgbIn >> sh) & 0xFF, true, st, p, false));
            s += std::format("        float a{} = {};\n", names[k],
                             input((alphaIn >> sh) & 0xFF, false, st, p, false));
        }
        const std::uint32_t rf = rgbOut >> 12, af = alphaOut >> 12;
        const char* sel =
            (p.combinerCount & kCountMuxMsb) ? "pR0.a >= 0.5" : "(int(pR0.a * 255.0 + 0.5) & 1) != 0";
        s += std::format("        vec3 cAB = {};\n", (rf & kFlagAbDot) ? "vec3(dot(cA, cB))" : "cA * cB");
        s += std::format("        vec3 cCD = {};\n", (rf & kFlagCdDot) ? "vec3(dot(cC, cD))" : "cC * cD");
        s += (rf & kFlagMux) ? std::format("        vec3 cSum = ({}) ? cCD : cAB;\n", sel)
                             : std::string("        vec3 cSum = cAB + cCD;\n");
        s += "        float aAB = aA * aB;\n        float aCD = aC * aD;\n";
        s += (af & kFlagMux) ? std::format("        float aSum = ({}) ? aCD : aAB;\n", sel)
                             : std::string("        float aSum = aAB + aCD;\n");
        const ScaleBias rs = scaleBias(rgbOut), as = scaleBias(alphaOut);
        for (const char* v : {"cAB", "cCD", "cSum"})
            s += std::format("        {0} = clamp(({0} + {1:.1f}) * {2:.1f}, -1.0, 1.0);\n", v, rs.bias,
                             rs.scale);
        for (const char* v : {"aAB", "aCD", "aSum"})
            s += std::format("        {0} = clamp(({0} + {1:.1f}) * {2:.1f}, -1.0, 1.0);\n", v, as.bias,
                             as.scale);
        const std::uint32_t rgbDst[3] = {rgbOut & 0xF, (rgbOut >> 4) & 0xF, (rgbOut >> 8) & 0xF};
        const std::uint32_t alphaDst[3] = {alphaOut & 0xF, (alphaOut >> 4) & 0xF, (alphaOut >> 8) & 0xF};
        const char* rgbVal[3] = {"cCD", "cAB", "cSum"};
        const char* alphaVal[3] = {"aCD", "aAB", "aSum"};
        for (int k = 0; k < 3; ++k)
            if (rgbDst[k])
                s += std::format("        {}.rgb = {};\n", regName(rgbDst[k], st, p, false), rgbVal[k]);
        for (int k = 0; k < 3; ++k)
            if (alphaDst[k])
                s += std::format("        {}.a = {};\n", regName(alphaDst[k], st, p, false), alphaVal[k]);
        if ((rf & kFlagCdBlueToAlpha) && rgbDst[0])
            s += std::format("        {}.a = cCD.b;\n", regName(rgbDst[0], st, p, false));
        if ((rf & kFlagAbBlueToAlpha) && rgbDst[1])
            s += std::format("        {}.a = cAB.b;\n", regName(rgbDst[1], st, p, false));
        s += "    }\n";
    }

    // Final combiner.
    const std::uint32_t abcd = p.finalABCD, efg = p.finalEFG;
    for (std::uint32_t word : {abcd, efg & 0xFFFFFF00u})
        for (int sh = 0; sh < 32; sh += 8)
            if (!readable((word >> sh) & 0xF, true)) {
                fail(error, std::format("the final combiner reads register {}", (word >> sh) & 0xF));
                return std::nullopt;
            }
    s += "    // final combiner\n    {\n";
    const std::string compV1 = (efg & kFinalComplementV1) ? "(1.0 - clamp(pV1.rgb, 0.0, 1.0))" : "pV1.rgb";
    const std::string compR0 = (efg & kFinalComplementR0) ? "(1.0 - clamp(pR0.rgb, 0.0, 1.0))" : "pR0.rgb";
    s += std::format("        vec3 sum = {} + {};\n", compV1, compR0);
    if (efg & kFinalClampSum)
        s += "        sum = clamp(sum, 0.0, 1.0);\n";
    s += "        vec4 pV1R0 = vec4(sum, 0.0);\n";
    s += "        vec4 pEF = vec4(0.0);\n";
    s += std::format("        vec3 fE = {};\n", input((efg >> 24) & 0xFF, true, 0, p, true));
    s += std::format("        vec3 fF = {};\n", input((efg >> 16) & 0xFF, true, 0, p, true));
    s += "        pEF = vec4(fE * fF, 0.0);\n";
    const char* names = "ABCD";
    for (int k = 0; k < 4; ++k)
        s += std::format("        vec3 f{} = {};\n", names[k],
                         input((abcd >> (24 - 8 * k)) & 0xFF, true, 0, p, true));
    s += std::format("        float fG = {};\n", input((efg >> 8) & 0xFF, false, 0, p, true));
    s += "        xOut = clamp(vec4(fA * fB + (1.0 - fA) * fC + fD, fG), 0.0, 1.0);\n    }\n";
    return s;
}

Float4 evaluate(const Program& p, const EvalInputs& in) {
    Regs regs;
    for (std::size_t t = 0; t < 4; ++t)
        regs.r[kRegT0 + t] = in.textures[t];
    regs.r[kRegV0] = in.v0;
    regs.r[kRegV1] = in.v1;
    regs.r[kRegFog] = in.fog;
    regs.r[kRegR0] = {0.0f, 0.0f, 0.0f, in.textures[0][3]};
    regs.r[kRegR1] = {};
    const std::uint32_t stages = std::min<std::uint32_t>(p.stageCount(), 8);
    for (std::uint32_t st = 0; st < stages; ++st) {
        const std::uint32_t rgbIn = p.rgbInputs[st], alphaIn = p.alphaInputs[st];
        const std::uint32_t rgbOut = p.rgbOutputs[st], alphaOut = p.alphaOutputs[st];
        std::array<std::array<float, 3>, 4> c{};
        std::array<float, 4> a{};
        for (int k = 0; k < 4; ++k) {
            const std::uint32_t sh = static_cast<std::uint32_t>(24 - 8 * k);
            c[static_cast<std::size_t>(k)] = inputValue(regs, (rgbIn >> sh) & 0xFF, true, st, p, in, false);
            a[static_cast<std::size_t>(k)] =
                inputValue(regs, (alphaIn >> sh) & 0xFF, false, st, p, in, false)[0];
        }
        const std::uint32_t rf = rgbOut >> 12, af = alphaOut >> 12;
        const float r0a = regs.r[kRegR0][3];
        const bool sel =
            (p.combinerCount & kCountMuxMsb) ? r0a >= 0.5f : (static_cast<int>(r0a * 255.0f + 0.5f) & 1) != 0;
        auto prod = [](const std::array<float, 3>& x, const std::array<float, 3>& y, bool dot) {
            std::array<float, 3> r{};
            if (dot) {
                const float d = x[0] * y[0] + x[1] * y[1] + x[2] * y[2];
                r = {d, d, d};
            } else {
                for (std::size_t k = 0; k < 3; ++k)
                    r[k] = x[k] * y[k];
            }
            return r;
        };
        std::array<float, 3> cab = prod(c[0], c[1], rf & kFlagAbDot), ccd = prod(c[2], c[3], rf & kFlagCdDot),
                             csum{};
        for (std::size_t k = 0; k < 3; ++k)
            csum[k] = (rf & kFlagMux) ? (sel ? ccd[k] : cab[k]) : cab[k] + ccd[k];
        float aab = a[0] * a[1], acd = a[2] * a[3];
        float asum = (af & kFlagMux) ? (sel ? acd : aab) : aab + acd;
        const ScaleBias rs = scaleBias(rgbOut), as = scaleBias(alphaOut);
        auto fix = [](float x, ScaleBias sb) { return std::clamp((x + sb.bias) * sb.scale, -1.0f, 1.0f); };
        for (auto* v : {&cab, &ccd, &csum})
            for (float& x : *v)
                x = fix(x, rs);
        aab = fix(aab, as);
        acd = fix(acd, as);
        asum = fix(asum, as);
        const std::uint32_t rgbDst[3] = {rgbOut & 0xF, (rgbOut >> 4) & 0xF, (rgbOut >> 8) & 0xF};
        const std::uint32_t alphaDst[3] = {alphaOut & 0xF, (alphaOut >> 4) & 0xF, (alphaOut >> 8) & 0xF};
        const std::array<float, 3>* rgbVal[3] = {&ccd, &cab, &csum};
        const float alphaVal[3] = {acd, aab, asum};
        for (int k = 0; k < 3; ++k)
            if (rgbDst[k])
                for (std::size_t ch = 0; ch < 3; ++ch)
                    regs.r[rgbDst[k]][ch] = (*rgbVal[k])[ch];
        for (int k = 0; k < 3; ++k)
            if (alphaDst[k])
                regs.r[alphaDst[k]][3] = alphaVal[k];
        if ((rf & kFlagCdBlueToAlpha) && rgbDst[0])
            regs.r[rgbDst[0]][3] = ccd[2];
        if ((rf & kFlagAbBlueToAlpha) && rgbDst[1])
            regs.r[rgbDst[1]][3] = cab[2];
    }
    // Final combiner.
    const std::uint32_t abcd = p.finalABCD, efg = p.finalEFG;
    Float4 sum{};
    for (std::size_t k = 0; k < 3; ++k) {
        const float v1 = regs.r[kRegV1][k], r0 = regs.r[kRegR0][k];
        sum[k] = ((efg & kFinalComplementV1) ? 1.0f - std::clamp(v1, 0.0f, 1.0f) : v1) +
                 ((efg & kFinalComplementR0) ? 1.0f - std::clamp(r0, 0.0f, 1.0f) : r0);
        if (efg & kFinalClampSum)
            sum[k] = std::clamp(sum[k], 0.0f, 1.0f);
    }
    regs.r[kRegV1R0Sum] = sum;
    regs.r[kRegEFProd] = {};
    const auto fe = inputValue(regs, (efg >> 24) & 0xFF, true, 0, p, in, true);
    const auto ff = inputValue(regs, (efg >> 16) & 0xFF, true, 0, p, in, true);
    regs.r[kRegEFProd] = {fe[0] * ff[0], fe[1] * ff[1], fe[2] * ff[2], 0.0f};
    std::array<std::array<float, 3>, 4> f{};
    for (int k = 0; k < 4; ++k)
        f[static_cast<std::size_t>(k)] =
            inputValue(regs, (abcd >> (24 - 8 * k)) & 0xFF, true, 0, p, in, true);
    const float g = inputValue(regs, (efg >> 8) & 0xFF, false, 0, p, in, true)[0];
    Float4 out{};
    for (std::size_t k = 0; k < 3; ++k)
        out[k] = std::clamp(f[0][k] * f[1][k] + (1.0f - f[0][k]) * f[2][k] + f[3][k], 0.0f, 1.0f);
    out[3] = std::clamp(g, 0.0f, 1.0f);
    return out;
}

Float4 colorToFloat4(D3DCOLOR c) {
    return {static_cast<float>((c >> 16) & 0xFF) / 255.0f, static_cast<float>((c >> 8) & 0xFF) / 255.0f,
            static_cast<float>(c & 0xFF) / 255.0f, static_cast<float>(c >> 24) / 255.0f};
}

} // namespace ma::xgfx::combiners
