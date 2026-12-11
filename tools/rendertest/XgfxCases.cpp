// rendertest --conformance: the xgfx cases. Each draws through xgfx::Device
// the way the game draws (Direct3D 8 Xbox state, a 640x480 back buffer
// scaled to the 320x240 scene) and probes pixels against values computed on
// the CPU: Direct3D's lighting, texture stage and fog formulas, the NV2A
// vertex program reference (nv2a::execute) and the register combiner
// reference (combiners::evaluate). With OPENMA_GAME_DATA naming the game
// source (the disc image or a folder of its files), the vertex program and
// combiner cases also draw with the game's own embedded programs, read from
// its executable through the vfs module.

#include "ConformanceContext.h"
#include "core/StringUtil.h"
#include "vfs/GameSource.h"
#include "xgfx/Combiners.h"
#include "xgfx/EmbeddedShaders.h"
#include "xgfx/StateMapping.h"
#include "xgfx/Swizzle.h"
#include "xgfx/VertexProgram.h"
#include "xgfx/Xbe.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <format>
#include <optional>

using namespace ma;
using namespace ma::xgfx;

namespace conformance {

namespace {

namespace nv = ma::xgfx::nv2a;

struct Rgbf {
    float r = 0, g = 0, b = 0;
};

int to255(float v) {
    return static_cast<int>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f));
}
Rgb rgbOf(const Rgbf& c) {
    return {to255(c.r), to255(c.g), to255(c.b)};
}
Rgb rgbOf(const std::array<float, 4>& c) {
    return {to255(c[0]), to255(c[1]), to255(c[2])};
}
Rgbf rgbfOf(D3DCOLOR c) {
    return {static_cast<float>((c >> 16) & 0xFF) / 255.0f, static_cast<float>((c >> 8) & 0xFF) / 255.0f,
            static_cast<float>(c & 0xFF) / 255.0f};
}
std::array<float, 4> float4Of(D3DCOLOR c) {
    return {static_cast<float>((c >> 16) & 0xFF) / 255.0f, static_cast<float>((c >> 8) & 0xFF) / 255.0f,
            static_cast<float>(c & 0xFF) / 255.0f, static_cast<float>(c >> 24) / 255.0f};
}

// --- Vertices ---------------------------------------------------------------------

// XYZRHW | DIFFUSE | TEX1.
struct XV {
    float x, y, z, rhw;
    D3DCOLOR color;
    float u, v;
};
constexpr std::uint32_t kFvfXV = Fvf::XYZRHW | Fvf::Diffuse | Fvf::texCount(1);

// XYZRHW | DIFFUSE | SPECULAR | TEX3 (one coordinate for every stage).
struct XV3 {
    float x, y, z, rhw;
    D3DCOLOR color, specular;
    float u0, v0, u1, v1, u2, v2;
};
constexpr std::uint32_t kFvfXV3 = Fvf::XYZRHW | Fvf::Diffuse | Fvf::Specular | Fvf::texCount(3);

// XYZ | NORMAL | DIFFUSE.
struct NV {
    float x, y, z, nx, ny, nz;
    D3DCOLOR color;
};
constexpr std::uint32_t kFvfNV = Fvf::XYZ | Fvf::Normal | Fvf::Diffuse;

// A pre-transformed rectangle (back-buffer pixels) as a triangle strip.
std::array<XV, 4> xrect(float x, float y, float w, float h, D3DCOLOR color, float rhw = 1.0f) {
    return {{{x, y, 0.5f, rhw, color, 0, 0},
             {x + w, y, 0.5f, rhw, color, 1, 0},
             {x, y + h, 0.5f, rhw, color, 0, 1},
             {x + w, y + h, 0.5f, rhw, color, 1, 1}}};
}

std::array<XV3, 4> xrect3(float x, float y, float w, float h, D3DCOLOR color, D3DCOLOR specular,
                          float rhw = 1.0f) {
    auto v = [&](float px, float py, float u, float t) {
        return XV3{px, py, 0.5f, rhw, color, specular, u, t, u, t, u, t};
    };
    return {{v(x, y, 0, 0), v(x + w, y, 1, 0), v(x, y + h, 0, 1), v(x + w, y + h, 1, 1)}};
}

// A square of half-size s facing the camera (normal -z) around `c`.
std::array<NV, 4> facingQuad(const Vec3& c, float s, D3DCOLOR color) {
    return {{{c.x - s, c.y + s, c.z, 0, 0, -1, color},
             {c.x + s, c.y + s, c.z, 0, 0, -1, color},
             {c.x - s, c.y - s, c.z, 0, 0, -1, color},
             {c.x + s, c.y - s, c.z, 0, 0, -1, color}}};
}

template <class V, std::size_t N>
void drawUP(xgfx::Device& x, std::uint32_t primitive, const std::array<V, N>& v) {
    x.DrawVerticesUP(primitive, static_cast<std::uint32_t>(N), v.data(), sizeof(V));
}

// --- Camera -------------------------------------------------------------------------

Mat44 projection() {
    return Mat44::perspectiveFovLH(60.0f * kDegToRad, 640.0f / 480.0f, 1.0f, 200.0f);
}

// A world position projected to back-buffer pixels (view = identity).
Vec2 project(const Vec3& p) {
    const Vec4 c = projection().transform({p.x, p.y, p.z, 1.0f});
    return {(c.x / c.w * 0.5f + 0.5f) * 640.0f, (0.5f - c.y / c.w * 0.5f) * 480.0f};
}

void beginXgfx(xgfx::Device& x, D3DCOLOR clear) {
    x.Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, clear, 1.0f, 0);
    x.SetTransform(D3DTS_VIEW, Mat44::identity());
    x.SetTransform(D3DTS_PROJECTION, projection());
    x.SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
}

void stageSelect(xgfx::Device& x, std::uint32_t stage, std::uint32_t colorArg, std::uint32_t alphaArg) {
    x.SetTextureStageState(stage, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    x.SetTextureStageState(stage, D3DTSS_COLORARG1, colorArg);
    x.SetTextureStageState(stage, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    x.SetTextureStageState(stage, D3DTSS_ALPHAARG1, alphaArg);
}

// --- Textures -----------------------------------------------------------------------

// A texture of a 32-bit format from D3DCOLORs (row by row), laid out as the
// Xbox keeps it: swizzled, or linear rows with a 64-byte pitch.
xgfx::Texture* argbTexture(Ctx& c, std::uint32_t w, std::uint32_t h, std::uint32_t format,
                           const std::vector<D3DCOLOR>& texels) {
    xgfx::Texture* t = c.keep(c.xgfx().CreateTexture(w, h, 1, 0, format), "texture");
    if (!t)
        return nullptr;
    std::vector<std::byte> bytes(t->levelSize(0));
    const XboxFormatInfo* info = xboxFormatInfo(format);
    if (info->swizzled) {
        swizzle(texels.data(), w, h, 4, bytes.data());
    } else {
        for (std::uint32_t y = 0; y < h; ++y)
            std::memcpy(bytes.data() + std::size_t{y} * t->levelPitch(0), texels.data() + std::size_t{y} * w,
                        w * 4);
    }
    t->SetLevelData(0, 0, bytes);
    return t;
}

D3DCOLOR texelA(int i, int j) {
    // Distinct colours, alpha falling by row (255, 185, 115, 45).
    return D3DCOLOR_ARGB(static_cast<std::uint32_t>(255 - j * 70), static_cast<std::uint32_t>(i * 64 + 32),
                         static_cast<std::uint32_t>(j * 64 + 32), static_cast<std::uint32_t>(200 - i * 40));
}

std::optional<XbeImage> gameXbe() {
    const char* env = std::getenv("OPENMA_GAME_DATA");
    if (!env || !*env)
        return std::nullopt;
    auto source = vfs::probeGameSource(str::toPath(env));
    if (!source || !source->identified() || source->identityFile.empty())
        return std::nullopt;
    const auto files = vfs::openGameSource(*source);
    const auto file = files ? files->open(source->identityFile) : nullptr;
    if (!file)
        return std::nullopt;
    return XbeImage::parse(file->readAll());
}

// --- Fixed-function lighting reference ----------------------------------------------

struct LightRef {
    D3DLIGHT8 light;
};

// Direct3D 8's vertex lighting at eye-space position p with normal n
// (FixedFunction.cpp computes the same on the GPU).
std::pair<Rgbf, Rgbf> lightVertex(const Vec3& p, const Vec3& n, const D3DMATERIAL8& m, const Rgbf& md,
                                  const Rgbf& globalAmbient, const std::vector<D3DLIGHT8>& lights,
                                  bool specular) {
    Rgbf amb = globalAmbient, diff, spec;
    for (const D3DLIGHT8& l : lights) {
        Vec3 L;
        float att = 1.0f;
        if (l.Type == D3DLIGHT_DIRECTIONAL) {
            L = -Vec3{l.Direction.x, l.Direction.y, l.Direction.z}.normalized();
        } else {
            const Vec3 d = Vec3{l.Position.x, l.Position.y, l.Position.z} - p;
            const float dist = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
            L = d * (1.0f / dist);
            att = dist <= l.Range
                      ? 1.0f / (l.Attenuation0 + l.Attenuation1 * dist + l.Attenuation2 * dist * dist)
                      : 0.0f;
            if (l.Type == D3DLIGHT_SPOT) {
                const Vec3 dir = Vec3{l.Direction.x, l.Direction.y, l.Direction.z}.normalized();
                const float rho = -(dir.x * L.x + dir.y * L.y + dir.z * L.z);
                const float ct = std::cos(l.Theta * 0.5f), cp = std::cos(l.Phi * 0.5f);
                att *= rho > ct ? 1.0f : rho <= cp ? 0.0f : std::pow((rho - cp) / (ct - cp), l.Falloff);
            }
        }
        amb.r += l.Ambient.r * att;
        amb.g += l.Ambient.g * att;
        amb.b += l.Ambient.b * att;
        const float nl = n.x * L.x + n.y * L.y + n.z * L.z;
        if (nl > 0.0f) {
            diff.r += l.Diffuse.r * nl * att;
            diff.g += l.Diffuse.g * nl * att;
            diff.b += l.Diffuse.b * nl * att;
            if (specular) {
                const Vec3 v = (-p).normalized();
                const Vec3 h = (v + L).normalized();
                const float nh = std::max(n.x * h.x + n.y * h.y + n.z * h.z, 0.0f);
                const float s = std::pow(nh, m.Power) * att;
                spec.r += l.Specular.r * s;
                spec.g += l.Specular.g * s;
                spec.b += l.Specular.b * s;
            }
        }
    }
    const Rgbf c{m.Emissive.r + m.Ambient.r * amb.r + md.r * diff.r,
                 m.Emissive.g + m.Ambient.g * amb.g + md.g * diff.g,
                 m.Emissive.b + m.Ambient.b * amb.b + md.b * diff.b};
    const Rgbf s{m.Specular.r * spec.r, m.Specular.g * spec.g, m.Specular.b * spec.b};
    auto clamp01 = [](Rgbf x) {
        return Rgbf{std::clamp(x.r, 0.0f, 1.0f), std::clamp(x.g, 0.0f, 1.0f), std::clamp(x.b, 0.0f, 1.0f)};
    };
    return {clamp01(c), clamp01(s)};
}

// --- NV2A program builder ---------------------------------------------------------------

nv::Source reg(nv::RegisterFile f, std::uint8_t temp = 0, const char* swz = "xyzw", bool neg = false) {
    nv::Source s;
    s.file = f;
    s.temp = temp;
    for (int i = 0; i < 4; ++i)
        s.swizzle[static_cast<std::size_t>(i)] =
            static_cast<std::uint8_t>(std::string_view("xyzw").find(swz[i]));
    s.negate = neg;
    return s;
}
const nv::Source kV = reg(nv::RegisterFile::Input);
const nv::Source kC = reg(nv::RegisterFile::Constant);
nv::Source r(std::uint8_t n, const char* swz = "xyzw") {
    return reg(nv::RegisterFile::Temp, n, swz);
}

struct ProgramBuilder {
    std::vector<nv::Instruction> code;

    nv::Instruction& mac(nv::MacOp op, nv::Source a, nv::Source b = {}, nv::Source c = {}) {
        nv::Instruction i;
        i.mac = op;
        i.a = a;
        i.b = b;
        i.c = c;
        code.push_back(i);
        return code.back();
    }
    nv::Instruction& ilu(nv::IluOp op, nv::Source c) {
        nv::Instruction i;
        i.ilu = op;
        i.c = c;
        code.push_back(i);
        return code.back();
    }
    // dp4 r<t>.xyzw (or oPos when t = 12), v<input>, c<base..base+3>.
    void transform(std::uint8_t temp, std::uint8_t input, int base) {
        for (std::uint8_t row = 0; row < 4; ++row) {
            nv::Instruction& i = mac(nv::MacOp::Dp4, kV, kC);
            i.input = input;
            i.constant = static_cast<std::uint8_t>(nv::kConstantBias + base + row);
            i.temp = temp;
            i.macMask = static_cast<std::uint8_t>(8 >> row);
        }
    }
    // The XDK's screen-space epilogue.
    void epilogue() {
        nv::Instruction& a = mac(nv::MacOp::Mul, r(12), kC);
        a.constant = nv::kConstantBias - 38;
        a.outAddress = nv::Out::Pos;
        a.outMask = 0xE;
        a.ilu = nv::IluOp::Rcc;
        a.c = r(12, "wwww");
        a.iluMask = 8;
        nv::Instruction& b = mac(nv::MacOp::Mad, r(12), r(1, "xxxx"), kC);
        b.constant = nv::kConstantBias - 37;
        b.outAddress = nv::Out::Pos;
        b.outMask = 0xE;
    }
    static void out(nv::Instruction& i, std::uint8_t address, std::uint8_t mask = 0xF) {
        i.outAddress = address;
        i.outMask = mask;
    }
    // The program as CreateVertexShader takes it.
    std::vector<std::uint32_t> words() {
        code.back().last = true;
        std::vector<std::uint32_t> w = {kVertexProgramType | (static_cast<std::uint32_t>(code.size()) << 16)};
        for (const nv::Instruction& i : code)
            for (std::uint32_t d : nv::encodeInstruction(i))
                w.push_back(d);
        return w;
    }
};

// The program constants c0..c3: the columns of world * view * projection
// (dp4 against them computes the row-vector product).
void setTransformConstants(xgfx::Device& x, const Mat44& world, int base = 0) {
    const Mat44 m = world * projection();
    for (int col = 0; col < 4; ++col) {
        const float v[4] = {m.m[0][col], m.m[1][col], m.m[2][col], m.m[3][col]};
        x.SetVertexShaderConstant(base + col, v, 1);
    }
}

// The CPU reference state of a program with the device's constants and the
// viewport constants the device keeps (c[-37] holds the screen-space offset,
// as the D3D library's, MA 0x00266ec0).
nv::ExecutionState referenceState(xgfx::Device& x) {
    nv::ExecutionState st;
    for (int n = -nv::kConstantBias; n < static_cast<int>(nv::kConstantCount) - nv::kConstantBias; ++n)
        x.GetVertexShaderConstant(n, st.constants[static_cast<std::size_t>(n + nv::kConstantBias)].data(), 1);
    D3DVIEWPORT8 vp;
    x.GetViewport(vp);
    const Vec2 offset = x.screenSpaceOffset();
    st.constants[58] = {vp.Width * 0.5f, -(vp.Height * 0.5f), 16777215.0f, 1.0f};
    st.constants[59] = {vp.X + offset.x + vp.Width * 0.5f, vp.Y + offset.y + vp.Height * 0.5f, 0.0f, 0.0f};
    return st;
}

} // namespace

// --- Cases --------------------------------------------------------------------------

void caseXgfxLighting(Ctx& c) {
    xgfx::Device& x = c.xgfx();
    beginXgfx(x, D3DCOLOR_ARGB(255, 64, 64, 64));
    x.SetRenderState(D3DRS_LIGHTING, 1);
    x.SetRenderState(D3DRS_NORMALIZENORMALS, 1);
    x.SetRenderState(D3DRS_AMBIENT, 0x00202020);
    x.SetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_MATERIAL);
    x.SetRenderState(D3DRS_SPECULARMATERIALSOURCE, D3DMCS_MATERIAL);
    stageSelect(x, 0, D3DTA_DIFFUSE, D3DTA_DIFFUSE);
    D3DMATERIAL8 m;
    m.Diffuse = {0.8f, 0.6f, 0.4f, 1.0f};
    m.Ambient = {0.5f, 0.5f, 0.5f, 1.0f};
    m.Emissive = {0.0f, 0.0f, 0.1f, 0.0f};
    m.Specular = {1.0f, 1.0f, 1.0f, 1.0f};
    m.Power = 8.0f;
    x.SetMaterial(m);
    x.SetVertexShader(kFvfNV);
    const Rgbf ga = rgbfOf(0x00202020);

    struct Quad {
        Vec3 centre;
        std::vector<std::pair<std::uint32_t, D3DLIGHT8>> lights; // index, light
        bool specular = false;
        bool vertexColor = false;
        bool unlit = false;
        D3DCOLOR color = 0xFFFFFFFF;
        const char* what;
    };
    std::vector<Quad> quads;
    D3DLIGHT8 dir;
    dir.Type = D3DLIGHT_DIRECTIONAL;
    dir.Diffuse = {1, 1, 1, 1};
    dir.Ambient = {0.2f, 0, 0, 0};
    dir.Direction = {0, 0, 1};
    quads.push_back({{-3, 1.8f, 10}, {{5, dir}}, false, false, false, 0xFFFFFFFF, "directional light"});
    D3DLIGHT8 slant = dir;
    slant.Diffuse = {1, 0.5f, 0.25f, 1};
    slant.Ambient = {};
    slant.Direction = {0, std::sqrt(0.75f), 0.5f};
    quads.push_back({{0, 1.8f, 10}, {{0, slant}}, false, false, false, 0xFFFFFFFF, "light at 60 degrees"});
    D3DLIGHT8 point;
    point.Type = D3DLIGHT_POINT;
    point.Diffuse = {1, 1, 1, 1};
    point.Position = {3, 1.8f, 8};
    point.Range = 10;
    point.Attenuation1 = 0.5f;
    quads.push_back({{3, 1.8f, 10}, {{40, point}}, false, false, false, 0xFFFFFFFF, "point light"});
    D3DLIGHT8 spot = point;
    spot.Type = D3DLIGHT_SPOT;
    spot.Position = {-3, -1.8f, 8};
    spot.Direction = {0, 0, 1};
    spot.Theta = 20.0f * kDegToRad;
    spot.Phi = 60.0f * kDegToRad;
    spot.Falloff = 1.0f;
    spot.Attenuation0 = 1.0f;
    spot.Attenuation1 = 0.0f;
    quads.push_back({{-3, -1.8f, 10}, {{63, spot}}, false, false, false, 0xFFFFFFFF, "spot light"});
    D3DLIGHT8 shiny = dir;
    shiny.Diffuse = {0.5f, 0.5f, 0.5f, 1};
    shiny.Specular = {0.3f, 0.2f, 0.1f, 1};
    shiny.Ambient = {};
    quads.push_back({{0, 0, 10}, {{1, shiny}}, true, false, false, 0xFFFFFFFF, "specular"});
    quads.push_back(
        {{3, 0, 10}, {{2, dir}}, false, true, false, D3DCOLOR_ARGB(255, 51, 230, 77), "vertex diffuse"});
    quads.push_back({{-3, 0, 10}, {}, false, false, true, D3DCOLOR_ARGB(255, 25, 180, 230), "unlit"});
    // Two lights at once on one quad.
    quads.push_back({{0, -1.8f, 10}, {{3, dir}, {4, slant}}, false, false, false, 0xFFFFFFFF, "two lights"});

    for (const Quad& q : quads) {
        x.SetTransform(D3DTS_WORLD, Mat44::translation(q.centre));
        for (const auto& [index, light] : q.lights) {
            x.SetLight(index, light);
            x.LightEnable(index, true);
        }
        x.SetRenderState(D3DRS_SPECULARENABLE, q.specular ? 1 : 0);
        x.SetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, q.vertexColor ? D3DMCS_COLOR1 : D3DMCS_MATERIAL);
        x.SetRenderState(D3DRS_LIGHTING, q.unlit ? 0 : 1);
        drawUP(x, D3DPT_TRIANGLESTRIP, facingQuad({0, 0, 0}, 0.6f, q.color));
        std::vector<D3DLIGHT8> lights;
        for (const auto& [index, light] : q.lights) {
            x.LightEnable(index, false);
            lights.push_back(light);
        }
        // Every corner of each quad is lit alike (symmetric about the light
        // or the view axis), so the centre has the corners' colour.
        Rgbf expect = rgbfOf(q.color);
        if (!q.unlit) {
            const Rgbf md = q.vertexColor ? rgbfOf(q.color) : Rgbf{m.Diffuse.r, m.Diffuse.g, m.Diffuse.b};
            const Vec3 corner = q.centre + Vec3{0.6f, 0.6f, 0.0f};
            const auto [col, spec] = lightVertex(corner, {0, 0, -1}, m, md, ga, lights, q.specular);
            expect = {std::min(col.r + spec.r, 1.0f), std::min(col.g + spec.g, 1.0f),
                      std::min(col.b + spec.b, 1.0f)};
        }
        const Vec2 p = project(q.centre);
        c.probeXgfx(p.x, p.y, rgbOf(expect), q.what, 3);
    }

    // D3DSHADE_FLAT: each triangle takes its first vertex's colour (the strip's
    // second triangle, TR BL BR, takes TR's), on both backends.
    x.SetRenderState(D3DRS_LIGHTING, 0);
    x.SetRenderState(D3DRS_SHADEMODE, D3DSHADE_FLAT);
    x.SetTransform(D3DTS_WORLD, Mat44::identity());
    const D3DCOLOR tl = D3DCOLOR_ARGB(255, 220, 40, 40), tr = D3DCOLOR_ARGB(255, 40, 220, 40);
    std::array<NV, 4> flat = facingQuad({3.0f, -1.8f, 10.0f}, 0.6f, D3DCOLOR_ARGB(255, 40, 40, 220));
    flat[0].color = tl;
    flat[1].color = tr;
    drawUP(x, D3DPT_TRIANGLESTRIP, flat);
    const Vec2 nearTl = project({3.0f - 0.4f, -1.8f + 0.4f, 10.0f});
    const Vec2 nearBr = project({3.0f + 0.4f, -1.8f - 0.4f, 10.0f});
    c.probeXgfx(nearTl.x, nearTl.y, rgbOf(rgbfOf(tl)), "flat shading, first triangle", 2);
    c.probeXgfx(nearBr.x, nearBr.y, rgbOf(rgbfOf(tr)), "flat shading, second triangle", 2);
    x.SetRenderState(D3DRS_SHADEMODE, D3DSHADE_GOURAUD);
    x.Present();
}

