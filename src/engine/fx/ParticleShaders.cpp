#include "engine/fx/ParticleShaders.h"

#include "core/Scalar.h"
#include "core/Transform.h"
#include "engine/render/EmbeddedPrograms.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgVertexShader.h"

#include <bit>

namespace ma::engine::mgfx {

namespace {

// The constants as stored in the executable.
inline constexpr float kColorScale = std::bit_cast<float>(0x3b000000u);          // 1/512, MA 0x311d84
inline constexpr float kBillboardAlphaScale = std::bit_cast<float>(0x3b004020u); // 1/511, MA 0x31fe98
inline constexpr float kOrientedAlphaScale = std::bit_cast<float>(0x3b808081u);  // 1/255, MA 0x2e97f4
inline constexpr float kHalf = 0.5f;                                             // MA 0x2e9e64

// The renderer's program for `fvf` (slot 59), with its creation reference
// dropped once the shader reference holds it.
void bindProgram(VertexShaderRef& shader, std::uint32_t fvf, std::uint32_t program) {
    mgD3DRenderer* renderer = mgD3DRenderer::get();
    mgVertexShader* made = nullptr;
    // OpenMA: Renderer::Get gives null after shutdown, which the original
    // never meets here.
    if (renderer != nullptr)
        made = renderer->createVertexShaderFromFvf(fvf, embeddedVertexProgram(program));
    shader.setShader(made);
    if (made != nullptr)
        made->release();
}

// c16 of both shaders: the colour bytes (blue, green, red, alpha) as
// (r, g, b) / 512 and alpha times `alphaScale`.
void colorConstant(const std::uint8_t* bgra, float alphaScale, float* out) {
    out[0] = static_cast<float>(static_cast<X87>(bgra[2]) * kColorScale);
    out[1] = static_cast<float>(static_cast<X87>(bgra[1]) * kColorScale);
    out[2] = static_cast<float>(static_cast<X87>(bgra[0]) * kColorScale);
    out[3] = static_cast<float>(static_cast<X87>(bgra[3]) * alphaScale);
}

} // namespace

// --- BillboardParticleShader ---------------------------------------------------------------

// MA 0x00212ab0
BillboardParticleShader::BillboardParticleShader(std::uint32_t fvf) {
    m_fvf = fvf;
    bindProgram(*this, fvf, kProgram);
}

// MA 0x00212b60 mgFX::BillboardParticleShader::Clone
bool BillboardParticleShader::clone(VertexShaderRef** out) {
    auto* copy = new BillboardParticleShader(m_fvf);
    *out = copy;
    if (!copy->copyFrom(*this)) {
        (*out)->release();
        *out = nullptr;
    }
    return true;
}

// MA 0x002129e0 mgFX::BillboardParticleShader::CopyFrom
bool BillboardParticleShader::copyFrom(const VertexShaderRef& other) {
    if (!VertexShaderRef::copyFrom(other))
        return false;
    const auto& o = static_cast<const BillboardParticleShader&>(other);
    m_roll = o.m_roll;
    for (int i = 0; i < 4; ++i)
        m_size[i] = o.m_size[i];
    m_basis = o.m_basis;
    m_color[2] = o.m_color[2];
    m_color[1] = o.m_color[1];
    m_color[0] = o.m_color[0];
    m_color[3] = o.m_color[3];
    return true;
}

// MA 0x00212c30 mgFX::BillboardParticleShader::Apply
bool BillboardParticleShader::apply() {
    mgD3DRenderer* renderer = mgD3DRenderer::get();
    if (renderer == nullptr) // OpenMA: after shutdown
        return true;
    mgD3DCamera* camera = renderer->activeCamera(); // slot 37
    renderer->setVertexShaderConstant(0x50, m_size, 1);
    Mat44 m = Mat44::rotationZ(m_roll) * m_basis;
    // OpenMA: the original reads the camera unchecked.
    if (camera != nullptr)
        m *= *camera->viewProjectionMatrix(); // slot 17
    m.transpose();
    renderer->setVertexShaderConstant(0, &m, 4);
    // The fog is read and not used.
    std::uint8_t fogColor[4] = {};
    float fogStart = 0.0f;
    float fogEnd = 0.0f;
    renderer->getFog(fogColor, &fogStart, &fogEnd); // slot 51
    float color[4];
    colorConstant(m_color, kBillboardAlphaScale, color);
    renderer->setVertexShaderConstant(0x10, color, 1);
    const float c17[4] = {kHalf, 0.0f, 0.0f, 0.0f};
    renderer->setVertexShaderConstant(0x11, c17, 1);
    return true;
}

// MA 0x00212a50 mgFX::BillboardParticleShader::SetSize
void BillboardParticleShader::setSize(float size) {
    m_size[0] = size;
    m_size[1] = size;
    m_size[2] = size;
    m_size[3] = 1.0f;
}

// MA 0x00212a70 mgFX::BillboardParticleShader::SetPosition
void BillboardParticleShader::setPosition(const Vec3& position) {
    m_basis.setRow(3, position);
}

// MA 0x00212a90 mgFX::BillboardParticleShader::SetColor
void BillboardParticleShader::setColor(const std::uint8_t* bgra) {
    m_color[2] = bgra[2];
    m_color[1] = bgra[1];
    m_color[0] = bgra[0];
    m_color[3] = bgra[3];
}

// --- OrientedParticleShader ----------------------------------------------------------------

// MA 0x00212e60
OrientedParticleShader::OrientedParticleShader() {
    m_fvf = kFvf;
    bindProgram(*this, kFvf, kProgram);
}

// MA 0x00212f40 (named maybe_mgFX::OrientedParticleShader::Clone)
bool OrientedParticleShader::clone(VertexShaderRef** out) {
    auto* copy = new OrientedParticleShader();
    *out = copy;
    if (!copy->copyFrom(*this)) {
        (*out)->release();
        *out = nullptr;
    }
    return true;
}

// MA 0x00213000 mgFX::OrientedParticleShader::CopyFrom
bool OrientedParticleShader::copyFrom(const VertexShaderRef& other) {
    if (!VertexShaderRef::copyFrom(other))
        return false;
    const auto& o = static_cast<const OrientedParticleShader&>(other);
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

// MA 0x002130c0 (named maybe_mgFX::OrientedParticleShader::Apply). Two of
// its matrices are built and then thrown away (sic): the world matrix it
// reads and the camera-facing basis it builds are each overwritten by
// RotationX, RotationY and RotationZ in turn (each makes a new matrix), so
// what is used is RotationZ(roll), inverted for the eye vector and with the
// particle's position for the transform.
bool OrientedParticleShader::apply() {
    mgD3DRenderer* renderer = mgD3DRenderer::get();
    if (renderer == nullptr) // OpenMA: after shutdown
        return true;
    mgD3DCamera* camera = renderer->activeCamera(); // slot 37
    if (camera == nullptr)                          // OpenMA: the original reads the camera unchecked
        return true;
    Vec3 eye;
    camera->position(&eye); // slot 6

    // The direction to the eye in the particle's frame.
    Mat44 inverse;
    renderer->getWorldMatrix(&inverse); // slot 30
    inverse = Mat44::rotationX(m_euler.x);
    inverse = Mat44::rotationY(m_euler.y);
    inverse = Mat44::rotationZ(m_euler.z);
    (void)inverse.invert();
    Vec3 toEye{static_cast<float>(static_cast<X87>(eye.x) - m_position.x),
               static_cast<float>(static_cast<X87>(eye.y) - m_position.y),
               static_cast<float>(static_cast<X87>(eye.z) - m_position.z)};
    inverse.rotateInPlace(toEye); // MA 0x001f6770 Vec3::RotateByMatrix3

    // The transform.
    Transform cameraTransform;
    cameraTransform.setIdentityEuler();
    camera->transform(&cameraTransform); // slot 7
    Vec3 dir;
    Vec3 up;
    cameraTransform.getDirectionUp(&dir, &up);
    Mat44 m = Mat44::fromDirectionUp(Vec3{-dir.x, -dir.y, -dir.z}, up);
    m = Mat44::rotationX(m_euler.x);
    m = Mat44::rotationY(m_euler.y);
    m = Mat44::rotationZ(m_euler.z);
    m.setRow(3, m_position);
    m *= *camera->viewProjectionMatrix(); // slot 17
    m.transpose();
    renderer->setVertexShaderConstant(0, &m, 4);

    // The highlight: (eye . light)^power, from the front or (by its
    // absolute value) the back.
    const float c4[4] = {toEye.x, toEye.y, toEye.z, 0.0f};
    X87 highlight = 0.0;
    if (m_lit) {
        toEye.normalize(); // MA 0x00037c50 Vector3::Normalize
        const X87 dot = (static_cast<X87>(toEye.z) * m_lightDirection.z +
                         static_cast<X87>(toEye.y) * m_lightDirection.y) +
                        static_cast<X87>(toEye.x) * m_lightDirection.x;
        const auto dotF = static_cast<float>(dot);
        if (dot < 0.0)
            highlight = math::pow(static_cast<float>(math::abs(dotF)), m_backPower) * m_backScale;
        else
            highlight = math::pow(dotF, m_frontPower) * m_frontScale;
    }
    const float c5[4] = {m_c5x, static_cast<float>(static_cast<X87>(m_c5y) * kHalf),
                         static_cast<float>(highlight), 0.0f};
    float color[4];
    colorConstant(m_color, kOrientedAlphaScale, color);
    const float c17[4] = {kHalf, 0.0f, 0.0f, 0.0f};
    renderer->setVertexShaderConstant(0x50, m_size, 1);
    renderer->setVertexShaderConstant(4, c4, 1);
    renderer->setVertexShaderConstant(5, c5, 1);
    renderer->setVertexShaderConstant(0x10, color, 1);
    renderer->setVertexShaderConstant(0x11, c17, 1);
    return true;
}

// MA 0x00213080 mgFX::OrientedParticleShader::SetColor
bool OrientedParticleShader::setColor(std::uint32_t argb) {
    m_color[2] = static_cast<std::uint8_t>(argb >> 16);
    m_color[1] = static_cast<std::uint8_t>(argb >> 8);
    m_color[0] = static_cast<std::uint8_t>(argb);
    m_color[3] = static_cast<std::uint8_t>(argb >> 24);
    return true;
}

// MA 0x002130a0 mgFX::OrientedParticleShader::SetSize
void OrientedParticleShader::setSize(float size) {
    m_size[0] = size;
    m_size[1] = size;
    m_size[2] = size;
    m_size[3] = 1.0f;
}

} // namespace ma::engine::mgfx
