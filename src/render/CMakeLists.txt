# Adapted from OpenMM2 (GPL-3.0-or-later, same author).
add_library(ma_render STATIC
    Types.cpp
    Device.cpp
    TextureFormats.cpp
    Primitives.cpp
    ShaderSource.cpp
    DisplaySettings.cpp
    Projection.cpp
    Renderer.cpp
    ImageUtil.cpp
    ImGuiRenderer.cpp
    Overlay2D.cpp)
target_link_libraries(ma_render
    PUBLIC OpenMA::platform
    PRIVATE OpenMA::miniz)

if(OPENMA_ENABLE_VULKAN)
    target_sources(ma_render PRIVATE vulkan/VulkanDevice.cpp vulkan/VmaImpl.cpp ShaderCompiler.cpp)
    target_link_libraries(ma_render PRIVATE volk::volk VulkanMemoryAllocator glslang::glslang glslang::glslang-default-resource-limits)
    target_compile_definitions(ma_render PUBLIC OPENMA_HAS_VULKAN)
endif()

if(OPENMA_ENABLE_OPENGL)
    target_sources(ma_render PRIVATE opengl/GlApi.cpp opengl/GlDevice.cpp)
    target_compile_definitions(ma_render PUBLIC OPENMA_HAS_OPENGL)
endif()

openma_embed_shaders(ma_render
    PRELUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/shaders"
    SOURCES
        shaders/mesh.vert
        shaders/mesh.frag
        shaders/overlay.vert
        shaders/overlay.frag
        shaders/composite.vert
        shaders/composite.frag
    TEXTS
        shaders/prelude_vk.glsl
        shaders/prelude_gl.glsl
        shaders/prelude_common.glsl)

add_library(OpenMA::render ALIAS ma_render)