void caseXgfxStages(Ctx& c) {
    xgfx::Device& x = c.xgfx();
    beginXgfx(x, D3DCOLOR_ARGB(255, 0, 0, 0));
    x.SetRenderState(D3DRS_LIGHTING, 0);
    x.SetRenderState(D3DRS_ZENABLE, 0);
    for (std::uint32_t s = 0; s < 4; ++s) {
        x.SetTextureStageState(s, D3DTSS_MAGFILTER, D3DTEXF_POINT);
        x.SetTextureStageState(s, D3DTSS_MINFILTER, D3DTEXF_POINT);
        x.SetTextureStageState(s, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
        x.SetTextureStageState(s, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
    }
    std::vector<D3DCOLOR> a;
    for (int j = 0; j < 4; ++j)
        for (int i = 0; i < 4; ++i)
            a.push_back(texelA(i, j));
    xgfx::Texture* texA = argbTexture(c, 4, 4, D3DFMT_A8R8G8B8, a);
    const D3DCOLOR bColor = D3DCOLOR_ARGB(255, 80, 160, 240);
    xgfx::Texture* texB = argbTexture(c, 2, 2, D3DFMT_LIN_X8R8G8B8, std::vector<D3DCOLOR>(4, bColor));
    // DXT1: colour 0 red, every index 0.
    xgfx::Texture* texC = c.keep(x.CreateTexture(4, 4, 1, 0, D3DFMT_DXT1), "DXT1 texture");
    // R6G5B5 (converted on the CPU): R 63, G 0, B 31.
    xgfx::Texture* texD = c.keep(x.CreateTexture(2, 2, 1, 0, D3DFMT_R6G5B5), "R6G5B5 texture");
    if (!texA || !texB || !texC || !texD)
        return;
    const std::uint8_t dxt[8] = {0x00, 0xF8, 0x00, 0x00, 0, 0, 0, 0};
    texC->SetLevelData(0, 0, std::as_bytes(std::span(dxt)));
    std::vector<std::uint16_t> r6(4, static_cast<std::uint16_t>((63u << 10) | 31u));
    texD->SetLevelData(0, 0, std::as_bytes(std::span(r6)));
    const Rgbf b = rgbfOf(bColor), d6 = {1.0f, 0.0f, 1.0f};
    x.SetVertexShader(kFvfXV);

    // 1. The swizzled texture, texel by texel, with the alpha test (alpha >
    // 0x80 keeps rows 0 and 1).
    x.SetTexture(0, texA);
    stageSelect(x, 0, D3DTA_TEXTURE, D3DTA_TEXTURE);
    x.SetRenderState(D3DRS_ALPHATESTENABLE, 1);
    x.SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
    x.SetRenderState(D3DRS_ALPHAREF, 0x80);
    drawUP(x, D3DPT_TRIANGLESTRIP, xrect(32, 32, 128, 128, 0xFFFFFFFF));
    x.SetRenderState(D3DRS_ALPHATESTENABLE, 0);
    for (int j = 0; j < 4; ++j)
        for (int i = 0; i < 4; ++i)
            c.probeXgfx(48.0f + 32.0f * static_cast<float>(i), 48.0f + 32.0f * static_cast<float>(j),
                        j < 2 ? rgbOf(rgbfOf(texelA(i, j))) : Rgb{0, 0, 0},
                        std::format("swizzled texel {},{}", i, j), 2);

    // 2. MODULATE (linear texture x diffuse), then BLENDFACTORALPHA with an
    // R6G5B5 texture on stage 1.
    const D3DCOLOR grey = D3DCOLOR_ARGB(255, 128, 128, 128);
    x.SetTexture(0, texB);
    x.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    x.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    x.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    x.SetTexture(1, texD);
    x.SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, 0);
    x.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_BLENDFACTORALPHA);
    x.SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    x.SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
    x.SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    x.SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
    x.SetRenderState(D3DRS_TEXTUREFACTOR, D3DCOLOR_ARGB(0x40, 0, 0, 0));
    drawUP(x, D3DPT_TRIANGLESTRIP, xrect(192, 32, 96, 96, grey));
    {
        const float g = 128.0f / 255.0f, f = 64.0f / 255.0f;
        const Rgbf cur{b.r * g, b.g * g, b.b * g};
        c.probeXgfx(
            240, 80,
            rgbOf(Rgbf{d6.r * f + cur.r * (1 - f), d6.g * f + cur.g * (1 - f), d6.b * f + cur.b * (1 - f)}),
            "modulate, blendfactoralpha", 3);
    }
    x.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    x.SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    x.SetTexture(1, nullptr);

    // 3. DXT1 into TEMP, ADD diffuse, MODULATE2X with the texture factor.
    x.SetTexture(0, texC);
    stageSelect(x, 0, D3DTA_TEXTURE, D3DTA_TEXTURE);
    x.SetTextureStageState(0, D3DTSS_RESULTARG, D3DTA_TEMP);
    x.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_ADD);
    x.SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEMP);
    x.SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    x.SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    x.SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
    x.SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_MODULATE2X);
    x.SetTextureStageState(2, D3DTSS_COLORARG1, D3DTA_CURRENT);
    x.SetTextureStageState(2, D3DTSS_COLORARG2, D3DTA_TFACTOR);
    x.SetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    x.SetTextureStageState(2, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
    x.SetRenderState(D3DRS_TEXTUREFACTOR, D3DCOLOR_ARGB(255, 0x40, 0x80, 0x80));
    drawUP(x, D3DPT_TRIANGLESTRIP, xrect(320, 32, 96, 96, D3DCOLOR_ARGB(255, 0, 64, 0)));
    {
        const Rgbf tf = rgbfOf(D3DCOLOR_ARGB(255, 0x40, 0x80, 0x80));
        const Rgbf sum{1.0f, 64.0f / 255.0f, 0.0f};
        c.probeXgfx(368, 80, rgbOf(Rgbf{2 * sum.r * tf.r, 2 * sum.g * tf.g, 2 * sum.b * tf.b}),
                    "temp, add, modulate2x", 3);
    }
    x.SetTextureStageState(0, D3DTSS_RESULTARG, D3DTA_CURRENT);
    for (std::uint32_t s = 1; s < 3; ++s) {
        x.SetTextureStageState(s, D3DTSS_COLOROP, D3DTOP_DISABLE);
        x.SetTextureStageState(s, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    }

    // 4. DOTPRODUCT3 of the diffuse colour and the texture factor.
    x.SetTexture(0, nullptr);
    x.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_DOTPRODUCT3);
    x.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
    x.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
    x.SetRenderState(D3DRS_TEXTUREFACTOR, D3DCOLOR_ARGB(255, 0xC0, 0x80, 0x80));
    drawUP(x, D3DPT_TRIANGLESTRIP, xrect(448, 32, 96, 96, D3DCOLOR_ARGB(255, 255, 128, 128)));
    {
        const Rgbf n1 = rgbfOf(D3DCOLOR_ARGB(255, 255, 128, 128)),
                   n2 = rgbfOf(D3DCOLOR_ARGB(255, 0xC0, 0x80, 0x80));
        const float d = (2 * n1.r - 1) * (2 * n2.r - 1) + (2 * n1.g - 1) * (2 * n2.g - 1) +
                        (2 * n1.b - 1) * (2 * n2.b - 1);
        c.probeXgfx(496, 80, rgbOf(Rgbf{d, d, d}), "dotproduct3", 3);
    }

    // 5-7. ADDSMOOTH, SUBTRACT, LERP (texture B against the diffuse colour).
    x.SetTexture(0, texB);
    struct Op {
        std::uint32_t op;
        D3DCOLOR diffuse;
        const char* what;
    };
    const Op ops[] = {{D3DTOP_ADDSMOOTH, D3DCOLOR_ARGB(255, 64, 64, 64), "addsmooth"},
                      {D3DTOP_SUBTRACT, D3DCOLOR_ARGB(255, 40, 60, 80), "subtract"},
                      {D3DTOP_LERP, D3DCOLOR_ARGB(255, 200, 20, 100), "lerp"}};
    x.SetRenderState(D3DRS_TEXTUREFACTOR, D3DCOLOR_ARGB(0x80, 0, 0, 0));
    float px = 32;
    for (const Op& o : ops) {
        x.SetTextureStageState(0, D3DTSS_COLOROP, o.op);
        x.SetTextureStageState(0, D3DTSS_COLORARG0, D3DTA_TFACTOR | D3DTA_ALPHAREPLICATE);
        x.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        x.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        drawUP(x, D3DPT_TRIANGLESTRIP, xrect(px, 192, 96, 96, o.diffuse));
        const Rgbf dd = rgbfOf(o.diffuse);
        const float t = 128.0f / 255.0f;
        auto f = [&](float a1, float a2) {
            switch (o.op) {
            case D3DTOP_ADDSMOOTH:
                return a1 + a2 - a1 * a2;
            case D3DTOP_SUBTRACT:
                return a1 - a2;
            default:
                return t * a1 + (1 - t) * a2;
            }
        };
        c.probeXgfx(px + 48, 240, rgbOf(Rgbf{f(b.r, dd.r), f(b.g, dd.g), f(b.b, dd.b)}), o.what, 3);
        px += 128;
    }

    // 8. A linear YUY2 texture (4x2: a red pair, then a blue pair) addressed
    // in texels, as the NV2A samples linear formats (the movies, MA
    // 0x00206cd0): u 0..4 and v 0..2 cover it once.
    {
        xgfx::Texture* yuy2 = c.keep(x.CreateTexture(4, 2, 1, 0, D3DFMT_YUY2), "YUY2 texture");
        if (!yuy2)
            return;
        std::vector<std::byte> bytes(yuy2->levelSize(0));
        const std::uint8_t row[8] = {81, 90, 81, 240, 41, 240, 41, 110}; // BT.601: (255, 0, 0), (0, 0, 255)
        for (std::uint32_t y = 0; y < 2; ++y)
            std::memcpy(bytes.data() + std::size_t{y} * yuy2->levelPitch(0), row, sizeof row);
        yuy2->SetLevelData(0, 0, bytes);
        x.SetTexture(0, yuy2);
        stageSelect(x, 0, D3DTA_TEXTURE, D3DTA_TEXTURE);
        const std::array<XV, 4> quad{{{544, 192, 0.5f, 1, 0xFFFFFFFF, 0, 0},
                                      {608, 192, 0.5f, 1, 0xFFFFFFFF, 4, 0},
                                      {544, 288, 0.5f, 1, 0xFFFFFFFF, 0, 2},
                                      {608, 288, 0.5f, 1, 0xFFFFFFFF, 4, 2}}};
        drawUP(x, D3DPT_TRIANGLESTRIP, quad);
        c.probeXgfx(560, 240, Rgb{255, 0, 0}, "linear YUY2 texture in texels, first pair", 3);
        c.probeXgfx(592, 240, Rgb{0, 0, 255}, "linear YUY2 texture in texels, second pair", 3);
    }

    // 9-10. A cube map on generated coordinates: the camera-space normal
    // (through a texture transform turning -z to -x), and the camera-space
    // reflection vector.
    const D3DCOLOR faces[6] = {D3DCOLOR_ARGB(255, 255, 0, 0),   D3DCOLOR_ARGB(255, 0, 255, 0),
                               D3DCOLOR_ARGB(255, 0, 0, 255),   D3DCOLOR_ARGB(255, 255, 255, 0),
                               D3DCOLOR_ARGB(255, 0, 255, 255), D3DCOLOR_ARGB(255, 255, 0, 255)};
    xgfx::Texture* cube = c.keep(x.CreateCubeTexture(1, 1, 0, D3DFMT_A8R8G8B8), "cube texture");
    if (!cube)
        return;
    for (std::uint32_t f = 0; f < 6; ++f)
        cube->SetLevelData(0, f, std::as_bytes(std::span(&faces[f], 1)));
    x.SetTexture(0, cube);
    stageSelect(x, 0, D3DTA_TEXTURE, D3DTA_TEXTURE);
    x.SetRenderState(D3DRS_ZENABLE, 1);
    x.SetVertexShader(kFvfNV);
    const Mat44 turn = Mat44::rotationY(90.0f * kDegToRad);
    x.SetTransform(D3DTS_TEXTURE0, turn);
    x.SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACENORMAL);
    x.SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT3);
    x.SetTransform(D3DTS_WORLD, Mat44::identity());
    drawUP(x, D3DPT_TRIANGLESTRIP, facingQuad({-2.0f, -3.0f, 10.0f}, 0.8f, 0xFFFFFFFF));
    {
        const Vec4 v = turn.transform({0, 0, -1, 1});
        const float ax = std::fabs(v.x), ay = std::fabs(v.y), az = std::fabs(v.z);
        const int face = ax >= ay && ax >= az ? (v.x > 0 ? 0 : 1)
                         : ay >= az           ? (v.y > 0 ? 2 : 3)
                                              : (v.z > 0 ? 4 : 5);
        const Vec2 p = project({-2.0f, -3.0f, 10.0f});
        c.probeXgfx(p.x, p.y, rgbOf(rgbfOf(faces[face])), "cube map, camera-space normal, transformed", 2);
    }
    x.SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACEREFLECTIONVECTOR);
    x.SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
    drawUP(x, D3DPT_TRIANGLESTRIP, facingQuad({2.0f, -3.0f, 10.0f}, 0.8f, 0xFFFFFFFF));
    {
        // The reflection of the view ray off a surface facing the camera
        // points back along -z.
        const Vec2 p = project({2.0f, -3.0f, 10.0f});
        c.probeXgfx(p.x, p.y, rgbOf(rgbfOf(faces[5])), "cube map, reflection vector", 2);
    }
    x.Present();
}

