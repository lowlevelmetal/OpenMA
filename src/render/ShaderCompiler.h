#pragma once

// GLSL to SPIR-V with glslang, for the shaders the Vulkan device compiles at
// runtime (Device::createShader), and a GLSL check for the OpenGL sources
// (tests). Only built with the Vulkan backend.

#include "render/ShaderSource.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace ma::render {

// Compiles a complete stage source (with its #version line) to SPIR-V for
// Vulkan 1.1. Returns nullopt and the compiler's log in `error` on failure.
std::optional<std::vector<std::uint32_t>> compileSpirv(ShaderStage stage, const std::string& source,
                                                       std::string* error);

// Parses and links a complete desktop GLSL stage source as an OpenGL driver
// would (no code is generated).
bool checkGlsl(ShaderStage stage, const std::string& source, std::string* error);

} // namespace ma::render
