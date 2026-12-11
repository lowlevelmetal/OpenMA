#include "game/subobj/ModifierShaders.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/core/GameTimer.h"
#include "engine/render/EmbeddedPrograms.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgVertexShader.h"
#include "engine/scene/RenderItem.h"

#include <bit>

namespace ma::game {

using engine::mgD3DRenderer;
using engine::VertexShaderRef;

namespace {

// The constants as stored in the executable.
inline constexpr float kColorScale = std::bit_cast<float>(0x3b000000u); // 1/512, MA 0x311d84
inline constexpr float kHalf = 0.5f;                                    // MA 0x2e9e64

// The renderer's program for `fvf` (slot 59), with its creation reference
// dropped once the shader reference holds it.
void bindProgram(VertexShaderRef& shader, std::uint32_t fvf, std::uint32_t program) {
    mgD3DRenderer* renderer = mgD3DRenderer::get(); // MA 0x00033620
    engine::mgVertexShader* made = nullptr;
    // OpenMA: Renderer::Get gives null after shutdown, which the original
    // never meets here.
    if (renderer != nullptr)
        made = renderer->createVertexShaderFromFvf(fvf, engine::embeddedVertexProgram(program));
    shader.setShader(made); // MA 0x00035990
    if (made != nullptr)
        made->release();
}

// The direction from the object (the world matrix's row 3) to the active
// camera, each component rounded, turned into the object's frame by the
// inverted world matrix's 3x3 (MA 0x001f6870 Matrix4::Invert, MA 0x001f6770
// Vec3::RotateByMatrix3). False without a camera (OpenMA: the original reads
// the camera unchecked).
bool eyeInObjectFrame(mgD3DRenderer& renderer, Vec3& out) {
    engine::mgD3DCamera* camera = renderer.activeCamera(); // slot 37
    if (camera == nullptr)
        return false;
    Vec3 eye;
    camera->position(&eye); // slot 6
    Mat44 world;
    renderer.getWorldMatrix(&world); // slot 30
    const Vec3 at = world.row(3);
    (void)world.invert();
    out = Vec3{static_cast<float>(X87(eye.x) - X87(at.x)), static_cast<float>(X87(eye.y) - X87(at.y)),
               static_cast<float>(X87(eye.z) - X87(at.z))};
    world.rotateInPlace(out);
    return true;
}

// OpenMA (frame rate): a scroll offset drawn between the previous and the
// current game frame's by the drawn frame's alpha; the current one at alpha 1.
float blendScroll(float previous, float current) {
    const float alpha = engine::RenderItem::drawAlpha();
    if (alpha >= 1.0f)
        return current;
    return static_cast<float>(X87(previous) + (X87(current) - X87(previous)) * X87(alpha));
}

} // namespace

// --- ShieldShader --------------------------------------------------------------------------

// MA 0x00193ea0 (named maybe_ShieldShader::Create)
ShieldShader::ShieldShader() {
    m_fvf = kFvf;
    bindProgram(*this, kFvf, kProgram);
}

// MA 0x00193f70 (unnamed)
bool ShieldShader::clone(VertexShaderRef** out) {
    auto* copy = new ShieldShader();
    *out = copy;
    if (!copy->copyFrom(*this)) {
        (*out)->release(); // slot 3
        *out = nullptr;
    }
    return true;
}

// MA 0x00193e30 (unnamed)
bool ShieldShader::copyFrom(const VertexShaderRef& other) {
    if (!VertexShaderRef::copyFrom(other)) // MA 0x00035950
        return false;
    const auto& o = static_cast<const ShieldShader&>(other);
    m_c5x = o.m_c5x;
    m_c5y = o.m_c5y;
    m_uOffset = o.m_uOffset;
    m_vOffset = o.m_vOffset;
    m_uSpeed = o.m_uSpeed;
    m_vSpeed = o.m_vSpeed;
    return true;
}

// MA 0x00194050 (unnamed)
bool ShieldShader::apply() {
    VertexShaderRef::apply(); // MA 0x00035980
    mgD3DRenderer* renderer = mgD3DRenderer::get();
    if (renderer == nullptr) // OpenMA: after shutdown
        return true;
    Vec3 eye;
    if (!eyeInObjectFrame(*renderer, eye))
        return true;
    const float c4[4] = {eye.x, eye.y, eye.z, 0.0f};
    const float c5[4] = {m_c5x, static_cast<float>(X87(m_c5y) * X87(kHalf)), 0.0f, 0.0f};
    const float c16[4] = {static_cast<float>(X87(m_color[2]) * X87(kColorScale)),
                          static_cast<float>(X87(m_color[1]) * X87(kColorScale)),
                          static_cast<float>(X87(m_color[0]) * X87(kColorScale)), m_strength};
    renderer->setVertexShaderConstant(4, c4, 1); // slot 60
    renderer->setVertexShaderConstant(5, c5, 1);
    renderer->setVertexShaderConstant(0x10, c16, 1);
    // The scroll advances by the game timer's frame time (0x00364600).
    // OpenMA (frame rate, PLAN 4.11): once per game frame (per tick of the
    // timer, so that a game frame's own drawing and the drawn frames after it
    // count as one), at its first Apply, and drawn blended from the previous
    // game frame's offsets (the original advances on every Apply: once per
    // frame and mesh at 30 Hz).
    if (const std::uint32_t frame = engine::gameTimer().totalFrames(); frame != m_advanceFrame) {
        m_advanceFrame = frame;
        m_prevUOffset = m_uOffset;
        m_prevVOffset = m_vOffset;
        const X87 dt = engine::gameTimer().frameDt();
        m_uOffset = static_cast<float>(dt * X87(m_uSpeed) + X87(m_uOffset));
        m_vOffset = static_cast<float>(dt * X87(m_vSpeed) + X87(m_vOffset));
    }
    const float c18[4] = {blendScroll(m_prevUOffset, m_uOffset), blendScroll(m_prevVOffset, m_vOffset), 1.0f,
                          1.0f};
    renderer->setVertexShaderConstant(0x12, c18, 1);
    const float c19[4] = {m_hitDirection.x, m_hitDirection.y, m_hitDirection.z, 0.0f};
    renderer->setVertexShaderConstant(0x13, c19, 1);
    const float c20[4] = {m_amplitude, m_frequency, 0.0f, 0.0f};
    renderer->setVertexShaderConstant(0x14, c20, 1);
    return true;
}

// MA 0x00194030 (unnamed)
bool ShieldShader::setColor(std::uint32_t argb) {
    m_color[2] = static_cast<std::uint8_t>(argb >> 16);
    m_color[1] = static_cast<std::uint8_t>(argb >> 8);
    m_color[0] = static_cast<std::uint8_t>(argb);
    m_color[3] = static_cast<std::uint8_t>(argb >> 24);
    return true;
}

// --- UVAnimateShader -----------------------------------------------------------------------

// MA 0x001942a0 (named maybe_UVAnimateShader::Create)
UVAnimateShader::UVAnimateShader(std::int32_t type) {
    m_fvf = kFvf;
    bindProgram(*this, kFvf, type == 1 ? kProgramUnfogged : kProgramFogged);
    m_type = type;
}

// MA 0x00194380 (unnamed)
bool UVAnimateShader::clone(VertexShaderRef** out) {
    auto* copy = new UVAnimateShader(m_type);
    *out = copy;
    if (!copy->copyFrom(*this)) {
        (*out)->release(); // slot 3
        *out = nullptr;
    }
    return true;
}

// MA 0x00194450 (unnamed)
bool UVAnimateShader::copyFrom(const VertexShaderRef& other) {
    if (!VertexShaderRef::copyFrom(other)) // MA 0x00035950
        return false;
    const auto& o = static_cast<const UVAnimateShader&>(other);
    m_color[2] = o.m_color[2];
    m_color[1] = o.m_color[1];
    m_color[0] = o.m_color[0];
    m_color[3] = o.m_color[3];
    m_scale = o.m_scale;
    m_uOffset = o.m_uOffset;
    m_vOffset = o.m_vOffset;
    m_uSpeed = o.m_uSpeed;
    m_vSpeed = o.m_vSpeed;
    m_type = o.m_type;
    return true;
}

// MA 0x001944d0 (unnamed)
bool UVAnimateShader::apply() {
    VertexShaderRef::apply(); // MA 0x00035980
    mgD3DRenderer* renderer = mgD3DRenderer::get();
    if (renderer == nullptr) // OpenMA: after shutdown
        return true;
    Vec3 eye;
    if (!eyeInObjectFrame(*renderer, eye))
        return true;
    const float c4[4] = {eye.x, eye.y, eye.z, 0.0f};
    const float c5[4] = {m_scale, m_scale, m_scale, 0.0f};
    const float c16[4] = {static_cast<float>(X87(m_color[2]) * X87(kColorScale)),
                          static_cast<float>(X87(m_color[1]) * X87(kColorScale)),
                          static_cast<float>(X87(m_color[0]) * X87(kColorScale)), 1.0f};
    const float c17[4] = {kHalf, 0.0f, 0.0f, 0.0f};
    renderer->setVertexShaderConstant(4, c4, 1); // slot 60
    renderer->setVertexShaderConstant(5, c5, 1);
    renderer->setVertexShaderConstant(0x10, c16, 1);
    renderer->setVertexShaderConstant(0x11, c17, 1);
    // OpenMA (frame rate): advanced once per game frame and drawn blended,
    // as ShieldShader::apply does.
    if (const std::uint32_t frame = engine::gameTimer().totalFrames(); frame != m_advanceFrame) {
        m_advanceFrame = frame;
        m_prevUOffset = m_uOffset;
        m_prevVOffset = m_vOffset;
        const X87 dt = engine::gameTimer().frameDt(); // the double at 0x00364600
        m_uOffset = static_cast<float>(dt * X87(m_uSpeed) + X87(m_uOffset));
        m_vOffset = static_cast<float>(dt * X87(m_vSpeed) + X87(m_vOffset));
    }
    const float c18[4] = {blendScroll(m_prevUOffset, m_uOffset), blendScroll(m_prevVOffset, m_vOffset), 1.0f,
                          1.0f};
    renderer->setVertexShaderConstant(0x12, c18, 1);
    return true;
}

// MA 0x001944b0 (unnamed)
bool UVAnimateShader::setColor(std::uint32_t argb) {
    m_color[2] = static_cast<std::uint8_t>(argb >> 16);
    m_color[1] = static_cast<std::uint8_t>(argb >> 8);
    m_color[0] = static_cast<std::uint8_t>(argb);
    m_color[3] = static_cast<std::uint8_t>(argb >> 24);
    return true;
}

// --- ModifierShaderA -----------------------------------------------------------------------

// MA 0x00194750 (named maybe_ModifierShaderA::Create)
ModifierShaderA::ModifierShaderA() {
    m_fvf = kFvf;
    bindProgram(*this, kFvf, kProgram);
}

// MA 0x00194830 (unnamed)
bool ModifierShaderA::clone(VertexShaderRef** out) {
    auto* copy = new ModifierShaderA();
    *out = copy;
    if (!copy->copyFrom(*this)) {
        (*out)->release(); // slot 3
        *out = nullptr;
    }
    return true;
}

// MA 0x001948f0 (unnamed)
bool ModifierShaderA::copyFrom(const VertexShaderRef& other) {
    if (!VertexShaderRef::copyFrom(other)) // MA 0x00035950
        return false;
    const auto& o = static_cast<const ModifierShaderA&>(other);
    m_lightDirection = o.m_lightDirection;
    m_frontPower = o.m_frontPower;
    m_frontScale = o.m_frontScale;
    m_backPower = o.m_backPower;
    m_backScale = o.m_backScale;
    m_color[2] = o.m_color[2];
    m_color[1] = o.m_color[1];
    m_color[0] = o.m_color[0];
    m_color[3] = o.m_color[3];
    m_c5x = o.m_c5x;
    m_c5y = o.m_c5y;
    m_lit = o.m_lit;
    return true;
}

// MA 0x00194970 (named VertexShaderLight::ComputeFalloff). The highlight
// uses Math::Pow (exp2 of float(b * log2 a), render-side: ulp-level).
bool ModifierShaderA::apply() {
    VertexShaderRef::apply(); // MA 0x00035980
    mgD3DRenderer* renderer = mgD3DRenderer::get();
    if (renderer == nullptr) // OpenMA: after shutdown
        return true;
    Vec3 eye;
    if (!eyeInObjectFrame(*renderer, eye))
        return true;
    const float c4[4] = {eye.x, eye.y, eye.z, 0.0f}; // before the normalization
    X87 highlight = 0.0;
    if (m_lit) {
        (void)eye.normalize(); // MA 0x00037c50 Vector3::Normalize
        // The dot product is stored as a float for Math::Pow and compared
        // unrounded (a NaN takes the front branch).
        const X87 dot = (X87(eye.z) * X87(m_lightDirection.z) + X87(eye.y) * X87(m_lightDirection.y)) +
                        X87(eye.x) * X87(m_lightDirection.x);
        const float d = static_cast<float>(dot);
        if (dot < 0.0)
            highlight = math::pow(static_cast<float>(math::abs(d)), m_backPower) *
                        X87(m_backScale); // MA 0x001f5870, MA 0x001f5b90
        else
            highlight = math::pow(d, m_frontPower) * X87(m_frontScale); // MA 0x001f5b90
    }
    const float c5[4] = {m_c5x, static_cast<float>(X87(m_c5y) * X87(kHalf)), static_cast<float>(highlight),
                         0.0f};
    const float c16[4] = {static_cast<float>(X87(m_color[2]) * X87(kColorScale)),
                          static_cast<float>(X87(m_color[1]) * X87(kColorScale)),
                          static_cast<float>(X87(m_color[0]) * X87(kColorScale)), kHalf};
    const float c17[4] = {kHalf, 0.0f, 0.0f, 0.0f};
    renderer->setVertexShaderConstant(4, c4, 1); // slot 60
    renderer->setVertexShaderConstant(5, c5, 1);
    renderer->setVertexShaderConstant(0x10, c16, 1);
    renderer->setVertexShaderConstant(0x11, c17, 1);
    return true;
}

// --- TreeRustleShader ----------------------------------------------------------------------

namespace {

// c0-c2 (MA 0x311dc8): pi, 1/2, 2 pi, 1/(2 pi); the cosine series' 1, -1/2,
// 1/24, -1/720; the sine series' 1, -1/6, 1/120, -1/5040.
constexpr float kRustleSeries[3][4] = {
    {std::bit_cast<float>(0x40490fdbu), 0.5f, std::bit_cast<float>(0x40c90fdbu),
     std::bit_cast<float>(0x3e22f983u)},
    {1.0f, -0.5f, std::bit_cast<float>(0x3d2aaaabu), std::bit_cast<float>(0xbab60b61u)},
    {1.0f, std::bit_cast<float>(0xbe2aaaabu), std::bit_cast<float>(0x3c088889u),
     std::bit_cast<float>(0xb9500d01u)},
};
// MA 0x00194e30's numerator (2^-11) and the 1/255 of MA 0x00194eb0.
constexpr float kPeriodScale = 0.00048828125f;
constexpr float kInv255 = std::bit_cast<float>(0x3b808081u);

} // namespace

// MA 0x00194c80 TreeRustleShader::Create
TreeRustleShader::TreeRustleShader() {
    m_fvf = kFvf;
    bindProgram(*this, kFvf, kProgram);
}

// MA 0x00194d70 (unnamed)
bool TreeRustleShader::clone(VertexShaderRef** out) {
    auto* copy = new TreeRustleShader();
    *out = copy;
    if (!copy->copyFrom(*this)) {
        (*out)->release(); // slot 3
        *out = nullptr;
    }
    return true;
}

// MA 0x00194b90 (unnamed)
bool TreeRustleShader::copyFrom(const VertexShaderRef& other) {
    if (!VertexShaderRef::copyFrom(other)) // MA 0x00035950
        return false;
    const auto& o = static_cast<const TreeRustleShader&>(other);
    m_time = o.m_time;
    m_c21 = o.m_c21;
    m_c22 = o.m_c22;
    m_c23 = o.m_c23;
    m_c25 = o.m_c25;
    m_c26 = o.m_c26;
    m_c24 = o.m_c24;
    m_c27 = o.m_c27;
    return true;
}

// MA 0x00194f10 (unnamed). OpenMA (frame rate, PLAN 4.11): a drawn frame
// between game frames takes the game time blended by its alpha (the time of
// the last game frame at alpha 1, the original's).
bool TreeRustleShader::apply() {
    mgD3DRenderer* renderer = mgD3DRenderer::get();
    if (renderer == nullptr) // OpenMA: after shutdown
        return true;
    X87 time = engine::gameTimer().gameTime(); // the double at 0x00364610
    if (const float alpha = engine::RenderItem::drawAlpha(); alpha < 1.0f)
        time -= (1.0 - X87(alpha)) * engine::gameTimer().frameDt();
    m_time = static_cast<float>(time);
    Mat44 viewProjection = Mat44::identity();
    Mat44 world = Mat44::identity();
    renderer->getWorldMatrix(&world); // slot 30
    if (engine::mgD3DCamera* camera =
            renderer->activeCamera())                     // slot 37; OpenMA: the original reads it unchecked
        viewProjection = *camera->viewProjectionMatrix(); // slot 17
    viewProjection.transpose();                           // MA 0x001f6520
    world.transpose();
    renderer->setVertexShaderConstant(0, kRustleSeries[0], 1); // slot 60
    renderer->setVertexShaderConstant(1, kRustleSeries[1], 1);
    renderer->setVertexShaderConstant(2, kRustleSeries[2], 1);
    renderer->setVertexShaderConstant(4, &world, 4);
    renderer->setVertexShaderConstant(0xc, &viewProjection, 4);
    // The registers read the fields as they lie in the original object: c20
    // from +0x10 (the time and c21's x, y, z), c25 from +0x44 (its x, y, z
    // and c26's x).
    const float c20[4] = {m_time, m_c21[0], m_c21[1], m_c21[2]};
    const float c25[4] = {m_c25[0], m_c25[1], m_c25[2], m_c26[0]};
    renderer->setVertexShaderConstant(0x14, c20, 1);
    renderer->setVertexShaderConstant(0x15, m_c21.data(), 1);
    renderer->setVertexShaderConstant(0x16, m_c22.data(), 1);
    renderer->setVertexShaderConstant(0x17, m_c23.data(), 1);
    renderer->setVertexShaderConstant(0x18, m_c24.data(), 1);
    renderer->setVertexShaderConstant(0x19, c25, 1);
    renderer->setVertexShaderConstant(0x1a, m_c26.data(), 1);
    renderer->setVertexShaderConstant(0x1b, m_c27.data(), 1);
    const float c17[4] = {kHalf, 0.0f, 0.0f, 0.0f};
    renderer->setVertexShaderConstant(0x11, c17, 1);
    return true;
}

// MA 0x00194e30 (unnamed)
void TreeRustleShader::setPeriod(float value) {
    m_c21[3] = 0.0f;
    const float v = static_cast<float>(X87(kPeriodScale) / X87(value));
    m_c21[0] = v;
    m_c21[1] = v;
    m_c21[2] = v;
}

// MA 0x00194e50 (unnamed)
void TreeRustleShader::setC22(float value) {
    m_c22 = {value, value, value, 0.0f};
}

// MA 0x00194e70 (unnamed)
void TreeRustleShader::setC23(float x, float y, float z) {
    m_c23 = {x, y, z, 0.0f};
}

// MA 0x00194e90 (unnamed)
void TreeRustleShader::setC25(const Vec3& v) {
    m_c25 = {v.x, v.y, v.z};
}

// MA 0x00194eb0 (unnamed)
void TreeRustleShader::setC24(float value) {
    m_c24[3] = 1.0f;
    const float v = static_cast<float>(X87(value) * X87(kInv255));
    m_c24[0] = v;
    m_c24[1] = v;
    m_c24[2] = v;
}

// MA 0x00194ed0 (unnamed)
void TreeRustleShader::setC27(float value) {
    m_c27[3] = 1.0f;
    const float v = static_cast<float>(X87(value) * X87(kInv255));
    m_c27[0] = v;
    m_c27[1] = v;
    m_c27[2] = v;
}

// MA 0x00194ef0 (unnamed)
void TreeRustleShader::setC26(float value) {
    const float v = static_cast<float>(1.0 / X87(value));
    m_c26 = {v, v, v, v};
}

} // namespace ma::game