// Texture stages that read a texture where none is set. The D3D library maps
// such a stage's D3DTA_TEXTURE to no register (MA 0x00270e30) and its stage
// setup (MA 0x00270ed0) then makes that part of the stage CURRENT * 1 (the
// diffuse colour on the first stage) with the operation's scale and bias: the
// stage passes CURRENT on, nothing reads white.
void caseXgfxUnsetStages(Ctx& c) {
    xgfx::Device& x = c.xgfx();
    const D3DCOLOR clear = D3DCOLOR_ARGB(255, 0, 0, 96);
    beginXgfx(x, clear);
    x.SetRenderState(D3DRS_LIGHTING, 0);
    x.SetRenderState(D3DRS_ZENABLE, 0);
    x.SetVertexShader(kFvfXV);
    auto disableFrom = [&](std::uint32_t first) {
        for (std::uint32_t s = first; s < 4; ++s) {
            x.SetTextureStageState(s, D3DTSS_COLOROP, D3DTOP_DISABLE);
            x.SetTextureStageState(s, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        }
    };
    auto stageOp = [&](std::uint32_t s, std::uint32_t op, std::uint32_t arg1, std::uint32_t arg2) {
        for (auto [o, a1, a2] : {std::array{D3DTSS_COLOROP, D3DTSS_COLORARG1, D3DTSS_COLORARG2},
                                 std::array{D3DTSS_ALPHAOP, D3DTSS_ALPHAARG1, D3DTSS_ALPHAARG2}}) {
            x.SetTextureStageState(s, o, op);
            x.SetTextureStageState(s, a1, arg1);
            x.SetTextureStageState(s, a2, arg2);
        }
    };
    // A leaf texture: the left column opaque green, the right one transparent.
    const D3DCOLOR leaf = D3DCOLOR_ARGB(255, 60, 200, 40);
    xgfx::Texture* tex = argbTexture(c, 2, 2, D3DFMT_A8R8G8B8, {leaf, 0, leaf, 0});
    if (!tex)
        return;
    x.SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_POINT);
    x.SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_POINT);
    x.SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
    x.SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);

    // 1. Mission01's leaf cards (MA 0x00042630 AnimatedMaterial::SetupCrossfade
    // leaves stages 1 and 2 on, the point sprites before them stage 3): stage
    // 0 MODULATE2X texture x diffuse, stage 1 BLENDFACTORALPHA (TEXTURE,
    // CURRENT) and stage 3 MODULATE2X (TEXTURE, DIFFUSE) without textures,
    // stage 2 MODULATE2X (CURRENT, DIFFUSE). Stages 1 and 3 pass CURRENT on,
    // stage 3 doubled: 8 T V^2, the transparent texels transparent, where
    // white textures drew an opaque grey square (2 V).
    const D3DCOLOR diffuse = D3DCOLOR_ARGB(124, 59, 59, 59);
    x.SetTexture(0, tex);
    stageOp(0, D3DTOP_MODULATE2X, D3DTA_TEXTURE, D3DTA_DIFFUSE);
    stageOp(1, D3DTOP_BLENDFACTORALPHA, D3DTA_TEXTURE, D3DTA_CURRENT);
    stageOp(2, D3DTOP_MODULATE2X, D3DTA_CURRENT, D3DTA_DIFFUSE);
    stageOp(3, D3DTOP_MODULATE2X, D3DTA_TEXTURE, D3DTA_DIFFUSE);
    x.SetRenderState(D3DRS_TEXTUREFACTOR, 0x82828282u);
    x.SetRenderState(D3DRS_ALPHABLENDENABLE, 1);
    x.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    x.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    x.SetRenderState(D3DRS_ALPHATESTENABLE, 1);
    x.SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
    x.SetRenderState(D3DRS_ALPHAREF, 0);
    drawUP(x, D3DPT_TRIANGLESTRIP, xrect(32, 32, 96, 96, diffuse));
    {
        const std::array<float, 4> t = float4Of(leaf), v = float4Of(diffuse);
        std::array<float, 4> r{};
        for (std::size_t i = 0; i < 4; ++i) {
            const float s0 = std::min(2.0f * t[i] * v[i], 1.0f);
            const float s2 = std::min(2.0f * s0 * v[i], 1.0f);
            r[i] = std::min(2.0f * s2, 1.0f);
        }
        const Rgbf bg = rgbfOf(clear);
        const float a = r[3];
        c.probeXgfx(
            56, 80,
            rgbOf(Rgbf{r[0] * a + bg.r * (1 - a), r[1] * a + bg.g * (1 - a), r[2] * a + bg.b * (1 - a)}),
            "leaf card: unset stages 1 and 3 pass CURRENT on", 3);
        c.probeXgfx(104, 80, rgbOf(bg), "leaf card: transparent texel stays transparent", 2);
    }
    x.SetRenderState(D3DRS_ALPHABLENDENABLE, 0);
    x.SetRenderState(D3DRS_ALPHATESTENABLE, 0);
    x.SetTexture(0, nullptr);
    disableFrom(1);

    // 2. SELECTARG1 TEXTURE on the first stage without a texture: the diffuse
    // colour.
    const D3DCOLOR d2 = D3DCOLOR_ARGB(255, 200, 40, 90);
    stageSelect(x, 0, D3DTA_TEXTURE, D3DTA_TEXTURE);
    drawUP(x, D3DPT_TRIANGLESTRIP, xrect(192, 32, 96, 96, d2));
    c.probeXgfx(240, 80, rgbOf(rgbfOf(d2)), "first stage without a texture: the diffuse colour", 2);

    // 3. The pass-on keeps the operation's output scale: MODULATE4X (TEXTURE,
    // TFACTOR) without a texture is 4 x CURRENT, whatever the factor.
    const D3DCOLOR d3 = D3DCOLOR_ARGB(255, 40, 30, 20);
    stageSelect(x, 0, D3DTA_DIFFUSE, D3DTA_DIFFUSE);
    stageOp(1, D3DTOP_MODULATE4X, D3DTA_TEXTURE, D3DTA_TFACTOR);
    x.SetRenderState(D3DRS_TEXTUREFACTOR, D3DCOLOR_ARGB(255, 0, 0, 0));
    drawUP(x, D3DPT_TRIANGLESTRIP, xrect(352, 32, 96, 96, d3));
    {
        const Rgbf d = rgbfOf(d3);
        c.probeXgfx(400, 80, rgbOf(Rgbf{4 * d.r, 4 * d.g, 4 * d.b}),
                    "MODULATE4X without a texture: 4 x CURRENT", 3);
    }

    // 4. ... and its bias: ADDSIGNED2X (TEXTURE, TFACTOR) is 2 (CURRENT - 0.5).
    const D3DCOLOR d4 = D3DCOLOR_ARGB(255, 230, 180, 140);
    stageOp(1, D3DTOP_ADDSIGNED2X, D3DTA_TEXTURE, D3DTA_TFACTOR);
    drawUP(x, D3DPT_TRIANGLESTRIP, xrect(512, 32, 96, 96, d4));
    {
        const Rgbf d = rgbfOf(d4);
        c.probeXgfx(560, 80, rgbOf(Rgbf{2 * (d.r - 0.5f), 2 * (d.g - 0.5f), 2 * (d.b - 0.5f)}),
                    "ADDSIGNED2X without a texture: 2 (CURRENT - 0.5)", 3);
    }

    // 5. BLENDTEXTUREALPHA without a texture: CURRENT, not arg1 (a white
    // texture's alpha of 1 would select the factor's red).
    const D3DCOLOR d5 = D3DCOLOR_ARGB(255, 30, 60, 90);
    stageOp(1, D3DTOP_BLENDTEXTUREALPHA, D3DTA_TFACTOR, D3DTA_CURRENT);
    x.SetRenderState(D3DRS_TEXTUREFACTOR, D3DCOLOR_ARGB(255, 255, 0, 0));
    drawUP(x, D3DPT_TRIANGLESTRIP, xrect(32, 192, 96, 96, d5));
    c.probeXgfx(80, 240, rgbOf(rgbfOf(d5)), "BLENDTEXTUREALPHA without a texture: CURRENT", 2);

    // 6. An argument the operation does not read is not looked at: SELECTARG2
    // (TEXTURE, TFACTOR) without a texture selects the factor.
    stageOp(1, D3DTOP_SELECTARG2, D3DTA_TEXTURE, D3DTA_TFACTOR);
    x.SetRenderState(D3DRS_TEXTUREFACTOR, D3DCOLOR_ARGB(255, 20, 220, 120));
    drawUP(x, D3DPT_TRIANGLESTRIP, xrect(192, 192, 96, 96, d5));
    c.probeXgfx(240, 240, Rgb{20, 220, 120}, "SELECTARG2 reads only arg2", 2);
    disableFrom(1);
    x.Present();
}

