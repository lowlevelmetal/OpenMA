#pragma once

// Assembly of the shaders compiled at runtime (Device::createShader): the
// backend prelude, the stage defines, the texture stage declarations, the
// common prelude and the shader's own source. Shared by both backends.

#include "render/Types.h"

#include <cstdint>
#include <string>

namespace ma::render {

enum class ShaderStage : std::uint8_t { Vertex, Fragment };

// The complete GLSL text of one stage of `desc` for `backend` (Vulkan:
// GLSL 4.50 for SPIR-V; OpenGL: GLSL 3.30).
std::string assembleShaderSource(Backend backend, ShaderStage stage, const ShaderDesc& desc);

// A hash of everything that makes two descriptions compile alike (the
// sources and texture kinds; not the debug name).
std::uint64_t shaderHash(const ShaderDesc& desc);

} // namespace ma::render
