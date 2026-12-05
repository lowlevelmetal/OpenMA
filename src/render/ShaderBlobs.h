// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

// Shaders embedded at build time by cmake/Shaders.cmake (see shaders/).

#include <cstddef>
#include <cstdint>
#include <span>

namespace ma::render::shaders {

#define MA_DECLARE_SHADER(name)                                                                                      \
    extern const std::uint8_t name##_spv[];                                                                          \
    extern const std::size_t name##_spv_size;                                                                        \
    extern const char name##_glsl[];

MA_DECLARE_SHADER(mesh_vert)
MA_DECLARE_SHADER(mesh_frag)
MA_DECLARE_SHADER(overlay_vert)
MA_DECLARE_SHADER(overlay_frag)
MA_DECLARE_SHADER(composite_vert)
MA_DECLARE_SHADER(composite_frag)

#undef MA_DECLARE_SHADER

// The preludes, for shaders compiled at runtime.
extern const char prelude_vk_glsl[];
extern const char prelude_gl_glsl[];
extern const char prelude_common_glsl[];

} // namespace ma::render::shaders

#define MA_SHADER_SPV(name)                                                                                          \
    std::span<const std::uint8_t>(::ma::render::shaders::name##_spv, ::ma::render::shaders::name##_spv_size)
#define MA_SHADER_GLSL(name) (::ma::render::shaders::name##_glsl)
