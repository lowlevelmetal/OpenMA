#include "game/subobj/ModifierShaders.h"

#include "core/X87.h"
#include "engine/core/GameTimer.h"
#include "engine/render/EmbeddedPrograms.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgVertexShader.h"
#include "engine/scene/RenderItem.h"
#include "engine/scene/SceneNode.h"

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
    // OpenMA (frame rate, PLAN 4.11): once per game frame, at its first
    // Apply, and drawn blended from the previous game frame's offsets (the
    // original advances on every Apply: once per frame and mesh at 30 Hz).
    if (const std::uint32_t frame = engine::SceneNode::gameFrame(); frame != m_advanceFrame) {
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
    if (const std::uint32_t frame = engine::SceneNode::gameFrame(); frame != m_advanceFrame) {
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

} // namespace ma::game
