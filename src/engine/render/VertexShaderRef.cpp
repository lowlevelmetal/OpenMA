#include "engine/render/VertexShaderRef.h"

#include "core/X87.h"
#include "engine/core/Memory.h"
#include "engine/render/EmbeddedPrograms.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgVertexShader.h"

#include <new>

namespace ma::engine {

namespace {
mem::Heap* g_vertexShaderHeap = nullptr; // 0x367638 (0x367634 keeps the heap of the last allocation)
}

mem::Heap* vertexShaderHeap() {
    mem::createHeapOnce(g_vertexShaderHeap, 0x7fffffff, "GraphRend\\VertexShaders", mem::kHeapUsePools);
    return g_vertexShaderHeap;
}

// MA 0x00033730 VertexShaderHeap::Alloc. OpenMA: the memory is the C++
// allocator's; the heap is an accounting category (engine/core/Memory.h).
void* VertexShaderRef::operator new(std::size_t size) {
    vertexShaderHeap();
    return ::operator new(size);
}

void VertexShaderRef::operator delete(void* p) noexcept {
    ::operator delete(p);
}

// MA 0x00035810 VertexShaderRef::~VertexShaderRef (MA 0x000359e0 deleting)
VertexShaderRef::~VertexShaderRef() {
    if (m_shader != nullptr)
        m_shader->release();
}

// MA 0x00035870 VertexShaderRef::Create
bool VertexShaderRef::clone(VertexShaderRef** out) {
    VertexShaderRef* copy = new VertexShaderRef();
    *out = copy;
    if (!copy->copyFrom(*this)) {
        (*out)->release();
        *out = nullptr;
    }
    return true;
}

// MA 0x00035950
bool VertexShaderRef::copyFrom(const VertexShaderRef& other) {
    if (&other != this) {
        m_shader = other.m_shader;
        if (m_shader != nullptr) // OpenMA: the original takes the reference unchecked
            m_shader->addRef();
        m_fvf = other.m_fvf;
    }
    return true;
}

// MA 0x00035980
bool VertexShaderRef::apply() {
    if (m_shader == nullptr) // OpenMA: the original calls through it unchecked
        return false;
    return m_shader->setTransformConstants();
}

// MA 0x00035990
bool VertexShaderRef::setShader(mgVertexShader* shader) {
    if (m_shader != nullptr)
        m_shader->release();
    m_shader = shader;
    if (shader != nullptr)
        shader->addRef();
    return true;
}

// MA 0x000359c0
bool VertexShaderRef::getShader(mgVertexShader** out) const {
    if (m_shader != nullptr) {
        m_shader->addRef();
        *out = m_shader;
    }
    return true;
}

// --- OverlayQuadShader ----------------------------------------------------------------------

// MA 0x0003c170
OverlayQuadShader::OverlayQuadShader() {
    mgD3DRenderer* renderer = mgD3DRenderer::get();
    m_fvf = kFvf;
    mgVertexShader* shader = nullptr;
    // OpenMA: Renderer::Get gives null after shutdown, which the original
    // never meets here.
    if (renderer != nullptr)
        shader = renderer->createVertexShaderFromFvf(kFvf, embeddedVertexProgram(kProgram));
    setShader(shader);
    if (shader != nullptr)
        shader->release();
}

// MA 0x0003c310
void OverlayQuadShader::setColor(std::uint32_t argb) {
    m_color[2] = static_cast<std::uint8_t>(argb >> 16);
    m_color[1] = static_cast<std::uint8_t>(argb >> 8);
    m_color[0] = static_cast<std::uint8_t>(argb);
    m_color[3] = static_cast<std::uint8_t>(argb >> 24);
}

std::uint32_t OverlayQuadShader::color() const {
    return static_cast<std::uint32_t>(m_color[0]) | (static_cast<std::uint32_t>(m_color[1]) << 8) |
           (static_cast<std::uint32_t>(m_color[2]) << 16) | (static_cast<std::uint32_t>(m_color[3]) << 24);
}

// MA 0x0003c210
bool OverlayQuadShader::apply() {
    constexpr float kByteToUnit = 0.003921569f; // MA 0x2e97f4 (1 / 255)
    const float offset[4] = {m_offset.x, m_offset.y, 0.0f, 0.0f};
    const float scale[4] = {m_scaleX, m_scaleY, 1.0f, 1.0f};
    const float color[4] = {static_cast<float>(static_cast<X87>(m_color[2]) * kByteToUnit),
                            static_cast<float>(static_cast<X87>(m_color[1]) * kByteToUnit),
                            static_cast<float>(static_cast<X87>(m_color[0]) * kByteToUnit),
                            static_cast<float>(static_cast<X87>(m_color[3]) * kByteToUnit)};
    mgD3DRenderer* renderer = mgD3DRenderer::get();
    if (renderer == nullptr) // OpenMA: see the constructor
        return true;
    renderer->setVertexShaderConstant(0, offset, 1);
    renderer->setVertexShaderConstant(1, scale, 1);
    renderer->setVertexShaderConstant(16, color, 1);
    return true;
}

} // namespace ma::engine
