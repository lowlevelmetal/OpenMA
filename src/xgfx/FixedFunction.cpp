#include "xgfx/FixedFunction.h"

#include "xgfx/XboxD3D.h"

#include <format>

namespace ma::xgfx {

namespace {

using render::TextureKind;
using render::VertexSemantic;

std::string vs(int index) {
    return std::format("xU.xVs[{}]", index);
}

std::string mat4At(int index) {
    return std::format("mat4({}, {}, {}, {})", vs(index), vs(index + 1), vs(index + 2), vs(index + 3));
}

// The material colour a D3DMCS source selects (falls back to the material
// when the vertex lacks the colour, or COLORVERTEX is off).
std::string materialColor(std::uint8_t source, int materialIndex, const FixedVertexKey& k, bool hasDiffuse,
                          bool hasSpecular) {
    if (k.colorVertex && source == D3DMCS_COLOR1 && hasDiffuse)
        return "vDiffuse";
    if (k.colorVertex && source == D3DMCS_COLOR2 && hasSpecular)
        return "vSpecular";
    return vs(materialIndex);
}

std::uint32_t texCoordSize(std::uint32_t fvf, std::uint32_t set) {
    switch ((fvf >> (16 + set * 2)) & 3) {
    case 1:
        return 3;
    case 2:
        return 4;
    case 3:
        return 1;
    default:
        return 2;
    }
}

} // namespace

std::uint32_t FixedPixelKey::stageEnd() const {
    std::uint32_t n = firstStage;
    while (n < 4 && stages[n].colorOp != D3DTOP_DISABLE)
        ++n;
    return n;
}

// The arguments each operation reads are those the D3D library's texture-stage
// combiner setup (MA 0x00270ed0, its jump table at 0x00271448 indexed by the
// operation) maps to combiner inputs through MA 0x00270e30.
bool operationReadsTexture(std::uint8_t op, std::uint8_t arg0, std::uint8_t arg1, std::uint8_t arg2,
                           bool firstStage) {
    auto texture = [](std::uint8_t arg) { return (arg & D3DTA_SELECTMASK) == D3DTA_TEXTURE; };
    switch (op) {
    case D3DTOP_DISABLE:
    case D3DTOP_BUMPENVMAP:
    case D3DTOP_BUMPENVMAPLUMINANCE:
        return false; // CURRENT (the diffuse colour on the first stage) times 1
    case D3DTOP_SELECTARG1:
        return texture(arg1);
    case D3DTOP_SELECTARG2:
        return texture(arg2);
    case D3DTOP_BLENDTEXTUREALPHA:
    case D3DTOP_BLENDTEXTUREALPHAPM:
        return true; // the texture's alpha is the blend factor
    case D3DTOP_PREMODULATE:
        return firstStage || texture(arg1); // arg1 times the texture on the first stage, else arg1
    case D3DTOP_MULTIPLYADD:
    case D3DTOP_LERP:
        return texture(arg0) || texture(arg1) || texture(arg2);
    default:
        return texture(arg1) || texture(arg2);
    }
}

namespace {

bool stageReadsTexture(const StageKey& k, bool firstStage) {
    if (operationReadsTexture(k.colorOp, k.colorArg0, k.colorArg1, k.colorArg2, firstStage))
        return true;
    // DOTPRODUCT3 sets no alpha operation: its dot product is the alpha.
    return k.colorOp != D3DTOP_DOTPRODUCT3 &&
           operationReadsTexture(k.alphaOp, k.alphaArg0, k.alphaArg1, k.alphaArg2, firstStage);
}

} // namespace

std::uint8_t FixedPixelKey::stagesUsingTextures() const {
    std::uint8_t mask = 0;
    const std::uint32_t n = stageEnd();
    for (std::uint32_t s = firstStage; s < n; ++s)
        if (stageReadsTexture(stages[s], s == firstStage))
            mask |= static_cast<std::uint8_t>(1u << s);
    return mask;
}

VertexPart fixedVertexPart(const FixedVertexKey& k) {
    VertexPart v;
    v.constantCount = FfConst::Count;
    const auto layout = render::VertexLayout::fromFvf(k.fvf);
    const bool pre = layout && layout->pretransformed;
    auto has = [&](VertexSemantic s) { return layout && layout->find(s) != nullptr; };
    const bool hasNormal = has(VertexSemantic::Normal);
    const bool hasDiffuse = has(VertexSemantic::Diffuse);
    const bool hasSpecular = has(VertexSemantic::Specular);
    const std::uint32_t texCount =
        layout ? std::min<std::uint32_t>((k.fvf & render::Fvf::TexCountMask) >> render::Fvf::TexCountShift, 4)
               : 0;
    std::string& s = v.statements;
    s += "    vec3 xEye;\n    vec3 xN = vec3(0.0);\n";
    if (pre) {
        s += "    xClip = ma_rhwToClip(maInPosition);\n    xEye = vec3(0.0, 0.0, xClip.w);\n";
    } else {
        s += std::format("    vec4 eye = {} * vec4(maInPosition.xyz, 1.0);\n", mat4At(FfConst::WorldView));
        s += std::format("    xEye = eye.xyz;\n    xClip = {} * eye;\n", mat4At(FfConst::Projection));
        if (hasNormal) {
            s += std::format("    xN = mat3({}.xyz, {}.xyz, {}.xyz) * maInNormal;\n",
                             vs(FfConst::NormalMatrix), vs(FfConst::NormalMatrix + 1),
                             vs(FfConst::NormalMatrix + 2));
            if (k.normalizeNormals)
                s += "    if (dot(xN, xN) > 0.0) xN = normalize(xN);\n";
        }
    }
    s += std::format("    vec4 vDiffuse = {};\n", hasDiffuse ? "maInDiffuse" : "vec4(1.0)");
    s += std::format("    vec4 vSpecular = {};\n", hasSpecular ? "maInSpecular" : "vec4(0.0)");

    if (k.lighting && !pre) {
        s += std::format("    vec4 mD = {};\n", materialColor(k.diffuseSource, FfConst::MaterialDiffuse, k,
                                                              hasDiffuse, hasSpecular));
        s += std::format("    vec4 mA = {};\n", materialColor(k.ambientSource, FfConst::MaterialAmbient, k,
                                                              hasDiffuse, hasSpecular));
        s += std::format("    vec4 mS = {};\n", materialColor(k.specularSource, FfConst::MaterialSpecular, k,
                                                              hasDiffuse, hasSpecular));
        s += std::format("    vec4 mE = {};\n", materialColor(k.emissiveSource, FfConst::MaterialEmissive, k,
                                                              hasDiffuse, hasSpecular));
        s += "    vec3 lAmbient = vec3(0.0);\n    vec3 lDiffuse = vec3(0.0);\n    vec3 lSpecular = "
             "vec3(0.0);\n";
        // The vector to the viewer for the half vector: from the vertex to
        // the eye (D3DRS_LOCALVIEWER), else the viewer far along -z (inferred).
        if (k.specular)
            s +=
                k.localViewer
                    ? "    vec3 toViewer = dot(xEye, xEye) > 0.0 ? normalize(-xEye) : vec3(0.0, 0.0, -1.0);\n"
                    : "    vec3 toViewer = vec3(0.0, 0.0, -1.0);\n";
        for (std::uint32_t i = 0; i < kMaxActiveLights; ++i) {
            const std::uint8_t type = k.lights[i];
            if (type == 0)
                continue;
            const int b = FfConst::Lights + static_cast<int>(i) * FfConst::LightStride;
            s += std::format("    {{ // light {} ({})\n", i,
                             type == D3DLIGHT_DIRECTIONAL ? "directional"
                             : type == D3DLIGHT_POINT     ? "point"
                                                          : "spot");
            s += "        vec3 L;\n        float att = 1.0;\n";
            if (type == D3DLIGHT_DIRECTIONAL) {
                s += std::format("        L = -{}.xyz;\n", vs(b + 4));
            } else {
                // Attenuation 1 / (a0 + a1 d + a2 d^2) within the range,
                // nothing beyond it.
                s += std::format("        vec3 d = {}.xyz - xEye;\n        float dist = length(d);\n",
                                 vs(b + 3));
                s += "        L = dist > 0.0 ? d / dist : vec3(0.0);\n";
                s += std::format("        vec4 p = {};\n", vs(b + 5));
                s += std::format("        float a2 = {}.x;\n", vs(b + 6));
                s += "        float den = p.z + p.w * dist + a2 * dist * dist;\n";
                s += "        att = dist <= p.x ? (den != 0.0 ? 1.0 / den : 1.0) : 0.0;\n";
                if (type == D3DLIGHT_SPOT) {
                    // rho = -direction . L; full inside theta/2, none outside
                    // phi/2, ((rho - cos(phi/2)) / (cos(theta/2) - cos(phi/2)))^falloff between.
                    s += std::format("        float rho = dot(-{}.xyz, L);\n", vs(b + 4));
                    s += std::format("        vec4 cone = {};\n", vs(b + 6));
                    s += "        float spot = rho > cone.y ? 1.0 : (rho <= cone.z ? 0.0 : "
                         "pow((rho - cone.z) / (cone.y - cone.z), p.y));\n";
                    s += "        att *= spot;\n";
                }
            }
            s += std::format("        lAmbient += {}.rgb * att;\n", vs(b + 2));
            s += "        float nl = dot(xN, L);\n        if (nl > 0.0) {\n";
            s += std::format("            lDiffuse += {}.rgb * (nl * att);\n", vs(b));
            if (k.specular) {
                s += "            vec3 H = normalize(toViewer + L);\n";
                s += std::format("            float power = {}.x;\n", vs(FfConst::MaterialPower));
                s += "            float nh = max(dot(xN, H), 0.0);\n";
                s += std::format(
                    "            lSpecular += {}.rgb * ((power > 0.0 ? pow(nh, power) : 1.0) * att);\n",
                    vs(b + 1));
            }
            s += "        }\n    }\n";
        }
        s += std::format(
            "    xD0 = vec4(clamp(mE.rgb + mA.rgb * ({}.rgb + lAmbient) + mD.rgb * lDiffuse, 0.0, 1.0), "
            "clamp(mD.a, 0.0, 1.0));\n",
            vs(FfConst::Ambient));
        s += k.specular ? "    xD1 = vec4(clamp(mS.rgb * lSpecular, 0.0, 1.0), vSpecular.a);\n"
                        : "    xD1 = vec4(0.0, 0.0, 0.0, vSpecular.a);\n";
    } else {
        s += "    xD0 = clamp(vDiffuse, 0.0, 1.0);\n    xD1 = clamp(vSpecular, 0.0, 1.0);\n";
    }

    // Texture coordinates.
    bool needReflection = false;
    for (std::uint32_t st = 0; st < 4; ++st) {
        const std::uint32_t gen = k.texCoordIndex[st] & 0xFFFF0000u;
        if ((k.stagesUsed & (1u << st)) &&
            (gen == D3DTSS_TCI_CAMERASPACEREFLECTIONVECTOR || gen == D3DTSS_TCI_SPHEREMAP))
            needReflection = true;
    }
    if (needReflection) {
        // R = I - 2 (N.I) N, I the direction from the eye to the vertex
        // (along +z for a non-local viewer).
        s += "    vec3 nR = dot(xN, xN) > 0.0 ? normalize(xN) : vec3(0.0);\n";
        s += k.localViewer ? "    vec3 iR = dot(xEye, xEye) > 0.0 ? normalize(xEye) : vec3(0.0, 0.0, 1.0);\n"
                           : "    vec3 iR = vec3(0.0, 0.0, 1.0);\n";
        s += "    vec3 xR = iR - 2.0 * dot(nR, iR) * nR;\n";
    }
    for (std::uint32_t st = 0; st < 4; ++st) {
        const std::string out = std::format("xT{}", st);
        if (!(k.stagesUsed & (1u << st))) {
            s += std::format("    {} = vec4(0.0, 0.0, 0.0, 1.0);\n", out);
            continue;
        }
        const std::uint32_t index = k.texCoordIndex[st] & 0xFFFF;
        const std::uint32_t gen = k.texCoordIndex[st] & 0xFFFF0000u;
        const std::uint32_t count = k.transformFlags[st] & 0xFF;
        const bool projected = (k.transformFlags[st] & D3DTTFF_PROJECTED) != 0;
        // The coordinates as a 4-vector: generated ones (x, y, z, 1); a set of
        // n coordinates padded for the texture matrix with 1 after the last
        // and 0 beyond (D3D's rule; 2D coordinates are translated by the
        // matrix's third row), or with 0s and w = 1 untransformed.
        std::string in;
        switch (gen) {
        case D3DTSS_TCI_CAMERASPACENORMAL:
            in = "vec4(xN, 1.0)";
            break;
        case D3DTSS_TCI_CAMERASPACEPOSITION:
            in = "vec4(xEye, 1.0)";
            break;
        case D3DTSS_TCI_CAMERASPACEREFLECTIONVECTOR:
            in = "vec4(xR, 1.0)";
            break;
        case D3DTSS_TCI_SPHEREMAP:
            // OpenGL's sphere map turned to Direct3D's axes (inferred: Xbox-only).
            in = "vec4(xR.x / (2.0 * length(vec3(xR.xy, 1.0 - xR.z))) + 0.5, "
                 "-xR.y / (2.0 * length(vec3(xR.xy, 1.0 - xR.z))) + 0.5, 1.0, 0.0)";
            break;
        default: {
            if (index >= texCount) {
                in = "vec4(0.0, 0.0, 0.0, 1.0)";
                break;
            }
            const std::string t = std::format("maInTexCoord{}", index);
            const std::uint32_t n = texCoordSize(k.fvf, index);
            if (count > 0)
                in = n == 1   ? std::format("vec4({}.x, 1.0, 0.0, 0.0)", t)
                     : n == 2 ? std::format("vec4({}.xy, 1.0, 0.0)", t)
                     : n == 3 ? std::format("vec4({}.xyz, 1.0)", t)
                              : t;
            else
                in = n == 1   ? std::format("vec4({}.x, 0.0, 0.0, 1.0)", t)
                     : n == 2 ? std::format("vec4({}.xy, 0.0, 1.0)", t)
                              : std::format("vec4({}.xyz, 1.0)", t);
            break;
        }
        }
        if (count > 0) {
            s += std::format("    {{\n        vec4 t = {} * {};\n",
                             mat4At(FfConst::TextureMatrices + 4 * static_cast<int>(st)), in);
            if (projected)
                s += std::format("        {} = vec4(t.xyz, t[{}]);\n    }}\n", out,
                                 std::min<std::uint32_t>(count, 4) - 1);
            else
                s += std::format("        {} = vec4(t.xyz, 1.0);\n    }}\n", out);
        } else {
            s += std::format("    {} = {};\n", out, in);
        }
    }

    switch (k.fogSource) {
    case FogSource::Radial:
        s += "    xFog = length(xEye);\n";
        break;
    case FogSource::SpecularAlpha:
        s += std::format("    xFog = {};\n", hasSpecular ? "vSpecular.a" : "1.0");
        break;
    default:
        s += "    xFog = xEye.z;\n";
        break;
    }
    s += "    gl_PointSize = ma_pointSize(ma_inPointSize(), xEye);\n";
    return v;
}

namespace {

std::string argExpr(std::uint8_t arg, std::uint32_t stage) {
    std::string base;
    switch (arg & D3DTA_SELECTMASK) {
    case D3DTA_DIFFUSE:
        base = "xD0";
        break;
    case D3DTA_CURRENT:
        base = "pCur";
        break;
    case D3DTA_TEXTURE:
        base = std::format("pTex{}", stage);
        break;
    case D3DTA_TFACTOR:
        base = "pTF";
        break;
    case D3DTA_SPECULAR:
        base = "xD1";
        break;
    case D3DTA_TEMP:
        base = "pTemp";
        break;
    default:
        base = "vec4(0.0)";
        break;
    }
    if (arg & D3DTA_ALPHAREPLICATE)
        base += ".aaaa";
    if (arg & D3DTA_COMPLEMENT)
        base = "(1.0 - " + base + ")";
    return base;
}

// An operation on the args x0, x1, x2 (vec4 variables) for component `c`
// (".rgb" or ".a").
std::string opExpr(std::uint8_t op, const char* c, std::uint32_t stage, bool firstStage) {
    const std::string x0 = std::string("x0") + c, x1 = std::string("x1") + c, x2 = std::string("x2") + c;
    const bool alpha = c[1] == 'a';
    auto lerp = [&](const std::string& f) { return std::format("{0} * {2} + {1} * (1.0 - {2})", x1, x2, f); };
    switch (op) {
    case D3DTOP_SELECTARG1:
        return x1;
    case D3DTOP_SELECTARG2:
        return x2;
    case D3DTOP_MODULATE:
        return x1 + " * " + x2;
    case D3DTOP_MODULATE2X:
        return "2.0 * " + x1 + " * " + x2;
    case D3DTOP_MODULATE4X:
        return "4.0 * " + x1 + " * " + x2;
    case D3DTOP_ADD:
        return x1 + " + " + x2;
    case D3DTOP_ADDSIGNED:
        return x1 + " + " + x2 + " - 0.5";
    case D3DTOP_ADDSIGNED2X:
        return "2.0 * (" + x1 + " + " + x2 + " - 0.5)";
    case D3DTOP_SUBTRACT:
        return x1 + " - " + x2;
    case D3DTOP_ADDSMOOTH:
        return x1 + " + " + x2 + " * (1.0 - " + x1 + ")";
    case D3DTOP_BLENDDIFFUSEALPHA:
        return lerp("xD0.a");
    case D3DTOP_BLENDCURRENTALPHA:
        return lerp("pCur.a");
    case D3DTOP_BLENDTEXTUREALPHA:
        return lerp(std::format("pTex{}.a", stage));
    case D3DTOP_BLENDFACTORALPHA:
        return lerp("pTF.a");
    case D3DTOP_BLENDTEXTUREALPHAPM:
        return std::format("{} + {} * (1.0 - pTex{}.a)", x1, x2, stage);
    case D3DTOP_PREMODULATE:
        // MA 0x00270ed0: arg1 times the texture on the first stage, arg1 on
        // the others (not used by the game).
        return firstStage ? std::format("{} * pTex{}{}", x1, stage, c) : x1;
    case D3DTOP_MODULATEALPHA_ADDCOLOR:
        return alpha ? x1 : std::format("{} + x1.a * {}", x1, x2);
    case D3DTOP_MODULATECOLOR_ADDALPHA:
        return alpha ? x1 : std::format("{} * {} + x1.a", x1, x2);
    case D3DTOP_MODULATEINVALPHA_ADDCOLOR:
        return alpha ? x1 : std::format("(1.0 - x1.a) * {} + {}", x2, x1);
    case D3DTOP_MODULATEINVCOLOR_ADDALPHA:
        return alpha ? x1 : std::format("(1.0 - {}) * {} + x1.a", x1, x2);
    case D3DTOP_DOTPRODUCT3:
        return alpha ? "dot(2.0 * x1.rgb - 1.0, 2.0 * x2.rgb - 1.0)"
                     : "vec3(dot(2.0 * x1.rgb - 1.0, 2.0 * x2.rgb - 1.0))";
    case D3DTOP_MULTIPLYADD:
        return x0 + " + " + x1 + " * " + x2;
    case D3DTOP_LERP:
        return x0 + " * " + x1 + " + (1.0 - " + x0 + ") * " + x2;
    default:
        return alpha ? "pCur.a" : "pCur.rgb"; // BUMPENVMAP*: not provided
    }
}

// The result of an operation that reads the texture of a stage with no
// texture set (component `c`, ".rgb" or ".a"). The D3D library maps such a
// stage's D3DTA_TEXTURE to no register (MA 0x00270e30: register code -1,
// which, OR'd into the input word and shifted to the argument's place, fills
// its A field with 0xff), and its texture-stage setup (MA 0x00270ed0) then
// replaces that part's whole input word with A = CURRENT (the diffuse colour
// on the first stage), B = 1, C = D = 0. The output word stays the
// operation's: its scale and bias (MODULATE2X, MODULATE4X, ADDSIGNED,
// ADDSIGNED2X), DOTPRODUCT3's dot product (here CURRENT . 1, also the alpha)
// and the RESULTARG register. So the stage passes CURRENT on: the texture is
// never read, and no colour (white or otherwise) stands for it.
std::string passOnExpr(std::uint8_t op, const char* c) {
    const std::string cur = std::string("pCur") + c;
    switch (op) {
    case D3DTOP_MODULATE2X:
        return "2.0 * " + cur;
    case D3DTOP_MODULATE4X:
        return "4.0 * " + cur;
    case D3DTOP_ADDSIGNED:
        return cur + " - 0.5";
    case D3DTOP_ADDSIGNED2X:
        return "2.0 * (" + cur + " - 0.5)";
    case D3DTOP_DOTPRODUCT3:
        return c[1] == 'a' ? cur : "vec3(pCur.r + pCur.g + pCur.b)";
    default:
        return cur;
    }
}

} // namespace

PixelPart fixedPixelPart(const FixedPixelKey& k) {
    PixelPart p;
    std::string& s = p.statements;
    s += "    vec4 pCur = xD0;\n    vec4 pTemp = vec4(0.0);\n    vec4 pTF = xU.xPs[0];\n";
    // The first stage's CURRENT is the diffuse colour, whichever stage it is.
    const std::uint32_t n = k.stageEnd();
    for (std::uint32_t st = k.firstStage; st < n; ++st) {
        const StageKey& sk = k.stages[st];
        const bool first = st == k.firstStage;
        const bool unset = sk.texture == TextureKind::None;
        switch (sk.texture) {
        case TextureKind::Tex2D:
            s += std::format("    vec4 pTex{0} = texture(maTex{0}, ma_spriteCoord(xT{0}.xy / xT{0}.w * "
                             "xU.xPs[{1}].xy));\n",
                             st, PsConst::TexScale + static_cast<int>(st));
            break;
        case TextureKind::Cube:
            s += std::format("    vec4 pTex{0} = texture(maTex{0}, xT{0}.xyz);\n", st);
            break;
        default:
            // No texture set: an operation reading it passes CURRENT on
            // instead (passOnExpr), so this value is never used.
            s += std::format("    vec4 pTex{} = vec4(0.0);\n", st);
            break;
        }
        s += std::format("    {{ // stage {}\n", st);
        s += std::format("        vec4 x0 = {};\n        vec4 x1 = {};\n        vec4 x2 = {};\n",
                         argExpr(sk.colorArg0, st), argExpr(sk.colorArg1, st), argExpr(sk.colorArg2, st));
        const bool colorPassesOn =
            unset && operationReadsTexture(sk.colorOp, sk.colorArg0, sk.colorArg1, sk.colorArg2, first);
        s += std::format("        vec3 rgb = {};\n", colorPassesOn ? passOnExpr(sk.colorOp, ".rgb")
                                                                   : opExpr(sk.colorOp, ".rgb", st, first));
        if (sk.colorOp == D3DTOP_DOTPRODUCT3) {
            // DOTPRODUCT3 replicates its result to alpha too.
            s += "        float alpha = rgb.r;\n";
        } else if (sk.alphaOp == D3DTOP_DISABLE) {
            s += "        float alpha = pCur.a;\n";
        } else {
            s += std::format("        x0 = {};\n        x1 = {};\n        x2 = {};\n",
                             argExpr(sk.alphaArg0, st), argExpr(sk.alphaArg1, st), argExpr(sk.alphaArg2, st));
            const bool alphaPassesOn =
                unset && operationReadsTexture(sk.alphaOp, sk.alphaArg0, sk.alphaArg1, sk.alphaArg2, first);
            s += std::format("        float alpha = {};\n", alphaPassesOn
                                                                ? passOnExpr(sk.alphaOp, ".a")
                                                                : opExpr(sk.alphaOp, ".a", st, first));
        }
        // Each stage's result is clamped to 0..1 (inferred).
        s += std::format("        {} = clamp(vec4(rgb, alpha), 0.0, 1.0);\n    }}\n",
                         (sk.resultArg & D3DTA_SELECTMASK) == D3DTA_TEMP ? "pTemp" : "pCur");
    }
    s +=
        k.specular ? "    xOut = vec4(clamp(pCur.rgb + xD1.rgb, 0.0, 1.0), pCur.a);\n" : "    xOut = pCur;\n";
    p.applyFog = true;
    return p;
}

} // namespace ma::xgfx
