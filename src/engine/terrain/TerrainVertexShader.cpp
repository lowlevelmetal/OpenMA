#include "engine/terrain/TerrainVertexShader.h"

#include "core/X87.h"
#include "engine/render/EmbeddedPrograms.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgVertexShader.h"

namespace ma::engine {

namespace {

// MA 0x002e97f4 (1 / 255)
constexpr float kByteToUnit = 0.003921569f;
// MA 0x002eba2c
constexpr float kAlphaScale = 0.25f;
// The c19 constant (0x3b83126f, immediates).
constexpr float kDepthOffset = 0.004f;

} // namespace

// MA 0x00068000 TerrainVertexShader::TerrainVertexShader
TerrainVertexShader::TerrainVertexShader(std::uint32_t fvf) {
    // (MA 0x000357f0 VertexShaderRef::VertexShaderRef: no shader, FVF 0.)
    if (m_fvf != fvf) {
        mgD3DRenderer* renderer = mgD3DRenderer::get(); // MA 0x00033620
        m_fvf = fvf;
        mgVertexShader* shader = nullptr;
        // OpenMA: Renderer::Get gives null after shutdown, which the original
        // never meets here.
        if (renderer != nullptr)
            shader = renderer->createVertexShaderFromFvf(fvf, embeddedVertexProgram(kProgram)); // slot 59
        setShader(shader); // MA 0x00035990
        // The original then calls the shader's slot 1, AddRef (the overlay
        // quad shader, MA 0x0003c170, calls slot 2 there): the creation
        // reference is kept as well.
        if (shader != nullptr)
            shader->addRef();
    }
    addRef(); // MA 0x0002d770 SerializeObj::AddRef
}

// MA 0x000680a0 (named GoGuiRenderNode::ApplyRenderStates)
bool TerrainVertexShader::apply() {
    VertexShaderRef::apply(); // MA 0x00035980
    const float color[4] = {static_cast<float>(static_cast<X87>(m_color[2]) * kByteToUnit),
                            static_cast<float>(static_cast<X87>(m_color[1]) * kByteToUnit),
                            static_cast<float>(static_cast<X87>(m_color[0]) * kByteToUnit),
                            static_cast<float>(static_cast<X87>(m_color[3]) * kByteToUnit)};
    const float width[4] = {m_width, m_width, m_width, m_width};
    mgD3DRenderer* renderer = mgD3DRenderer::get();
    if (renderer == nullptr) // OpenMA: see the constructor
        return true;
    renderer->setVertexShaderConstant(16, color, 1); // slot 60
    renderer->setVertexShaderConstant(17, width, 1);
    Vec3 eye;
    if (mgD3DCamera* camera = renderer->activeCamera(); camera != nullptr) // slot 37; OpenMA: null-checked
        camera->position(&eye);                                            // slot 6
    const float position[4] = {eye.x, eye.y, eye.z, 1.0f};
    renderer->setVertexShaderConstant(10, position, 1);
    const float offset[4] = {kDepthOffset, kDepthOffset, kDepthOffset, kDepthOffset};
    renderer->setVertexShaderConstant(19, offset, 1);
    return true;
}

// MA 0x000681d0 (named TerrainVertexShader::SetColor)
void TerrainVertexShader::setColor(std::uint32_t argb) {
    m_color[2] = static_cast<std::uint8_t>(argb >> 16);
    m_color[3] = static_cast<std::uint8_t>(argb >> 24);
    m_color[1] = static_cast<std::uint8_t>(argb >> 8);
    m_color[0] = static_cast<std::uint8_t>(argb);
    m_color[3] = static_cast<std::uint8_t>(ftol32(static_cast<X87>(argb >> 24) * kAlphaScale));
}

} // namespace ma::engine