void caseXgfxFog(Ctx& c) {
    xgfx::Device& x = c.xgfx();
    beginXgfx(x, D3DCOLOR_ARGB(255, 0, 0, 0));
    x.SetRenderState(D3DRS_LIGHTING, 0);
    stageSelect(x, 0, D3DTA_DIFFUSE, D3DTA_DIFFUSE);
    x.SetRenderState(D3DRS_FOGENABLE, 1);
    x.SetRenderState(D3DRS_FOGCOLOR, D3DCOLOR_ARGB(0, 0, 0, 255));
    x.SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_LINEAR);
    x.SetRenderState(D3DRS_FOGSTART, FtoDW(20.0f));
    x.SetRenderState(D3DRS_FOGEND, FtoDW(150.0f));
    x.SetVertexShader(kFvfNV);
    x.SetTransform(D3DTS_WORLD, Mat44::identity());
    const Rgbf white{1, 1, 1}, fog{0, 0, 1};
    auto mix = [&](float f) {
        f = std::clamp(f, 0.0f, 1.0f);
        return Rgbf{fog.r + (white.r - fog.r) * f, fog.g + (white.g - fog.g) * f,
                    fog.b + (white.b - fog.b) * f};
    };
    // Linear table fog in world units (the game's, MA 0x000342f0).
    const float depths[] = {10.0f, 60.0f, 100.0f, 140.0f, 190.0f};
    float xs = -0.6f;
    for (float z : depths) {
        const Vec3 centre{xs * z, 0.25f * z, z};
        drawUP(x, D3DPT_TRIANGLESTRIP, facingQuad(centre, 0.06f * z, 0xFFFFFFFF));
        const Vec2 p = project(centre);
        c.probeXgfx(p.x, p.y, rgbOf(mix((150.0f - z) / 130.0f)), std::format("linear fog at {}", z), 3);
        xs += 0.3f;
    }
    // EXP with density 0.01 at 50 units.
    x.SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_EXP);
    x.SetRenderState(D3DRS_FOGDENSITY, FtoDW(0.01f));
    {
        const Vec3 centre{-0.3f * 50.0f, -0.25f * 50.0f, 50.0f};
        drawUP(x, D3DPT_TRIANGLESTRIP, facingQuad(centre, 3.0f, 0xFFFFFFFF));
        const Vec2 p = project(centre);
        c.probeXgfx(p.x, p.y, rgbOf(mix(std::exp(-0.5f))), "exp fog", 3);
    }
    // Pre-transformed vertices fog by w = 1 / rhw.
    x.SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_LINEAR);
    x.SetVertexShader(kFvfXV);
    drawUP(x, D3DPT_TRIANGLESTRIP, xrect(420, 340, 120, 100, 0xFFFFFFFF, 1.0f / 80.0f));
    c.probeXgfx(480, 390, rgbOf(mix((150.0f - 80.0f) / 130.0f)), "pre-transformed fog", 3);
    x.SetRenderState(D3DRS_FOGENABLE, 0);
    x.Present();
}

void caseXgfxStencil(Ctx& c) {
    // The game's z-fail shadow volumes (MA 0x0004f1e0) and darkening
    // rectangle (MA 0x0004fc70, 0x00047a20) through xgfx render states.
    xgfx::Device& x = c.xgfx();
    beginXgfx(x, D3DCOLOR_ARGB(255, 0, 0, 0));
    x.SetRenderState(D3DRS_LIGHTING, 0);
    stageSelect(x, 0, D3DTA_DIFFUSE, D3DTA_DIFFUSE);
    x.SetVertexShader(kFvfNV);
    x.SetTransform(D3DTS_WORLD, Mat44::identity());
    const D3DCOLOR floorColor = D3DCOLOR_ARGB(255, 200, 160, 120);
    drawUP(x, D3DPT_TRIANGLESTRIP, facingQuad({0, 0, 50}, 40.0f, floorColor));

    // A box x, y -5..5, z 40..60; faces wound clockwise seen from outside.
    const float lo = -5, hi = 5, zn = 40, zf = 60;
    const NV corners[8] = {{lo, lo, zn, 0, 0, 0, 0}, {hi, lo, zn, 0, 0, 0, 0}, {hi, hi, zn, 0, 0, 0, 0},
                           {lo, hi, zn, 0, 0, 0, 0}, {lo, lo, zf, 0, 0, 0, 0}, {hi, lo, zf, 0, 0, 0, 0},
                           {hi, hi, zf, 0, 0, 0, 0}, {lo, hi, zf, 0, 0, 0, 0}};
    const std::uint16_t box[36] = {0, 3, 2, 0, 2, 1,  // near (-z): seen from -z, clockwise
                                   4, 5, 6, 4, 6, 7,  // far (+z)
                                   0, 1, 5, 0, 5, 4,  // bottom (-y)
                                   3, 7, 6, 3, 6, 2,  // top (+y)
                                   0, 4, 7, 0, 7, 3,  // left (-x)
                                   1, 2, 6, 1, 6, 5}; // right (+x)
    x.SetRenderState(D3DRS_COLORWRITEENABLE, 0);
    x.SetRenderState(D3DRS_ZWRITEENABLE, 0);
    x.SetRenderState(D3DRS_STENCILENABLE, 1);
    x.SetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
    x.SetRenderState(D3DRS_STENCILREF, 1);
    x.SetRenderState(D3DRS_ZFUNC, D3DCMP_GREATER);
    x.SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
    x.SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_INCR);
    x.DrawIndexedVerticesUP(D3DPT_TRIANGLELIST, 36, box, corners, sizeof(NV));
    x.SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
    x.SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_DECR);
    x.DrawIndexedVerticesUP(D3DPT_TRIANGLELIST, 36, box, corners, sizeof(NV));
    // The darkening rectangle where stencil != 0.
    x.SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
    x.SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    x.SetRenderState(D3DRS_ZENABLE, 0);
    x.SetRenderState(D3DRS_STENCILFUNC, D3DCMP_NOTEQUAL);
    x.SetRenderState(D3DRS_STENCILREF, 0);
    x.SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
    x.SetRenderState(D3DRS_ALPHABLENDENABLE, 1);
    x.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    x.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    x.SetVertexShader(kFvfXV);
    drawUP(x, D3DPT_TRIANGLESTRIP, xrect(0, 0, 640, 480, D3DCOLOR_ARGB(128, 0, 0, 0)));
    x.SetRenderState(D3DRS_ALPHABLENDENABLE, 0);
    x.SetRenderState(D3DRS_STENCILENABLE, 0);
    x.SetRenderState(D3DRS_ZENABLE, 1);
    x.SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
    x.SetRenderState(D3DRS_ZWRITEENABLE, 1);

    const Rgbf f = rgbfOf(floorColor);
    const float k = 1.0f - 128.0f / 255.0f;
    const Rgb dark = rgbOf(Rgbf{f.r * k, f.g * k, f.b * k});
    const Vec2 inside = project({0, 0, 50});
    c.probeXgfx(inside.x, inside.y, dark, "inside the volume: shadowed", 3);
    // Within the box's outline but where the floor is outside the volume
    // (x / z between 0.1 and 0.125): not shadowed.
    const Vec2 rim = project({5.6f, 0, 50});
    c.probeXgfx(rim.x, rim.y, rgbOf(f), "box outline beyond the floor intersection: lit", 3);
    const Vec2 outside = project({15, 5, 50});
    c.probeXgfx(outside.x, outside.y, rgbOf(f), "outside: lit", 3);
    x.Present();
}

