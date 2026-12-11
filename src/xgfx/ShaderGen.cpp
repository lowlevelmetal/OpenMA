#include "xgfx/ShaderGen.h"

#include "xgfx/StateMapping.h"
#include "xgfx/VertexDeclaration.h"
#include "xgfx/VertexProgram.h"

#include <format>

namespace ma::xgfx {

namespace {

std::string userBlock(int constantCount) {
    return std::format("USER_BLOCK {{\n    vec4 xPs[{}];\n    vec4 xVs[{}];\n}} xU;\n", PsConst::Count,
                       constantCount);
}

std::string varyings(const char* direction, bool flat) {
    const char* q = flat ? "flat " : "";
    return std::format("{1}{0}(0) vec4 xD0;\n{1}{0}(1) vec4 xD1;\n{0}(2) vec4 xT0;\n{0}(3) vec4 xT1;\n"
                       "{0}(4) vec4 xT2;\n{0}(5) vec4 xT3;\n{0}(6) float xFog;\n",
                       direction, q);
}

} // namespace

VertexPart vertexProgramPart(const nv2a::GlslProgram& program, const InputBinding& binding) {
    VertexPart v;
    v.constantCount = kProgramConstantCount;
    v.declarations = std::format("vec4 xC(int i) {{ return i >= 0 && i < {0} ? xU.xVs[i] : vec4(0.0); }}\n",
                                 kProgramConstantCount);
    v.declarations += nv2a::vertexProgramHelpersGlsl();
    std::string& s = v.statements;
    for (int r = 0; r < 16; ++r) {
        if (!(program.inputsRead & (1u << r)))
            continue;
        const int slot = binding.slot[static_cast<std::size_t>(r)];
        s += std::format("    vec4 v{} = {};\n", r,
                         slot >= 0 ? inputExpression(static_cast<render::VertexSemantic>(slot))
                                   : "vec4(0.0, 0.0, 0.0, 1.0)");
    }
    for (int r = 0; r < static_cast<int>(nv2a::kTempCount); ++r)
        s += std::format("    vec4 r{} = vec4(0.0);\n", r);
    for (const char* o :
         {"xOPos", "xOD0", "xOD1", "xOFog", "xOPts", "xOB0", "xOB1", "xOT0", "xOT1", "xOT2", "xOT3"})
        s += std::format("    vec4 {} = vec4(0.0, 0.0, 0.0, 1.0);\n", o);
    s += "    int xA0 = 0;\n";
    s += program.statements;
    s += std::format("    vec4 xScale = xU.xVs[{}];\n    vec4 xOffset = xU.xVs[{}];\n",
                     kViewportScaleConstant, kViewportOffsetConstant);
    s += "    xClip = vec4((xOPos.xyz - xOffset.xyz) / xScale.xyz * xOPos.w, xOPos.w);\n";
    s += "    xD0 = clamp(xOD0, 0.0, 1.0);\n    xD1 = clamp(xOD1, 0.0, 1.0);\n";
    s += "    xT0 = xOT0;\n    xT1 = xOT1;\n    xT2 = xOT2;\n    xT3 = xOT3;\n    xFog = xOFog.x;\n";
    // The point size in back-buffer pixels, held to the NV2A's largest point
    // (kMaxPointSize) before the scale to the target, so that the limit is
    // the same share of the screen at any resolution. oPts is used as the
    // program gives it: POINTSCALEENABLE's attenuation is the fixed
    // function's (inferred, NV2A; the particle program, MA 0x00345cb0, does
    // its own projection). Without oPts, the size is the point size
    // register's as the D3D library writes it (MA 0x0026d7f0): POINTSIZE,
    // clamped to POINTSIZE_MIN..POINTSIZE_MAX when POINTSCALEENABLE is off
    // (fixedState holds pointParams.z to kMaxPointSize).
    if (program.outputsWritten & (1u << nv2a::Out::Pts))
        s += std::format("    gl_PointSize = ma_pointSizePixels(clamp(xOPts.x, 0.0, {:.3f}));\n",
                         kMaxPointSize);
    else
        s += std::format(
            "    gl_PointSize = ma_pointSizePixels((maFixed.info.y & MA_FIXED_POINT_SCALE) != 0\n"
            "        ? min(maFixed.pointParams.x, {:.3f})\n"
            "        : clamp(maFixed.pointParams.x, maFixed.pointParams.y, maFixed.pointParams.z));\n",
            kMaxPointSize);
    return v;
}

render::ShaderDesc buildShader(const VertexPart& vertex, const PixelPart& pixel,
                               const std::array<render::TextureKind, 4>& textures, bool flat,
                               std::string debugName) {
    render::ShaderDesc d;
    const std::string block = userBlock(vertex.constantCount);
    d.vertexSource = block + varyings("OUT", flat) + vertex.declarations +
                     "void main() {\n    vec4 xClip;\n" + vertex.statements +
                     "    gl_Position = ma_finishPosition(xClip);\n}\n";
    std::string fs = block + varyings("IN", flat) + "layout(location = 0) out vec4 oColor;\n";
    fs += "void main() {\n    vec4 xOut;\n" + pixel.statements;
    fs += "    ma_alphaTest(xOut.a);\n";
    fs += pixel.applyFog ? "    oColor = ma_applyFog(xOut, xFog);\n" : "    oColor = xOut;\n";
    fs += "}\n";
    d.fragmentSource = std::move(fs);
    d.textures = textures;
    d.debugName = std::move(debugName);
    return d;
}

} // namespace ma::xgfx
