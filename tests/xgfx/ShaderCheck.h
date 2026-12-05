#pragma once

// Compiles a generated shader for both backends with glslang (no GPU): the
// Vulkan GLSL to SPIR-V, the OpenGL GLSL 3.30 parsed as a driver would.

#include "render/ShaderSource.h"
#include "render/Types.h"
#ifdef OPENMA_HAS_VULKAN
#include "render/ShaderCompiler.h"
#endif

#include <gtest/gtest.h>

#include <string>

namespace ma::test {

inline ::testing::AssertionResult compilesForBothBackends(const render::ShaderDesc& desc) {
#ifdef OPENMA_HAS_VULKAN
    using render::Backend;
    using render::ShaderStage;
    for (ShaderStage stage : {ShaderStage::Vertex, ShaderStage::Fragment}) {
        std::string error;
        const std::string vk = render::assembleShaderSource(Backend::Vulkan, stage, desc);
        if (!render::compileSpirv(stage, vk, &error))
            return ::testing::AssertionFailure()
                   << "Vulkan " << (stage == ShaderStage::Vertex ? "vertex" : "fragment") << ": " << error
                   << "\n"
                   << vk;
        const std::string gl = render::assembleShaderSource(Backend::OpenGL, stage, desc);
        if (!render::checkGlsl(stage, gl, &error))
            return ::testing::AssertionFailure()
                   << "OpenGL " << (stage == ShaderStage::Vertex ? "vertex" : "fragment") << ": " << error
                   << "\n"
                   << gl;
    }
#else
    (void)desc;
#endif
    return ::testing::AssertionSuccess();
}

} // namespace ma::test