void caseXgfxPoints(Ctx& c) {
    xgfx::Device& x = c.xgfx();
    beginXgfx(x, D3DCOLOR_ARGB(255, 0, 0, 0));
    x.SetRenderState(D3DRS_LIGHTING, 0);
    x.SetRenderState(D3DRS_ZENABLE, 0);
    const std::vector<D3DCOLOR> quadrants = {D3DCOLOR_ARGB(255, 255, 0, 0), D3DCOLOR_ARGB(255, 0, 255, 0),
                                             D3DCOLOR_ARGB(255, 0, 0, 255), D3DCOLOR_ARGB(255, 255, 255, 0)};
    xgfx::Texture* t = argbTexture(c, 2, 2, D3DFMT_A8R8G8B8, quadrants);
    xgfx::Texture* other =
        argbTexture(c, 2, 2, D3DFMT_A8R8G8B8, std::vector<D3DCOLOR>(4, D3DCOLOR_ARGB(255, 255, 0, 255)));
    if (!t || !other)
        return;
    // With point sprites the D3D library's texture stages start at stage 3
    // (MA 0x00270ed0), where the game binds its particles' texture and
    // operations (MA 0x0003a170 PointSpriteMesh's pass parameter): stages
    // 0-2, here a magenta texture and a constant colour, do not run.
    x.SetTexture(0, other);
    stageSelect(x, 0, D3DTA_TEXTURE, D3DTA_TEXTURE);
    stageSelect(x, 1, D3DTA_TFACTOR, D3DTA_TFACTOR);
    x.SetRenderState(D3DRS_TEXTUREFACTOR, D3DCOLOR_ARGB(255, 0, 255, 255));
    x.SetTexture(3, t);
    x.SetTextureStageState(3, D3DTSS_MAGFILTER, D3DTEXF_POINT);
    x.SetTextureStageState(3, D3DTSS_MINFILTER, D3DTEXF_POINT);
    x.SetTextureStageState(3, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
    x.SetTextureStageState(3, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
    x.SetTextureStageState(3, D3DTSS_COLOROP, D3DTOP_MODULATE);
    x.SetTextureStageState(3, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    x.SetTextureStageState(3, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    x.SetTextureStageState(3, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    x.SetTextureStageState(3, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    x.SetTextureStageState(3, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    x.SetRenderState(D3DRS_POINTSPRITEENABLE, 1);
    x.SetRenderState(D3DRS_POINTSIZE, FtoDW(48.0f)); // back-buffer pixels: 24 scene pixels
    x.SetRenderState(D3DRS_POINTSIZE_MAX, FtoDW(256.0f));
    x.SetVertexShader(kFvfXV);
    const std::array<XV, 2> pts = {
        {{120, 120, 0.5f, 1, 0xFFFFFFFF, 0, 0}, {260, 120, 0.5f, 1, 0xFF808080, 0, 0}}};
    x.DrawVerticesUP(D3DPT_POINTLIST, 2, pts.data(), sizeof(XV));
    // The sprite's quadrants are the texture's (texel (0,0) at the top-left).
    for (int q = 0; q < 4; ++q) {
        const float dx = (q & 1) ? 12.0f : -12.0f, dy = (q & 2) ? 12.0f : -12.0f;
        c.probeXgfx(120 + dx, 120 + dy, rgbOf(rgbfOf(quadrants[static_cast<std::size_t>(q)])),
                    std::format("sprite quadrant {}", q), 2);
    }
    {
        const Rgbf h = rgbfOf(quadrants[3]);
        const float g = 128.0f / 255.0f;
        c.probeXgfx(260 + 12, 120 + 12, rgbOf(Rgbf{h.r * g, h.g * g, h.b * g}), "sprite modulated by diffuse",
                    3);
    }
    c.probeXgfx(120 + 34, 120, {0, 0, 0}, "outside the sprite", 2);

    // POINTSCALEENABLE: size = height * size * sqrt(1 / (A + B d + C d^2)),
    // here 480 * 0.5 / 10 = 24 back-buffer pixels.
    x.SetTexture(0, nullptr);
    x.SetTexture(3, nullptr);
    stageSelect(x, 0, D3DTA_DIFFUSE, D3DTA_DIFFUSE);
    x.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    x.SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    x.SetRenderState(D3DRS_POINTSPRITEENABLE, 0);
    x.SetRenderState(D3DRS_POINTSCALEENABLE, 1);
    x.SetRenderState(D3DRS_POINTSIZE, FtoDW(0.5f));
    x.SetRenderState(D3DRS_POINTSCALE_A, FtoDW(0.0f));
    x.SetRenderState(D3DRS_POINTSCALE_B, FtoDW(0.0f));
    x.SetRenderState(D3DRS_POINTSCALE_C, FtoDW(1.0f));
    x.SetVertexShader(Fvf::XYZ | Fvf::Diffuse);
    x.SetTransform(D3DTS_WORLD, Mat44::identity());
    struct PV {
        float x, y, z;
        D3DCOLOR color;
    };
    const PV p3 = {2.0f, -1.5f, 10.0f, D3DCOLOR_ARGB(255, 40, 200, 90)};
    x.DrawVerticesUP(D3DPT_POINTLIST, 1, &p3, sizeof(PV));
    const Vec2 p = project({p3.x, p3.y, p3.z});
    c.probeXgfx(p.x, p.y, rgbOf(rgbfOf(p3.color)), "scaled point centre", 2);
    c.probeXgfx(p.x + 8, p.y + 8, rgbOf(rgbfOf(p3.color)), "scaled point inside", 2);
    c.probeXgfx(p.x + 18, p.y, {0, 0, 0}, "scaled point outside", 2);
    x.SetRenderState(D3DRS_POINTSCALEENABLE, 0);

    // The game's particle sprites, when its executable is at hand: MA
    // 0x00041f30 PointSpriteMesh::Draw's program 0x00345cb0 and declaration
    // 0x00345d54 ({x, y, z, size, D3DCOLOR}, oPts = size * c4.x / w), the
    // material's stage (BaseMaterial MODULATE2X texture x diffuse) at stage 3
    // and an earlier draw's stage 0 left magenta.
    if (auto xbe = gameXbe()) {
        std::string error;
        const auto words = loadEmbeddedVertexProgramWords(*xbe, 0x00345cb0, &error);
        const auto decl = loadEmbeddedDeclaration(*xbe, 0x00345d54, &error);
        std::uint32_t handle = 0;
        if (!words || !decl || !x.CreateVertexShader(decl->data(), words->data(), &handle)) {
            c.errors().push_back("retail program 0x00345cb0: " + (error.empty() ? x.lastError() : error));
        } else {
            x.SetVertexShader(handle);
            x.SetTexture(0, other);
            stageSelect(x, 0, D3DTA_TEXTURE, D3DTA_TEXTURE);
            x.SetTexture(3, t);
            x.SetTextureStageState(3, D3DTSS_COLOROP, D3DTOP_MODULATE2X);
            x.SetRenderState(D3DRS_POINTSPRITEENABLE, 1);
            x.SetRenderState(D3DRS_POINTSCALEENABLE, 1);
            setTransformConstants(x, Mat44::identity());
            const float c4[4] = {480.0f, 0.0f, 0.0f, 1.0f};
            x.SetVertexShaderConstant(4, c4, 1);
            const float c80[4] = {0.5f, 1.0f, 0.0f, 0.0f};
            x.SetVertexShaderConstant(80, c80, 1);
            struct SV {
                float x, y, z, size;
                D3DCOLOR color;
            };
            const SV sprite = {-2.5f, 1.5f, 10.0f, 1.0f, D3DCOLOR_ARGB(255, 128, 128, 128)};
            x.DrawVerticesUP(D3DPT_POINTLIST, 1, &sprite, sizeof(SV));
            x.SetRenderState(D3DRS_POINTSCALEENABLE, 0);
            x.SetRenderState(D3DRS_POINTSPRITEENABLE, 0);
            nv::ExecutionState st = referenceState(x);
            st.inputs[0] = {sprite.x, sprite.y, sprite.z, 1.0f};
            st.inputs[1] = {sprite.size, 0, 0, 1};
            st.inputs[2] = float4Of(sprite.color);
            nv::execute(*x.vertexProgram(handle), st);
            const float cx = st.outputs[nv::Out::Pos][0], cy = st.outputs[nv::Out::Pos][1];
            const float quarter = st.outputs[nv::Out::Pts][0] * 0.25f; // 12 back-buffer pixels
            const float g = 2.0f * 128.0f / 255.0f;
            for (int q = 0; q < 4; ++q) {
                const float dx = (q & 1) ? quarter : -quarter, dy = (q & 2) ? quarter : -quarter;
                const Rgbf h = rgbfOf(quadrants[static_cast<std::size_t>(q)]);
                c.probeXgfx(
                    cx + dx, cy + dy,
                    rgbOf(Rgbf{std::min(h.r * g, 1.0f), std::min(h.g * g, 1.0f), std::min(h.b * g, 1.0f)}),
                    std::format("retail particle sprite quadrant {}", q), 3);
            }
            c.probeXgfx(cx + 3 * quarter, cy, {0, 0, 0}, "retail particle sprite outside", 2);
        }
        x.SetVertexShader(0);
    }
    x.Present();
}

// The NV2A draws no point larger than 63.875 back-buffer pixels (its u6.3
// point size register; MA 0x0026d7f0 limits what it writes there to 0x1ff):
// a program's oPts, the fixed function's size and the attenuated size are
// all held to it in back-buffer pixels, before the scale to the target, so
// a point the size of the screen height (oPts = c4.x = 480, as the particle
// program gives a sprite of size 1 at w = 1) is 64/480 of the screen high.
void caseXgfxPointLimit(Ctx& c) {
    xgfx::Device& x = c.xgfx();
    beginXgfx(x, D3DCOLOR_ARGB(255, 0, 0, 0));
    x.SetRenderState(D3DRS_LIGHTING, 0);
    x.SetRenderState(D3DRS_ZENABLE, 0);
    // The particles' states (MA 0x00041f30): point sprites and POINTSCALEENABLE
    // on; stage 3, where sprites start, passes the diffuse colour. A
    // POINTSIZE_MAX above the limit does not lift it.
    stageSelect(x, 3, D3DTA_DIFFUSE, D3DTA_DIFFUSE);
    x.SetRenderState(D3DRS_POINTSPRITEENABLE, 1);
    x.SetRenderState(D3DRS_POINTSCALEENABLE, 1);
    x.SetRenderState(D3DRS_POINTSIZE_MAX, FtoDW(256.0f));
    const float limitHalf = kMaxPointSize * 0.5f; // 31.94 back-buffer pixels: 15.97 scene pixels
    // A square point of half-size `half` (back-buffer pixels) at (cx, cy):
    // its colour 6 pixels inside each edge, black 6 pixels beyond.
    auto probeSquare = [&](float cx, float cy, float half, D3DCOLOR color, const std::string& what) {
        const Rgb want = rgbOf(rgbfOf(color));
        c.probeXgfx(cx, cy, want, what + " centre", 2);
        const float in = half - 6.0f, out = half + 6.0f;
        const float dirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (int k = 0; k < 4; ++k) {
            const float dx = dirs[k][0], dy = dirs[k][1];
            c.probeXgfx(cx + dx * in, cy + dy * in, want, std::format("{} inside {}", what, k), 2);
            c.probeXgfx(cx + dx * out, cy + dy * out, {0, 0, 0}, std::format("{} outside {}", what, k), 2);
        }
    };

    // Programs: oPts = c4.x, oD0 = v2, and one without oPts (the point size
    // register's: POINTSIZE clamped to MIN..MAX without POINTSCALEENABLE).
    auto program = [&](bool writesPts) {
        ProgramBuilder p;
        p.transform(2, 0, 0);
        nv::Instruction& d0 = p.mac(nv::MacOp::Mov, kV);
        d0.input = 2;
        ProgramBuilder::out(d0, nv::Out::D0);
        ProgramBuilder::out(p.mac(nv::MacOp::Mov, r(2)), nv::Out::Pos);
        if (writesPts) {
            nv::Instruction& pts = p.mac(nv::MacOp::Mov, kC);
            pts.constant = nv::kConstantBias + 4;
            ProgramBuilder::out(pts, nv::Out::Pts, 8);
        }
        p.epilogue();
        const std::uint32_t decl[] = {D3DVSD_STREAM(0), D3DVSD_REG(0, D3DVSDT_FLOAT3),
                                      D3DVSD_REG(2, D3DVSDT_D3DCOLOR), D3DVSD_END};
        const auto words = p.words();
        std::uint32_t handle = 0;
        if (!x.CreateVertexShader(decl, words.data(), &handle))
            c.errors().push_back("CreateVertexShader (point limit): " + x.lastError());
        return handle;
    };
    const std::uint32_t withPts = program(true), withoutPts = program(false);
    if (!withPts || !withoutPts)
        return;
    struct PV {
        float x, y, z;
        D3DCOLOR color;
    };
    setTransformConstants(x, Mat44::identity());
    auto drawProgramPoint = [&](std::uint32_t handle, const PV& v, float c4x, float expectedSize,
                                const char* what) {
        x.SetVertexShader(handle);
        const float c4[4] = {c4x, 0.0f, 0.0f, 1.0f};
        x.SetVertexShaderConstant(4, c4, 1);
        x.DrawVerticesUP(D3DPT_POINTLIST, 1, &v, sizeof(PV));
        nv::ExecutionState st = referenceState(x);
        st.inputs[0] = {v.x, v.y, v.z, 1.0f};
        st.inputs[2] = float4Of(v.color);
        nv::execute(*x.vertexProgram(handle), st);
        probeSquare(st.outputs[nv::Out::Pos][0], st.outputs[nv::Out::Pos][1], expectedSize * 0.5f, v.color,
                    what);
    };
    // 480 back-buffer pixels asked for (960 at a 960-line target): 63.875.
    drawProgramPoint(withPts, {-4.5f, 2.5f, 10.0f, D3DCOLOR_ARGB(255, 230, 120, 30)}, 480.0f, kMaxPointSize,
                     "program oPts 480");
    // A size under the limit is kept and scaled to the target: 20 back-buffer
    // pixels are 10 scene pixels.
    drawProgramPoint(withPts, {0.0f, 2.5f, 10.0f, D3DCOLOR_ARGB(255, 60, 200, 90)}, 20.0f, 20.0f,
                     "program oPts 20");
    x.SetRenderState(D3DRS_POINTSCALEENABLE, 0);
    x.SetRenderState(D3DRS_POINTSIZE, FtoDW(200.0f));
    drawProgramPoint(withoutPts, {4.5f, 2.5f, 10.0f, D3DCOLOR_ARGB(255, 80, 110, 240)}, 0.0f, kMaxPointSize,
                     "program without oPts, POINTSIZE 200");
    x.SetVertexShader(0);

    // The fixed function: POINTSIZE 200 without scaling, and about 179 from
    // POINTSCALEENABLE (480 * 4 / sqrt(C d^2), d the eye distance 10.7).
    x.SetVertexShader(kFvfXV);
    const XV fixedPoint = {200, 340, 0.5f, 1, D3DCOLOR_ARGB(255, 240, 220, 40), 0, 0};
    x.DrawVerticesUP(D3DPT_POINTLIST, 1, &fixedPoint, sizeof(XV));
    probeSquare(fixedPoint.x, fixedPoint.y, limitHalf, fixedPoint.color, "fixed POINTSIZE 200");
    x.SetRenderState(D3DRS_POINTSCALEENABLE, 1);
    x.SetRenderState(D3DRS_POINTSIZE, FtoDW(4.0f));
    x.SetRenderState(D3DRS_POINTSCALE_A, FtoDW(0.0f));
    x.SetRenderState(D3DRS_POINTSCALE_B, FtoDW(0.0f));
    x.SetRenderState(D3DRS_POINTSCALE_C, FtoDW(1.0f));
    x.SetVertexShader(Fvf::XYZ | Fvf::Diffuse);
    x.SetTransform(D3DTS_WORLD, Mat44::identity());
    const PV scaled = {3.0f, -2.5f, 10.0f, D3DCOLOR_ARGB(255, 220, 60, 220)};
    x.DrawVerticesUP(D3DPT_POINTLIST, 1, &scaled, sizeof(PV));
    const Vec2 sp = project({scaled.x, scaled.y, scaled.z});
    probeSquare(sp.x, sp.y, limitHalf, scaled.color, "fixed scaled 179");
    x.SetRenderState(D3DRS_POINTSCALEENABLE, 0);
    x.SetRenderState(D3DRS_POINTSPRITEENABLE, 0);
    x.Present();
}

void caseXgfxVertexProgram(Ctx& c) {
    xgfx::Device& x = c.xgfx();
    beginXgfx(x, D3DCOLOR_ARGB(255, 0, 0, 0));
    x.SetRenderState(D3DRS_LIGHTING, 0);
    for (std::uint32_t s = 0; s < 4; ++s) {
        x.SetTextureStageState(s, D3DTSS_MAGFILTER, D3DTEXF_POINT);
        x.SetTextureStageState(s, D3DTSS_MINFILTER, D3DTEXF_POINT);
        x.SetTextureStageState(s, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
        x.SetTextureStageState(s, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
    }
    std::vector<D3DCOLOR> a;
    for (int j = 0; j < 4; ++j)
        for (int i = 0; i < 4; ++i)
            a.push_back(texelA(i, j) | 0xFF000000u);
    xgfx::Texture* tex = argbTexture(c, 4, 4, D3DFMT_A8R8G8B8, a);
    if (!tex)
        return;

    // Program A (the shape of the game's simplest): transform, texture
    // coordinates, a constant colour, oFog = w, the screen-space epilogue.
    ProgramBuilder pa;
    pa.transform(0, 0, 0);
    nv::Instruction& t0 = pa.mac(nv::MacOp::Mov, kV);
    t0.input = 9;
    ProgramBuilder::out(t0, nv::Out::T0);
    ProgramBuilder::out(pa.mac(nv::MacOp::Mov, r(0)), nv::Out::Pos);
    nv::Instruction& col = pa.mac(nv::MacOp::Mov, kC);
    col.constant = nv::kConstantBias + 16;
    ProgramBuilder::out(col, nv::Out::D0);
    ProgramBuilder::out(pa.mac(nv::MacOp::Mov, r(0, "wwww")), nv::Out::Fog, 8);
    pa.epilogue();
    const std::uint32_t declA[] = {D3DVSD_STREAM(0), D3DVSD_REG(0, D3DVSDT_FLOAT3),
                                   D3DVSD_REG(9, D3DVSDT_FLOAT2), D3DVSD_END};
    const auto wordsA = pa.words();
    std::uint32_t handleA = 0;
    if (!x.CreateVertexShader(declA, wordsA.data(), &handleA)) {
        c.errors().push_back("CreateVertexShader A: " + x.lastError());
        return;
    }
    struct PV {
        float x, y, z, u, v;
    };
    const float tint[4] = {0.8f, 0.6f, 0.4f, 1.0f};
    auto drawTexturedQuad = [&](std::uint32_t handle, const Vec3& centre, float s, const char* what,
                                const nv::VertexProgram& program, auto vertexOf) {
        x.SetVertexShader(handle);
        x.SetTexture(0, tex);
        x.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
        x.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        x.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        x.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        x.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
        setTransformConstants(x, Mat44::translation(centre));
        x.SetVertexShaderConstant(16, tint, 1);
        const std::array verts = {vertexOf(-s, s, 0.0f, 0.0f), vertexOf(s, s, 1.0f, 0.0f),
                                  vertexOf(-s, -s, 0.0f, 1.0f), vertexOf(s, -s, 1.0f, 1.0f)};
        x.DrawVerticesUP(D3DPT_TRIANGLESTRIP, 4, verts.data(), sizeof(verts[0]));
        // Each texel's centre, placed by the CPU reference of the program.
        nv::ExecutionState st = referenceState(x);
        for (int j = 0; j < 4; ++j) {
            for (int i = 0; i < 4; ++i) {
                const float u = (static_cast<float>(i) + 0.5f) / 4.0f,
                            v = (static_cast<float>(j) + 0.5f) / 4.0f;
                st.inputs[0] = {-s + 2 * s * u, s - 2 * s * v, 0.0f, 1.0f};
                st.inputs[2] = {0, 0, -1, 1};
                st.inputs[9] = {u, v, 0.0f, 1.0f};
                nv::execute(program, st);
                const Rgbf t = rgbfOf(texelA(i, j));
                const auto& d = st.outputs[nv::Out::D0];
                c.probeXgfx(st.outputs[nv::Out::Pos][0], st.outputs[nv::Out::Pos][1],
                            rgbOf(Rgbf{t.r * d[0], t.g * d[1], t.b * d[2]}),
                            std::format("{} texel {},{}", what, i, j), 3);
            }
        }
    };
    drawTexturedQuad(handleA, {-3.0f, 1.5f, 10.0f}, 1.2f, "program A", *x.vertexProgram(handleA),
                     [](float px, float py, float u, float v) { return PV{px, py, 0.0f, u, v}; });

    // Program B (the particle program's shape): point sizes from oPts =
    // size * c4.x / w, a paired MOV + RCP, oD0 from a D3DCOLOR input.
    ProgramBuilder pb;
    pb.transform(2, 0, 0);
    nv::Instruction& b1 = pb.mac(nv::MacOp::Mov, kV);
    b1.input = 2;
    ProgramBuilder::out(b1, nv::Out::D0);
    b1.ilu = nv::IluOp::Rcp;
    b1.c = r(2, "wwww");
    b1.iluMask = 8;
    ProgramBuilder::out(pb.mac(nv::MacOp::Mov, r(2, "wwww")), nv::Out::Fog, 8);
    nv::Instruction& b3 = pb.mac(nv::MacOp::Mul, r(1), kC);
    b3.constant = nv::kConstantBias + 4;
    b3.temp = 3;
    b3.macMask = 8;
    nv::Instruction& b4 = pb.mac(nv::MacOp::Mov, r(2));
    ProgramBuilder::out(b4, nv::Out::Pos);
    nv::Instruction& b5 = pb.mac(nv::MacOp::Mul, r(3), kV);
    b5.input = 1;
    ProgramBuilder::out(b5, nv::Out::Pts, 8);
    pb.epilogue();
    const std::uint32_t declB[] = {D3DVSD_STREAM(0), D3DVSD_REG(0, D3DVSDT_FLOAT3),
                                   D3DVSD_REG(1, D3DVSDT_FLOAT1), D3DVSD_REG(2, D3DVSDT_D3DCOLOR),
                                   D3DVSD_END};
    const auto wordsB = pb.words();
    std::uint32_t handleB = 0;
    if (!x.CreateVertexShader(declB, wordsB.data(), &handleB)) {
        c.errors().push_back("CreateVertexShader B: " + x.lastError());
        return;
    }
    {
        x.SetVertexShader(handleB);
        x.SetTexture(0, nullptr);
        stageSelect(x, 0, D3DTA_DIFFUSE, D3DTA_DIFFUSE);
        x.SetRenderState(D3DRS_POINTSPRITEENABLE, 1);
        x.SetRenderState(D3DRS_POINTSIZE_MAX, FtoDW(256.0f));
        setTransformConstants(x, Mat44::identity());
        const float c4[4] = {480.0f, 0.0f, 0.0f, 1.0f};
        x.SetVertexShaderConstant(4, c4, 1);
        struct BV {
            float x, y, z, size;
            D3DCOLOR color;
        };
        const BV point = {3.0f, 1.5f, 10.0f, 1.0f, D3DCOLOR_ARGB(255, 230, 120, 30)};
        x.DrawVerticesUP(D3DPT_POINTLIST, 1, &point, sizeof(BV));
        x.SetRenderState(D3DRS_POINTSPRITEENABLE, 0);
        nv::ExecutionState st = referenceState(x);
        st.inputs[0] = {point.x, point.y, point.z, 1.0f};
        st.inputs[1] = {point.size, 0, 0, 1};
        st.inputs[2] = float4Of(point.color);
        nv::execute(*x.vertexProgram(handleB), st);
        const float cx = st.outputs[nv::Out::Pos][0], cy = st.outputs[nv::Out::Pos][1];
        const float half = st.outputs[nv::Out::Pts][0] * 0.5f; // 24 back-buffer pixels
        const Rgb want = rgbOf(rgbfOf(point.color));
        c.probeXgfx(cx, cy, want, "program point sprite centre", 2);
        c.probeXgfx(cx + half - 6, cy + half - 6, want, "program point sprite inside", 2);
        c.probeXgfx(cx + half + 6, cy, {0, 0, 0}, "program point sprite outside", 2);
    }

    // Program C: a0-relative constants and the ILU/MAC operations, each
    // quad's colour computed on the CPU from the same program.
    ProgramBuilder pc;
    pc.transform(12, 0, 0); // dp4 into oPos (r12) directly
    nv::Instruction& arl = pc.mac(nv::MacOp::Arl, kV);
    arl.input = 1;
    nv::Instruction& rel = pc.mac(nv::MacOp::Mov, kC);
    rel.constant = nv::kConstantBias + 20;
    rel.relative = true;
    rel.temp = 5;
    rel.macMask = 0xF;
    nv::Instruction& lit = pc.ilu(nv::IluOp::Lit, kC); // r6 = lit(c30)
    lit.constant = nv::kConstantBias + 30;
    lit.temp = 6;
    lit.iluMask = 0xF;
    nv::Instruction& ex = pc.ilu(nv::IluOp::Exp, reg(nv::RegisterFile::Constant, 0, "yyyy"));
    ex.constant = nv::kConstantBias + 30;
    ex.temp = 7;
    ex.iluMask = 0xF;
    nv::Instruction& lg = pc.ilu(nv::IluOp::Log, reg(nv::RegisterFile::Constant, 0, "zzzz"));
    lg.constant = nv::kConstantBias + 30;
    lg.temp = 8;
    lg.iluMask = 0xF;
    nv::Instruction& dst = pc.mac(nv::MacOp::Dst, r(6), r(7)); // (1, r6.y * r7.y, r6.z, r7.w)
    dst.temp = 9;
    dst.macMask = 0xF;
    nv::Instruction& g1 = pc.mac(nv::MacOp::Mul, r(9, "yyyy"), kC); // r10.x = r9.y * c31.x
    g1.constant = nv::kConstantBias + 31;
    g1.temp = 10;
    g1.macMask = 8;
    nv::Instruction& g2 = pc.mac(nv::MacOp::Mul, r(8, "yyyy"), reg(nv::RegisterFile::Constant, 0, "wwww"));
    g2.constant = nv::kConstantBias + 31; // r10.y = r8.y * c31.w
    g2.temp = 10;
    g2.macMask = 4;
    nv::Instruction& g3 = pc.mac(nv::MacOp::Slt, r(6, "zzzz"), reg(nv::RegisterFile::Constant, 0, "xxxx"));
    g3.constant = nv::kConstantBias + 31; // r10.z = r6.z < c31.x
    g3.temp = 10;
    g3.macMask = 2;
    nv::Instruction& sum = pc.mac(nv::MacOp::Mad, r(5), kC, r(10)); // oD0.xyz = r5 * c31 + r10
    sum.constant = nv::kConstantBias + 31;
    ProgramBuilder::out(sum, nv::Out::D0, 0xE);
    pc.epilogue();
    const std::uint32_t declC[] = {D3DVSD_STREAM(0), D3DVSD_REG(0, D3DVSDT_FLOAT3),
                                   D3DVSD_REG(1, D3DVSDT_FLOAT1), D3DVSD_END};
    const auto wordsC = pc.words();
    std::uint32_t handleC = 0;
    if (!x.CreateVertexShader(declC, wordsC.data(), &handleC)) {
        c.errors().push_back("CreateVertexShader C: " + x.lastError());
        return;
    }
    {
        x.SetVertexShader(handleC);
        setTransformConstants(x, Mat44::identity());
        const float colors[3][4] = {{0.9f, 0.1f, 0.2f, 1}, {0.1f, 0.8f, 0.3f, 1}, {0.2f, 0.3f, 0.9f, 1}};
        x.SetVertexShaderConstant(20, colors, 3);
        const float c30[4] = {0.5f, 0.25f, 6.0f, 2.0f};
        const float c31[4] = {0.5f, 0.5f, 0.5f, 0.25f};
        x.SetVertexShaderConstant(30, c30, 1);
        x.SetVertexShaderConstant(31, c31, 1);
        struct CV {
            float x, y, z, index;
        };
        for (int q = 0; q < 3; ++q) {
            const float cx = -3.0f + 3.0f * static_cast<float>(q), cy = -2.0f, s = 0.8f;
            const float idx = static_cast<float>(q) + 0.25f; // ARL floors
            const std::array<CV, 4> v = {{{cx - s, cy + s, 10, idx},
                                          {cx + s, cy + s, 10, idx},
                                          {cx - s, cy - s, 10, idx},
                                          {cx + s, cy - s, 10, idx}}};
            x.DrawVerticesUP(D3DPT_TRIANGLESTRIP, 4, v.data(), sizeof(CV));
            nv::ExecutionState st = referenceState(x);
            st.inputs[0] = {cx, cy, 10, 1};
            st.inputs[1] = {idx, 0, 0, 1};
            nv::execute(*x.vertexProgram(handleC), st);
            const auto& d = st.outputs[nv::Out::D0];
            c.probeXgfx(st.outputs[nv::Out::Pos][0], st.outputs[nv::Out::Pos][1],
                        rgbOf(std::array<float, 4>{std::clamp(d[0], 0.0f, 1.0f), std::clamp(d[1], 0.0f, 1.0f),
                                                   std::clamp(d[2], 0.0f, 1.0f), 1.0f}),
                        std::format("program C quad {} (a0 {})", q, st.a0), 3);
        }
    }

    // One small program per remaining operation (r2 = c40 first; the result
    // goes to oD0), each quad's colour from the CPU reference.
    {
        const float c40[4] = {0.2f, 0.4f, 0.6f, 0.8f};
        const float c41[4] = {0.5f, 0.3f, 0.7f, 0.1f};
        const float c42[4] = {4.0f, 16.0f, 0.25f, 2.0f};
        struct OpCase {
            const char* what;
            nv::MacOp mac;
            nv::IluOp ilu;
            bool useC; // the second operand in C (ADD) rather than B
        };
        const OpCase ops[] = {
            {"add", nv::MacOp::Add, nv::IluOp::Nop, true},  {"dp3", nv::MacOp::Dp3, nv::IluOp::Nop, false},
            {"dph", nv::MacOp::Dph, nv::IluOp::Nop, false}, {"min", nv::MacOp::Min, nv::IluOp::Nop, false},
            {"max", nv::MacOp::Max, nv::IluOp::Nop, false}, {"sge", nv::MacOp::Sge, nv::IluOp::Nop, false},
            {"rsq", nv::MacOp::Nop, nv::IluOp::Rsq, true},  {"imv", nv::MacOp::Nop, nv::IluOp::Mov, true},
        };
        struct CV {
            float x, y, z;
        };
        float qx = -5.6f;
        for (const OpCase& o : ops) {
            ProgramBuilder pd;
            pd.transform(12, 0, 0);
            nv::Instruction& load = pd.mac(nv::MacOp::Mov, kC);
            load.constant = nv::kConstantBias + 40;
            load.temp = 2;
            load.macMask = 0xF;
            nv::Instruction i;
            i.mac = o.mac;
            i.ilu = o.ilu;
            i.a = r(2);
            if (o.ilu != nv::IluOp::Nop) {
                // rsq/imv of c42 (rsq takes x).
                i.c = kC;
                i.constant = nv::kConstantBias + 42;
            } else if (o.useC) {
                i.c = kC;
                i.constant = nv::kConstantBias + 41;
            } else {
                i.b = kC;
                i.constant = nv::kConstantBias + 41;
            }
            i.outAddress = nv::Out::D0;
            i.outMask = 0xE;
            i.outFromIlu = o.ilu != nv::IluOp::Nop;
            pd.code.push_back(i);
            pd.epilogue();
            const std::uint32_t declD[] = {D3DVSD_STREAM(0), D3DVSD_REG(0, D3DVSDT_FLOAT3), D3DVSD_END};
            const auto wordsD = pd.words();
            std::uint32_t handleD = 0;
            if (!x.CreateVertexShader(declD, wordsD.data(), &handleD)) {
                c.errors().push_back(std::format("CreateVertexShader {}: {}", o.what, x.lastError()));
                continue;
            }
            x.SetVertexShader(handleD);
            x.SetTexture(0, nullptr);
            stageSelect(x, 0, D3DTA_DIFFUSE, D3DTA_DIFFUSE);
            setTransformConstants(x, Mat44::identity());
            x.SetVertexShaderConstant(40, c40, 1);
            x.SetVertexShaderConstant(41, c41, 1);
            x.SetVertexShaderConstant(42, c42, 1);
            const float y = 3.6f, s = 0.5f;
            const std::array<CV, 4> v = {
                {{qx - s, y + s, 10}, {qx + s, y + s, 10}, {qx - s, y - s, 10}, {qx + s, y - s, 10}}};
            x.DrawVerticesUP(D3DPT_TRIANGLESTRIP, 4, v.data(), sizeof(CV));
            nv::ExecutionState st = referenceState(x);
            st.inputs[0] = {qx, y, 10, 1};
            nv::execute(*x.vertexProgram(handleD), st);
            const auto& d = st.outputs[nv::Out::D0];
            c.probeXgfx(st.outputs[nv::Out::Pos][0], st.outputs[nv::Out::Pos][1],
                        rgbOf(std::array<float, 4>{std::clamp(d[0], 0.0f, 1.0f), std::clamp(d[1], 0.0f, 1.0f),
                                                   std::clamp(d[2], 0.0f, 1.0f), 1.0f}),
                        std::format("program operation {}", o.what), 3);
            qx += 1.6f;
        }
    }

    // The game's own programs, when its executable is at hand: 0x00345b38
    // (transform, texture, constant colour) with its declaration 0x00345bdc.
    if (auto xbe = gameXbe()) {
        std::string error;
        const auto words = loadEmbeddedVertexProgramWords(*xbe, 0x00345b38, &error);
        const auto decl = loadEmbeddedDeclaration(*xbe, 0x00345bdc, &error);
        std::uint32_t handle = 0;
        if (!words || !decl || !x.CreateVertexShader(decl->data(), words->data(), &handle)) {
            c.errors().push_back("retail program 0x00345b38: " + (error.empty() ? x.lastError() : error));
        } else {
            struct RV {
                float x, y, z, nx, ny, nz, u, v;
            };
            drawTexturedQuad(
                handle, {3.0f, -0.5f, 10.0f}, 1.2f, "retail 0x00345b38", *x.vertexProgram(handle),
                [](float px, float py, float u, float v) { return RV{px, py, 0.0f, 0, 0, -1, u, v}; });
        }
    }
    x.SetVertexShader(0);
    x.Present();
}

void caseXgfxCombiners(Ctx& c) {
    xgfx::Device& x = c.xgfx();
    beginXgfx(x, D3DCOLOR_ARGB(255, 0, 0, 0));
    x.SetRenderState(D3DRS_LIGHTING, 0);
    x.SetRenderState(D3DRS_ZENABLE, 0);
    for (std::uint32_t s = 0; s < 4; ++s) {
        x.SetTextureStageState(s, D3DTSS_MAGFILTER, D3DTEXF_POINT);
        x.SetTextureStageState(s, D3DTSS_MINFILTER, D3DTEXF_POINT);
        x.SetTextureStageState(s, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
        x.SetTextureStageState(s, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
    }
    // t0: per-texel blend weights in alpha; t1, t2: the two detail colours.
    const std::vector<D3DCOLOR> t0Texels = {D3DCOLOR_ARGB(64, 10, 20, 30), D3DCOLOR_ARGB(128, 200, 100, 50),
                                            D3DCOLOR_ARGB(192, 90, 90, 90),
                                            D3DCOLOR_ARGB(255, 255, 255, 255)};
    xgfx::Texture* t0 = argbTexture(c, 2, 2, D3DFMT_A8R8G8B8, t0Texels);
    xgfx::Texture* t1 =
        argbTexture(c, 2, 2, D3DFMT_A8R8G8B8, std::vector<D3DCOLOR>(4, D3DCOLOR_ARGB(255, 240, 120, 20)));
    xgfx::Texture* t2 =
        argbTexture(c, 2, 2, D3DFMT_A8R8G8B8, std::vector<D3DCOLOR>(4, D3DCOLOR_ARGB(255, 20, 100, 230)));
    if (!t0 || !t1 || !t2)
        return;
    x.SetTexture(0, t0);
    x.SetTexture(1, t1);
    x.SetTexture(2, t2);
    x.SetVertexShader(kFvfXV3);

    // A detail blend in the game's shape: r1 = t1; r0 = lerp(t2, r1, t0.a);
    // r0 = 2 * v0 * r0.
    auto in = [](std::uint32_t reg, bool alpha, std::uint32_t mapping) {
        return reg | (alpha ? 0x10u : 0u) | (mapping << 5);
    };
    auto inputs = [](std::uint32_t a, std::uint32_t b, std::uint32_t cc, std::uint32_t d) {
        return (a << 24) | (b << 16) | (cc << 8) | d;
    };
    auto outputs = [](std::uint32_t ab, std::uint32_t cd, std::uint32_t sum, std::uint32_t flags) {
        return (flags << 12) | (sum << 8) | (ab << 4) | cd;
    };
    const std::uint32_t one = in(0, false, 1), sgn = 6, uns = 0, inv = 1;
    D3DPIXELSHADERDEF def{};
    def.PSCombinerCount = 3 | 0x100 | 0x1000 | 0x10000;
    def.PSTextureModes = 1 | (1 << 5) | (1 << 10);
    def.PSC0Mapping = 0xFFFFFFFF;
    def.PSC1Mapping = 0xFFFFFFFF;
    def.PSFinalCombinerConstants = 0x1FF;
    def.PSRGBInputs[0] = inputs(in(9, false, sgn), one, 0, 0);
    def.PSAlphaInputs[0] = inputs(in(9, true, sgn), one, 0, 0);
    def.PSRGBOutputs[0] = outputs(13, 0, 0, 0);
    def.PSAlphaOutputs[0] = outputs(13, 0, 0, 0);
    def.PSRGBInputs[1] = inputs(in(8, true, uns), in(13, false, sgn), in(10, false, sgn), in(8, true, inv));
    def.PSAlphaInputs[1] = inputs(in(8, true, uns), in(13, true, sgn), in(10, true, sgn), in(8, true, inv));
    def.PSRGBOutputs[1] = outputs(0, 0, 12, 0);
    def.PSAlphaOutputs[1] = outputs(0, 0, 12, 0);
    def.PSRGBInputs[2] = inputs(in(4, false, sgn), in(12, false, sgn), 0, 0);
    def.PSAlphaInputs[2] = inputs(in(4, true, sgn), in(12, true, sgn), 0, 0);
    def.PSRGBOutputs[2] = outputs(12, 0, 0, 2 << 3);
    def.PSAlphaOutputs[2] = outputs(12, 0, 0, 0);
    std::uint32_t ps = 0;
    x.CreatePixelShader(&def, &ps);
    x.SetPixelShader(ps);

    const D3DCOLOR v0 = D3DCOLOR_ARGB(255, 128, 160, 96);
    auto evalAt = [&](const combiners::Program& p, int texel, const std::array<float, 4>& fog) {
        combiners::EvalInputs e;
        e.textures[0] = float4Of(t0Texels[static_cast<std::size_t>(texel)]);
        e.textures[1] = float4Of(D3DCOLOR_ARGB(255, 240, 120, 20));
        e.textures[2] = float4Of(D3DCOLOR_ARGB(255, 20, 100, 230));
        e.v0 = float4Of(v0);
        e.v1 = float4Of(D3DCOLOR_ARGB(255, 128, 255, 64));
        e.fog = fog;
        for (std::size_t s = 0; s < 8; ++s) {
            e.c0[s] = float4Of(x.GetRenderState(D3DRS_PSCONSTANT0_0 + static_cast<std::uint32_t>(s)));
            e.c1[s] = float4Of(x.GetRenderState(D3DRS_PSCONSTANT1_0 + static_cast<std::uint32_t>(s)));
        }
        return combiners::evaluate(p, e);
    };
    auto probeTexels = [&](float qx, float qy, const combiners::Program& p, const std::array<float, 4>& fog,
                           const char* what) {
        for (int t = 0; t < 4; ++t)
            c.probeXgfx(qx + 32.0f + 64.0f * static_cast<float>(t & 1),
                        qy + 32.0f + 64.0f * static_cast<float>(t >> 1), rgbOf(evalAt(p, t, fog)),
                        std::format("{} texel {}", what, t), 3);
    };
    const combiners::Program detail = combiners::fromDefinition(def);
    drawUP(x, D3DPT_TRIANGLESTRIP, xrect3(32, 32, 128, 128, v0, D3DCOLOR_ARGB(255, 128, 255, 64)));
    probeTexels(32, 32, combiners::withLibraryFinalCombiner(detail, false, false), {0, 0, 0, 1},
                "detail blend");

    // With fog: the library's final combiner (w = 1, linear 0..2: factor 0.5).
    x.SetRenderState(D3DRS_FOGENABLE, 1);
    x.SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_LINEAR);
    x.SetRenderState(D3DRS_FOGSTART, FtoDW(0.0f));
    x.SetRenderState(D3DRS_FOGEND, FtoDW(2.0f));
    x.SetRenderState(D3DRS_FOGCOLOR, D3DCOLOR_ARGB(0, 0, 255, 0));
    drawUP(x, D3DPT_TRIANGLESTRIP, xrect3(192, 32, 128, 128, v0, D3DCOLOR_ARGB(255, 128, 255, 64)));
    probeTexels(192, 32, combiners::withLibraryFinalCombiner(detail, true, false), {0, 1, 0, 0.5f},
                "fogged detail blend");
    x.SetRenderState(D3DRS_FOGENABLE, 0);

    // The program's own final combiner: E*F + (V1 + R0) * A with A = t0.a.
    D3DPIXELSHADERDEF own = def;
    own.PSFinalCombinerInputsABCD = inputs(in(8, true, uns), in(14, false, uns), 0, in(15, false, uns));
    own.PSFinalCombinerInputsEFG = inputs(in(9, false, uns), in(5, false, uns), in(12, true, uns), 0x80);
    std::uint32_t psOwn = 0;
    x.CreatePixelShader(&own, &psOwn);
    x.SetPixelShader(psOwn);
    drawUP(x, D3DPT_TRIANGLESTRIP, xrect3(352, 32, 128, 128, v0, D3DCOLOR_ARGB(255, 128, 255, 64)));
    probeTexels(352, 32, combiners::fromDefinition(own), {0, 0, 0, 1}, "own final combiner");

    // A constant through SetPixelShaderConstant: c0 mapped to stage 2's C0,
    // r0 = c0 * v0 there.
    D3DPIXELSHADERDEF k = def;
    k.PSC0Mapping = 0xFFFFF0FF;
    k.PSRGBInputs[2] = inputs(in(1, false, uns), in(4, false, sgn), 0, 0);
    std::uint32_t psK = 0;
    x.CreatePixelShader(&k, &psK);
    x.SetPixelShader(psK);
    const float c0[4] = {0.25f, 0.5f, 0.75f, 1.0f};
    x.SetPixelShaderConstant(0, c0, 1);
    drawUP(x, D3DPT_TRIANGLESTRIP, xrect3(32, 192, 128, 128, v0, D3DCOLOR_ARGB(255, 128, 255, 64)));
    probeTexels(32, 192, combiners::withLibraryFinalCombiner(combiners::fromDefinition(k), false, false),
                {0, 0, 0, 1}, "pixel shader constant");

    // The game's default DETAIL_BLENDED program 0x00345e68 with a blend
    // level of 0.6 (MA 0x00044cd0 sets c0 = level for every component).
    if (auto xbe = gameXbe()) {
        std::string error;
        const auto gameDef = loadEmbeddedPixelShader(*xbe, 0x00345e68, &error);
        if (!gameDef) {
            c.errors().push_back("retail pixel shader 0x00345e68: " + error);
        } else {
            std::uint32_t psGame = 0;
            x.CreatePixelShader(&*gameDef, &psGame);
            x.SetPixelShader(psGame);
            const float level[4] = {0.6f, 0.6f, 0.6f, 0.6f};
            x.SetPixelShaderConstant(0, level, 1);
            drawUP(x, D3DPT_TRIANGLESTRIP, xrect3(192, 192, 128, 128, v0, D3DCOLOR_ARGB(255, 128, 255, 64)));
            probeTexels(
                192, 192,
                combiners::withLibraryFinalCombiner(combiners::fromDefinition(*gameDef), false, false),
                {0, 0, 0, 1}, "retail 0x00345e68");
        }
    }
    x.SetPixelShader(0);
    x.Present();
}

void caseXgfxTargets(Ctx& c) {
    // Render targets (a texture level with the auto depth buffer, which
    // xgfx gives a depth texture of the target's size), Clear rectangles,
    // viewports, CopyRects from the back buffer and the gamma ramp, which
    // inverts every colour at Present here.
    xgfx::Device& x = c.xgfx();
    beginXgfx(x, D3DCOLOR_ARGB(255, 20, 20, 20));
    x.SetRenderState(D3DRS_LIGHTING, 0);
    x.SetRenderState(D3DRS_ZENABLE, 0);
    stageSelect(x, 0, D3DTA_DIFFUSE, D3DTA_DIFFUSE);
    x.SetVertexShader(kFvfXV);
    auto invert = [](Rgb v) { return Rgb{255 - v.r, 255 - v.g, 255 - v.b}; };

    xgfx::Texture* rt =
        c.keep(x.CreateTexture(128, 128, 1, D3DUSAGE_RENDERTARGET, D3DFMT_X8R8G8B8), "render target");
    xgfx::Texture* copy =
        c.keep(x.CreateTexture(64, 64, 1, D3DUSAGE_RENDERTARGET, D3DFMT_LIN_X8R8G8B8), "copy target");
    if (!rt || !copy)
        return;
    xgfx::Surface* back = x.GetBackBuffer();
    xgfx::Surface* depth = x.GetDepthStencilSurface();
    x.SetRenderTarget(rt->GetSurfaceLevel(0), depth);
    x.Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, D3DCOLOR_ARGB(255, 200, 30, 30), 1.0f, 0);
    drawUP(x, D3DPT_TRIANGLESTRIP, xrect(0, 0, 64, 64, D3DCOLOR_ARGB(255, 30, 200, 30)));
    x.SetRenderTarget(back, depth);

    // The target drawn back, point sampled.
    x.SetTexture(0, rt);
    x.SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_POINT);
    x.SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_POINT);
    stageSelect(x, 0, D3DTA_TEXTURE, D3DTA_TEXTURE);
    drawUP(x, D3DPT_TRIANGLESTRIP, xrect(32, 32, 256, 256, 0xFFFFFFFF));
    c.probeXgfx(96, 96, invert({30, 200, 30}), "render target, drawn quarter", 2);
    c.probeXgfx(224, 96, invert({200, 30, 30}), "render target, cleared", 2);
    c.probeXgfx(224, 224, invert({200, 30, 30}), "render target, cleared corner", 2);

    // Clear rectangles, clipped to the viewport.
    x.SetViewport({320, 32, 256, 256, 0.0f, 1.0f});
    const D3DRECT rects[2] = {{300, 40, 420, 120}, {480, 200, 560, 260}};
    x.Clear(2, rects, D3DCLEAR_TARGET, D3DCOLOR_ARGB(255, 40, 60, 220), 1.0f, 0);
    c.probeXgfx(340, 80, invert({40, 60, 220}), "clear rectangle", 2);
    c.probeXgfx(310, 80, invert({20, 20, 20}), "clear rectangle clipped by the viewport", 2);
    c.probeXgfx(520, 230, invert({40, 60, 220}), "second clear rectangle", 2);
    // A pre-transformed quad wider than the viewport is clipped by it.
    stageSelect(x, 0, D3DTA_DIFFUSE, D3DTA_DIFFUSE);
    x.SetTexture(0, nullptr);
    drawUP(x, D3DPT_TRIANGLESTRIP, xrect(300, 140, 340, 40, D3DCOLOR_ARGB(255, 240, 200, 40)));
    c.probeXgfx(400, 160, invert({240, 200, 40}), "quad inside the viewport", 2);
    c.probeXgfx(600, 160, invert({20, 20, 20}), "quad outside the viewport", 2);
    x.SetViewport({0, 0, 640, 480, 0.0f, 1.0f});

    // CopyRects: a rectangle of the back buffer into a texture, drawn again.
    const D3DRECT from = {64, 64, 128, 128}; // inside the green quarter
    x.CopyRects(back, &from, copy->GetSurfaceLevel(0));
    x.SetTexture(0, copy);
    stageSelect(x, 0, D3DTA_TEXTURE, D3DTA_TEXTURE);
    drawUP(x, D3DPT_TRIANGLESTRIP, xrect(64, 360, 96, 96, 0xFFFFFFFF));
    c.probeXgfx(112, 408, invert({30, 200, 30}), "copied rectangle", 2);

    D3DGAMMARAMP ramp;
    for (std::size_t i = 0; i < 256; ++i)
        ramp.red[i] = ramp.green[i] = ramp.blue[i] = static_cast<std::uint8_t>(255 - i);
    x.SetGammaRamp(0, ramp);
    x.Present();
}

void caseXgfxBuffers(Ctx& c) {
    // The game's draw path: a vertex buffer through SetStreamSource, inline
    // 16-bit indices with SetIndices' base vertex, a buffer written again
    // after a draw in the same frame (each draw sees what it was given), the
    // Xbox's quad list and a line loop.
    xgfx::Device& x = c.xgfx();
    beginXgfx(x, D3DCOLOR_ARGB(255, 0, 0, 0));
    x.SetRenderState(D3DRS_LIGHTING, 0);
    x.SetRenderState(D3DRS_ZENABLE, 0);
    stageSelect(x, 0, D3DTA_DIFFUSE, D3DTA_DIFFUSE);
    x.SetVertexShader(kFvfXV);
    const D3DCOLOR colors[4] = {D3DCOLOR_ARGB(255, 230, 60, 60), D3DCOLOR_ARGB(255, 60, 230, 60),
                                D3DCOLOR_ARGB(255, 60, 60, 230), D3DCOLOR_ARGB(255, 230, 230, 60)};
    xgfx::VertexBuffer* vb = c.keep(x.CreateVertexBuffer(16 * sizeof(XV)), "vertex buffer");
    xgfx::IndexBuffer* ib = x.CreateIndexBuffer(6 * 2).release();
    std::unique_ptr<xgfx::IndexBuffer> ibOwner(ib);
    if (!vb || !ib)
        return;
    auto writeQuad = [&](std::uint32_t slot, float px, float py, D3DCOLOR color) {
        const auto q = xrect(px, py, 96, 96, color);
        std::byte* p = vb->Lock(slot * 4 * sizeof(XV), 4 * sizeof(XV));
        std::memcpy(p, q.data(), sizeof(q));
        vb->Unlock();
    };
    for (std::uint32_t q = 0; q < 3; ++q)
        writeQuad(q, 32.0f + 128.0f * static_cast<float>(q), 32.0f, colors[q]);
    x.SetStreamSource(0, vb, sizeof(XV));
    // Strips from vertex 0 and 4.
    x.DrawVertices(D3DPT_TRIANGLESTRIP, 0, 4);
    x.DrawVertices(D3DPT_TRIANGLESTRIP, 4, 4);
    c.probeXgfx(80, 80, rgbOf(rgbfOf(colors[0])), "strip from vertex 0", 2);
    c.probeXgfx(208, 80, rgbOf(rgbfOf(colors[1])), "strip from vertex 4", 2);
    // Indexed list with base vertex 8: the third quad.
    std::uint16_t* i = ib->Lock();
    const std::uint16_t list[6] = {0, 1, 2, 2, 1, 3};
    std::memcpy(i, list, sizeof(list));
    ib->Unlock();
    x.SetIndices(ib, 8);
    x.DrawIndexedVertices(D3DPT_TRIANGLELIST, 6, ib->data());
    c.probeXgfx(336, 80, rgbOf(rgbfOf(colors[2])), "indexed list, base vertex 8", 2);
    // Quad 0 rewritten (moved down, recoloured) after it was drawn this
    // frame, and drawn again: both draws must show.
    writeQuad(0, 32.0f, 160.0f, colors[3]);
    x.DrawVertices(D3DPT_TRIANGLESTRIP, 0, 4);
    c.probeXgfx(80, 208, rgbOf(rgbfOf(colors[3])), "buffer rewritten after a draw: new draw", 2);
    c.probeXgfx(80, 80, rgbOf(rgbfOf(colors[0])), "buffer rewritten after a draw: earlier draw kept", 2);
    // Indexed from the rewritten buffer (per-frame memory, base vertex moved).
    x.SetIndices(ib, 0);
    const std::uint16_t shifted[6] = {0, 1, 2, 2, 1, 3};
    writeQuad(1, 160.0f, 160.0f, colors[2]);
    x.SetIndices(ib, 4);
    x.DrawIndexedVertices(D3DPT_TRIANGLELIST, 6, shifted);
    c.probeXgfx(208, 208, rgbOf(rgbfOf(colors[2])), "indexed draw from per-frame memory", 2);
    // The quad list: one quad, vertices in order around it.
    const std::array<XV, 4> quad = {{{288, 160, 0.5f, 1, colors[1], 0, 0},
                                     {384, 160, 0.5f, 1, colors[1], 0, 0},
                                     {384, 256, 0.5f, 1, colors[1], 0, 0},
                                     {288, 256, 0.5f, 1, colors[1], 0, 0}}};
    x.DrawVerticesUP(D3DPT_QUADLIST, 4, quad.data(), sizeof(XV));
    c.probeXgfx(336, 208, rgbOf(rgbfOf(colors[1])), "quad list", 2);
    // A line loop: the closing edge (left side) is drawn. Back-buffer
    // coordinates half a pixel short of odd ones land, with the screen-space
    // offset cut to the subpixel grid (kScreenSpaceOffsetBias, kSubpixelGrid),
    // on the odd ones, pixel centres of the half-size conformance target, so
    // every sample is covered at any MSAA level.
    const float lo = 432.5f, hi = 560.5f, top = 160.5f, bottom = 288.5f;
    const std::array<XV, 4> loop = {{{lo, top, 0.5f, 1, colors[3], 0, 0},
                                     {hi, top, 0.5f, 1, colors[3], 0, 0},
                                     {hi, bottom, 0.5f, 1, colors[3], 0, 0},
                                     {lo, bottom, 0.5f, 1, colors[3], 0, 0}}};
    x.DrawVerticesUP(D3DPT_LINELOOP, 4, loop.data(), sizeof(XV));
    c.probeXgfx(lo, 224, rgbOf(rgbfOf(colors[3])), "line loop, closing edge", 2);
    c.probeXgfx(496, top, rgbOf(rgbfOf(colors[3])), "line loop, first edge", 2);
    c.probeXgfx(496, 224, {0, 0, 0}, "line loop, inside", 2);

    // A vertex shader wider than the stream's stride (StreamFit): XYZ |
    // NORMAL vertices, 24 bytes, drawn with the XYZ | NORMAL | TEX1 vertex
    // (32 bytes), as the game draws the salvage auras (ModifierShaderA, FVF
    // 0x1003, over XYZ | NORMAL meshes). Each vertex's texture coordinate
    // reads the next vertex's first bytes and the last vertex's runs 8 bytes
    // past the buffer; the NV2A draws it, and so must xgfx.
    struct PN {
        float x, y, z, nx, ny, nz;
    };
    xgfx::VertexBuffer* narrow = c.keep(x.CreateVertexBuffer(4 * sizeof(PN)), "narrow vertex buffer");
    if (!narrow)
        return;
    const auto pnQuad = [](const Vec3& centre, float s) {
        return std::array<PN, 4>{{{centre.x - s, centre.y + s, centre.z, 0, 0, -1},
                                  {centre.x + s, centre.y + s, centre.z, 0, 0, -1},
                                  {centre.x - s, centre.y - s, centre.z, 0, 0, -1},
                                  {centre.x + s, centre.y - s, centre.z, 0, 0, -1}}};
    };
    const Vec3 wideAt{-5.0f, -3.8f, 10.0f}, pastAt{-1.5f, -3.8f, 10.0f};
    const auto wide = pnQuad(wideAt, 0.8f);
    std::memcpy(narrow->Lock(0, sizeof(wide)), wide.data(), sizeof(wide));
    narrow->Unlock();
    const D3DCOLOR factor = D3DCOLOR_ARGB(255, 90, 200, 220);
    x.SetRenderState(D3DRS_TEXTUREFACTOR, factor);
    stageSelect(x, 0, D3DTA_TFACTOR, D3DTA_TFACTOR);
    x.SetVertexShader(Fvf::XYZ | Fvf::Normal | Fvf::texCount(1));
    x.SetStreamSource(0, narrow, sizeof(PN));
    x.DrawVertices(D3DPT_TRIANGLESTRIP, 0, 4);
    const Vec2 wideCentre = project(wideAt);
    c.probeXgfx(wideCentre.x, wideCentre.y, rgbOf(rgbfOf(factor)), "vertex shader wider than the stride", 2);
    // Vertices past the end (2..5 of 4) do not match their data: refused.
    const auto past = pnQuad(pastAt, 0.8f);
    std::memcpy(narrow->Lock(0, sizeof(past)), past.data(), sizeof(past));
    narrow->Unlock();
    x.DrawVertices(D3DPT_TRIANGLESTRIP, 2, 4);
    if (x.lastError().find("past the end") == std::string::npos)
        c.errors().push_back("xgfx: a draw of vertices past the end of the buffer was not refused");
    const Vec2 pastCentre = project(pastAt);
    c.probeXgfx(pastCentre.x, pastCentre.y, {0, 0, 0}, "vertices past the end: not drawn", 2);
    x.SetStreamSource(0, nullptr, 0);
    x.SetIndices(nullptr, 0);
    x.Present();
}

void caseXgfxTexelCopy(Ctx& c) {
    // The D3D library's screen-space offset (kScreenSpaceOffsetBias) and the
    // NV2A's subpixel grid (kSubpixelGrid): a point-sampled copy of a
    // 256x256 texture into a 256x256 render target through a pre-transformed
    // quad whose corners are moved by -0.5, as the game's overlay material
    // copies a terrain's lightmap each frame (MA 0x0003a240
    // InternalMaterial::renderSourceToTarget through Sprite2DMgr, MA
    // 0x000481e0), gives every texel back in its place: the corners land on
    // 0 and 256 and each pixel samples its texel's centre, u = (i + 0.5) /
    // 256. Without the offset the pixel centres sample the texel edges and
    // the copy moves by a texel. The target is drawn back magnified (8
    // back-buffer pixels a texel) and probed texel by texel at two of its
    // corners.
    xgfx::Device& x = c.xgfx();
    beginXgfx(x, D3DCOLOR_ARGB(255, 0, 0, 0));
    x.SetRenderState(D3DRS_LIGHTING, 0);
    x.SetRenderState(D3DRS_ZENABLE, 0);
    x.SetVertexShader(kFvfXV);
    stageSelect(x, 0, D3DTA_TEXTURE, D3DTA_TEXTURE);
    x.SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_POINT);
    x.SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_POINT);
    x.SetTextureStageState(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
    constexpr std::uint32_t kSize = 256;
    // Neighbours differ by at least 53 in some channel.
    const auto texel = [](std::uint32_t i, std::uint32_t j) {
        return D3DCOLOR_ARGB(255, (i * 97u) & 0xFFu, (j * 89u) & 0xFFu, ((i + j) * 53u) & 0xFFu);
    };
    std::vector<D3DCOLOR> texels(std::size_t{kSize} * kSize);
    for (std::uint32_t j = 0; j < kSize; ++j)
        for (std::uint32_t i = 0; i < kSize; ++i)
            texels[std::size_t{j} * kSize + i] = texel(i, j);
    xgfx::Texture* source = argbTexture(c, kSize, kSize, D3DFMT_A8R8G8B8, texels);
    xgfx::Texture* target =
        c.keep(x.CreateTexture(kSize, kSize, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8), "copy target");
    if (!source || !target)
        return;
    xgfx::Surface* back = x.GetBackBuffer();
    xgfx::Surface* depth = x.GetDepthStencilSurface();
    x.SetRenderTarget(target->GetSurfaceLevel(0), nullptr);
    x.SetTexture(0, source);
    const float edge = static_cast<float>(kSize) - 0.5f;
    const std::array<XV, 4> copy = {{{-0.5f, -0.5f, 0.5f, 1, 0xFFFFFFFF, 0, 0},
                                     {edge, -0.5f, 0.5f, 1, 0xFFFFFFFF, 1, 0},
                                     {-0.5f, edge, 0.5f, 1, 0xFFFFFFFF, 0, 1},
                                     {edge, edge, 0.5f, 1, 0xFFFFFFFF, 1, 1}}};
    drawUP(x, D3DPT_TRIANGLESTRIP, copy);
    x.SetRenderTarget(back, depth);
    x.SetTexture(0, target);
    // Texels i0..i0+39, j0..j0+59 of the target over half the back buffer.
    const auto show = [&](float left, std::uint32_t i0, std::uint32_t j0) {
        const float n = static_cast<float>(kSize);
        const float u0 = static_cast<float>(i0) / n, u1 = static_cast<float>(i0 + 40) / n;
        const float v0 = static_cast<float>(j0) / n, v1 = static_cast<float>(j0 + 60) / n;
        const std::array<XV, 4> q = {{{left, 0.0f, 0.5f, 1, 0xFFFFFFFF, u0, v0},
                                      {left + 320.0f, 0.0f, 0.5f, 1, 0xFFFFFFFF, u1, v0},
                                      {left, 480.0f, 0.5f, 1, 0xFFFFFFFF, u0, v1},
                                      {left + 320.0f, 480.0f, 0.5f, 1, 0xFFFFFFFF, u1, v1}}};
        drawUP(x, D3DPT_TRIANGLESTRIP, q);
        const auto probeTexel = [&](std::uint32_t di, std::uint32_t dj) {
            c.probeXgfx(left + 8.0f * static_cast<float>(di) + 4.0f, 8.0f * static_cast<float>(dj) + 4.0f,
                        rgbOf(rgbfOf(texel(i0 + di, j0 + dj))),
                        std::format("copied texel {},{}", i0 + di, j0 + dj), 1);
        };
        for (std::uint32_t di = 0; di < 40; ++di)
            for (const std::uint32_t dj : {0u, 1u, 30u, 58u, 59u})
                probeTexel(di, dj);
        for (std::uint32_t dj = 0; dj < 60; ++dj)
            for (const std::uint32_t di : {0u, 1u, 20u, 38u, 39u})
                probeTexel(di, dj);
    };
    show(0.0f, 0, 0);
    show(320.0f, kSize - 40, kSize - 60);
    x.Present();
}

namespace {

// The screen's edges through a back buffer of `width` x `height` over the
// 320x240 scene target (1x, 2x, 1.25x; the other cases' 640x480 is 0.5x).
// Over a red clear: the left half is DrawRect's rectangle, corners on
// integers (MA 0x00047a20 Sprite2DMgr::DrawRect: fades, letterbox, menu
// backgrounds), the right half the 2D layer's quad, corners moved by -0.5
// (MA 0x00047c00, 0x000481e0), and two small squares on integer corners,
// one pre-transformed, one through the fixed function's transform. Every
// pixel of the target's first and last rows and columns must be covered,
// and the halves meet without a gap: with the library's 0.53125 offset
// (kScreenSpaceOffsetBias) cut to the NV2A's 1/16 pixel (kSubpixelGrid)
// both halves start on column 0, DrawRect's at 0.5 by the top-left rule
// (the 0.53125 itself left column and row 0 uncovered, a bright line over
// every fade and menu). The squares' edges are probed on both sides: at 1x
// an integer edge lies on a pixel centre (i + 0.5) and the top-left rule
// keeps the pixel for a left or top edge and drops it for a right or bottom
// one; at other scales a pre-transformed edge on a back-buffer pixel centre
// moves to the pixel's corner, so it bounds the back-buffer pixels it
// bounds at 1x, and a transformed one is scaled where it lies.
void screenEdges(Ctx& c, std::uint32_t width, std::uint32_t height) {
    xgfx::Device& x = c.xgfx(width, height);
    beginXgfx(x, D3DCOLOR_ARGB(255, 255, 0, 0));
    x.SetRenderState(D3DRS_LIGHTING, 0);
    x.SetRenderState(D3DRS_ZENABLE, 0);
    stageSelect(x, 0, D3DTA_DIFFUSE, D3DTA_DIFFUSE);
    const D3DCOLOR green = D3DCOLOR_ARGB(255, 0, 255, 0), blue = D3DCOLOR_ARGB(255, 0, 0, 255);
    const D3DCOLOR white = D3DCOLOR_ARGB(255, 255, 255, 255), yellow = D3DCOLOR_ARGB(255, 255, 255, 0);
    const float w = static_cast<float>(width), h = static_cast<float>(height);
    const float half = static_cast<float>(width / 2);
    x.SetVertexShader(kFvfXV);
    drawUP(x, D3DPT_TRIANGLESTRIP, xrect(0.0f, 0.0f, half, h, green));
    drawUP(x, D3DPT_TRIANGLESTRIP, xrect(half - 0.5f, -0.5f, w - half, h, blue));
    // Pre-transformed: back-buffer (10, 10)-(20, 16).
    drawUP(x, D3DPT_TRIANGLESTRIP, xrect(10.0f, 10.0f, 10.0f, 6.0f, white));
    // Transformed: (40, 10)-(50, 16) through an orthographic projection of
    // the back buffer (x right, y down, z 0..1).
    Mat44 ortho;
    ortho.m[0][0] = 2.0f / w;
    ortho.m[1][1] = -2.0f / h;
    ortho.m[3][0] = -1.0f;
    ortho.m[3][1] = 1.0f;
    x.SetTransform(D3DTS_WORLD, Mat44::identity());
    x.SetTransform(D3DTS_VIEW, Mat44::identity());
    x.SetTransform(D3DTS_PROJECTION, ortho);
    x.SetVertexShader(Fvf::XYZ | Fvf::Diffuse);
    struct PV {
        float x, y, z;
        D3DCOLOR color;
    };
    const std::array<PV, 4> square = {
        {{40, 10, 0.5f, yellow}, {50, 10, 0.5f, yellow}, {40, 16, 0.5f, yellow}, {50, 16, 0.5f, yellow}}};
    drawUP(x, D3DPT_TRIANGLESTRIP, square);
    x.Present();

    // Where each rectangle lies in target pixels: the back-buffer position
    // moved by the offset and cut to the grid, a pre-transformed one on a
    // pixel centre moved to the corner where the target is scaled, then
    // scaled.
    const float sx = kW / w, sy = kH / h;
    struct Box {
        float l, t, r, b;
        Rgb color;
    };
    const auto box = [&](float x0, float y0, float x1, float y1, bool pretransformed, Rgb color) {
        const auto edge = [&](float d, float scale) {
            float p = std::trunc((d + kScreenSpaceOffsetBias) * kSubpixelGrid) / kSubpixelGrid;
            if (pretransformed && scale != 1.0f && p - std::floor(p) == 0.5f)
                p -= 0.5f;
            return p * scale;
        };
        return Box{edge(x0, sx), edge(y0, sy), edge(x1, sx), edge(y1, sy), color};
    };
    // In drawing order: a pixel shows the last box whose edges hold its
    // centre (the top-left rule: [l, r) x [t, b)). With multisampling a
    // pixel an edge runs through is covered in part: not probed.
    const std::array<Box, 4> boxes = {box(0.0f, 0.0f, half, h, true, {0, 255, 0}),
                                      box(half - 0.5f, -0.5f, w - 0.5f, h - 0.5f, true, {0, 0, 255}),
                                      box(10.0f, 10.0f, 20.0f, 16.0f, true, {255, 255, 255}),
                                      box(40.0f, 10.0f, 50.0f, 16.0f, false, {255, 255, 0})};
    const auto probeAt = [&](int i, int j, const char* what) {
        const float cx = static_cast<float>(i) + 0.5f, cy = static_cast<float>(j) + 0.5f;
        Rgb expected{255, 0, 0};
        const auto through = [](float centre, float e) { return e > centre - 0.5f && e < centre + 0.5f; };
        for (const Box& k : boxes) {
            if (c.msaa() > 1 &&
                (through(cx, k.l) || through(cx, k.r) || through(cy, k.t) || through(cy, k.b)))
                return;
            if (cx >= k.l && cx < k.r && cy >= k.t && cy < k.b)
                expected = k.color;
        }
        c.probe(i, j, expected, std::format("{} ({}, {})", what, i, j), 1);
    };
    const int lastX = static_cast<int>(kWidth) - 1, lastY = static_cast<int>(kHeight) - 1;
    for (int i = 0; i <= lastX; ++i) {
        probeAt(i, 0, "first row");
        probeAt(i, lastY, "last row");
    }
    const int split = static_cast<int>(boxes[1].l);
    for (int j = 0; j <= lastY; ++j) {
        probeAt(0, j, "first column");
        probeAt(split - 1, j, "DrawRect's last column");
        probeAt(split, j, "the 2D layer's first column");
        probeAt(lastX, j, "last column");
    }
    // Around the squares' edges, across their middles.
    for (std::size_t n = 2; n < boxes.size(); ++n) {
        const Box& k = boxes[n];
        const int midX = static_cast<int>((k.l + k.r) * 0.5f), midY = static_cast<int>((k.t + k.b) * 0.5f);
        for (int i = static_cast<int>(k.l) - 1; i <= static_cast<int>(k.r) + 1; ++i)
            probeAt(i, midY, n == 2 ? "pre-transformed square, across" : "transformed square, across");
        for (int j = static_cast<int>(k.t) - 1; j <= static_cast<int>(k.b) + 1; ++j)
            probeAt(midX, j, n == 2 ? "pre-transformed square, down" : "transformed square, down");
    }
}

} // namespace

void caseXgfxScreenEdges1x(Ctx& c) {
    screenEdges(c, kWidth, kHeight);
}

void caseXgfxScreenEdges2x(Ctx& c) {
    screenEdges(c, kWidth / 2, kHeight / 2);
}

void caseXgfxScreenEdges125(Ctx& c) {
    screenEdges(c, 256, 192);
}

} // namespace conformance
