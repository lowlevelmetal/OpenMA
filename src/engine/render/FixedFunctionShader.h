#pragma once

// The fixed-function vertex shader reference (vtable 0x2ea868 under
// VertexShaderRef; 0x10 bytes): what the renderer's slot 57 and a mesh's
// "SIMPLE" shader give (MA 0x00033c70). It holds the embedded program
// 0x345b38 with the declaration 0x345bdc (v0 position, v2 normal, v9 one UV
// set) and the FVF flags 0x1003.

#include "engine/render/VertexShaderRef.h"

#include <cstdint>

namespace ma::engine {

class FixedFunctionShader : public VertexShaderRef {
public:
    static constexpr std::uint32_t kFvf = 0x1003;
    static constexpr std::uint32_t kProgram = 0x00345b38;
    static constexpr std::uint32_t kDeclaration = 0x00345bdc;

    // MA 0x0003b9f0: the shader made from the declaration and the program
    // (renderer slot 58), held, its creation reference dropped; the FVF
    // flags 0x1003.
    FixedFunctionShader();
    // slot 0: MA 0x0003ba70 (deleting), MA 0x0003ba90
    ~FixedFunctionShader() override = default;

    // slot 4 MA 0x0003baa0: a new fixed-function shader (from the shader
    // heap) that copies this one (slot 5); released and null when the copy
    // fails. True.
    bool clone(VertexShaderRef** out) override;
};

} // namespace ma::engine
