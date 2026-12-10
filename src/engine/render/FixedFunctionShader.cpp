#include "engine/render/FixedFunctionShader.h"

#include "engine/render/EmbeddedPrograms.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgVertexShader.h"

namespace ma::engine {

// MA 0x0003b9f0
FixedFunctionShader::FixedFunctionShader() {
    mgVertexShader* shader = mgD3DRenderer::instance()->createVertexShaderFromDecl( // slot 58
        embeddedDeclaration(kDeclaration), embeddedVertexProgram(kProgram));
    setShader(shader);     // MA 0x00035990
    if (shader != nullptr) // OpenMA: null without the program or the device
        shader->release(); // slot 2
    m_fvf = kFvf;
}

// MA 0x0003baa0
bool FixedFunctionShader::clone(VertexShaderRef** out) {
    FixedFunctionShader* copy = new FixedFunctionShader(); // VertexShaderHeap, 0x10 bytes
    *out = copy;
    if (!copy->copyFrom(*this)) { // slot 5
        (*out)->release();        // slot 3
        *out = nullptr;
    }
    return true;
}

} // namespace ma::engine
