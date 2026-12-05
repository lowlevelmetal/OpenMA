# Adapted from OpenMM2 (GPL-3.0-or-later, same author).
if(TARGET ma_render AND TARGET ma_xgfx AND TARGET ma_vfs)
    add_executable(rendertest main.cpp Conformance.cpp XgfxCases.cpp)
    target_link_libraries(rendertest PRIVATE OpenMA::render OpenMA::xgfx OpenMA::vfs)
    if(MINGW)
        # The project builds with UNICODE, so SDL_main provides wmain/wWinMain;
        # MinGW only uses those entry points with -municode.
        target_link_options(rendertest PRIVATE -municode)
    endif()
endif()

# The RHI conformance check: every feature case through both backends,
# compared (Conformance.h). Headless (SDL's offscreen video driver), so it
# needs a GPU or a software Vulkan/OpenGL driver but never a desktop; it is
# skipped where a backend cannot be created.
if(TARGET rendertest AND OPENMA_BUILD_TESTS AND OPENMA_ENABLE_VULKAN AND OPENMA_ENABLE_OPENGL)
    add_test(NAME render.conformance COMMAND rendertest --conformance)
    set_tests_properties(render.conformance PROPERTIES
        SKIP_RETURN_CODE 77
        TIMEOUT 300
        ENVIRONMENT "SDL_VIDEO_DRIVER=offscreen;SDL_AUDIO_DRIVER=dummy")
endif()
