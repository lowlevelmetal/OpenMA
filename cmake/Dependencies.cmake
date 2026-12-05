# Adapted from OpenMM2 (GPL-3.0-or-later, same author).
# Third-party dependencies.
#
# Every dependency is pinned to an upstream release tag (stb, which has none,
# to a commit and its SHA-256). Their licences ship in the packages
# (cmake/Packaging.cmake). When
# OPENMA_USE_SYSTEM_DEPS is ON, an installed package is preferred where one is
# commonly available (Linux distributions); otherwise the source is fetched and
# built as part of the project, which is what Windows builds do.

include(FetchContent)

set(FETCHCONTENT_QUIET ON)
set(FETCHCONTENT_UPDATES_DISCONNECTED ON)
if(OPENMA_USE_SYSTEM_DEPS)
    set(FETCHCONTENT_TRY_FIND_PACKAGE_MODE OPT_IN)
else()
    set(FETCHCONTENT_TRY_FIND_PACKAGE_MODE NEVER)
endif()

# Let our set() calls below override option() defaults in fetched projects.
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)

# --- SDL3: windowing, input, audio device, file dialogs ----------------------
set(SDL_SHARED OFF)
set(SDL_STATIC ON)
set(SDL_TEST_LIBRARY OFF)
set(SDL_EXAMPLES OFF)
set(SDL_TESTS OFF)
set(SDL_INSTALL OFF)
FetchContent_Declare(SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-3.4.18
    GIT_SHALLOW TRUE
    SYSTEM
    FIND_PACKAGE_ARGS 3.2 CONFIG)

# --- miniz: PNG writing (screenshots) and DEFLATE ---------------------------
# Built from its sources directly; its upstream CMake setup is geared toward
# standalone use.
FetchContent_Declare(miniz
    GIT_REPOSITORY https://github.com/richgel999/miniz.git
    GIT_TAG 3.1.2
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR _no_cmake)

# --- ENet: reliable UDP transport for multiplayer (net) ----------------------
FetchContent_Declare(enet
    GIT_REPOSITORY https://github.com/lsalzman/enet.git
    GIT_TAG v1.3.18
    GIT_SHALLOW TRUE
    SYSTEM)

# --- miniupnpc: UPnP IGD automatic port forwarding ---------------------------
set(UPNPC_BUILD_STATIC ON)
set(UPNPC_BUILD_SHARED OFF)
set(UPNPC_BUILD_TESTS OFF)
set(UPNPC_BUILD_SAMPLE OFF)
set(UPNPC_NO_INSTALL ON)
FetchContent_Declare(miniupnpc
    GIT_REPOSITORY https://github.com/miniupnp/miniupnp.git
    GIT_TAG miniupnpc_2_3_3
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR miniupnpc
    SYSTEM)

# --- Dear ImGui: setup screen, settings page, debug tooling ------------------
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.92.9
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR _no_cmake)

FetchContent_MakeAvailable(SDL3 miniz enet miniupnpc imgui)

# miniz ---------------------------------------------------------------------
set(_miniz_gen "${miniz_BINARY_DIR}/generated")
file(WRITE "${_miniz_gen}/miniz_export.h" "#pragma once\n#define MINIZ_EXPORT\n")
add_library(openma_miniz STATIC
    "${miniz_SOURCE_DIR}/miniz.c"
    "${miniz_SOURCE_DIR}/miniz_tdef.c"
    "${miniz_SOURCE_DIR}/miniz_tinfl.c"
    "${miniz_SOURCE_DIR}/miniz_zip.c")
target_include_directories(openma_miniz SYSTEM PUBLIC "${miniz_SOURCE_DIR}" "${_miniz_gen}")
target_compile_definitions(openma_miniz PUBLIC MINIZ_NO_ZLIB_COMPATIBLE_NAMES)
set_target_properties(openma_miniz PROPERTIES POSITION_INDEPENDENT_CODE ON)
add_library(OpenMA::miniz ALIAS openma_miniz)

# ENet: upstream does not export its include directory or Windows libs for MSVC.
target_include_directories(enet SYSTEM PUBLIC "${enet_SOURCE_DIR}/include")
if(WIN32 AND NOT MINGW)
    target_link_libraries(enet PUBLIC winmm ws2_32)
endif()
add_library(OpenMA::enet ALIAS enet)

# Dear ImGui with the SDL3 platform backend; renderer backends are added by the
# renderer libraries that need them.
add_library(openma_imgui STATIC
    "${imgui_SOURCE_DIR}/imgui.cpp"
    "${imgui_SOURCE_DIR}/imgui_draw.cpp"
    "${imgui_SOURCE_DIR}/imgui_tables.cpp"
    "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
    "${imgui_SOURCE_DIR}/imgui_demo.cpp"
    "${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp")
target_include_directories(openma_imgui SYSTEM PUBLIC "${imgui_SOURCE_DIR}" "${imgui_SOURCE_DIR}/backends")
target_link_libraries(openma_imgui PUBLIC SDL3::SDL3)
target_compile_definitions(openma_imgui PUBLIC IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
add_library(OpenMA::imgui ALIAS openma_imgui)

# --- Vulkan: headers + volk loader + VMA (no link-time dependency on a loader)
if(OPENMA_ENABLE_VULKAN)
    FetchContent_Declare(VulkanHeaders
        GIT_REPOSITORY https://github.com/KhronosGroup/Vulkan-Headers.git
        GIT_TAG vulkan-sdk-1.4.363.0
        GIT_SHALLOW TRUE
        SYSTEM)
    set(VOLK_PULL_IN_VULKAN OFF)
    FetchContent_Declare(volk
        GIT_REPOSITORY https://github.com/zeux/volk.git
        GIT_TAG vulkan-sdk-1.4.363.0
        GIT_SHALLOW TRUE
        SYSTEM)
    set(VMA_ENABLE_INSTALL OFF)
    FetchContent_Declare(VulkanMemoryAllocator
        GIT_REPOSITORY https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator.git
        GIT_TAG v3.4.0
        GIT_SHALLOW TRUE
        SYSTEM)
    # glslang: GLSL to SPIR-V at runtime for the shaders the device compiles
    # (render::Device::createShader). Always built from source, the same
    # release as the headers, without its optimiser, tools or HLSL front end.
    set(GLSLANG_TESTS OFF)
    set(GLSLANG_ENABLE_INSTALL OFF)
    set(ENABLE_GLSLANG_BINARIES OFF)
    set(ENABLE_HLSL OFF)
    set(ENABLE_OPT OFF)
    set(ENABLE_SPVREMAPPER OFF)
    set(ENABLE_CTEST OFF)
    set(BUILD_EXTERNAL OFF)
    set(ALLOW_EXTERNAL_SPIRV_TOOLS OFF)
    FetchContent_Declare(glslang
        GIT_REPOSITORY https://github.com/KhronosGroup/glslang.git
        GIT_TAG vulkan-sdk-1.4.363.0
        GIT_SHALLOW TRUE
        SYSTEM)
    FetchContent_MakeAvailable(VulkanHeaders volk VulkanMemoryAllocator glslang)
    target_link_libraries(volk PUBLIC Vulkan::Headers)
    target_link_libraries(VulkanMemoryAllocator INTERFACE Vulkan::Headers)
    # glslang's own warnings are not ours to fix.
    foreach(_glslang_target glslang glslang-default-resource-limits OSDependent GenericCodeGen MachineIndependent SPIRV)
        if(TARGET ${_glslang_target})
            get_target_property(_aliased ${_glslang_target} ALIASED_TARGET)
            if(NOT _aliased)
                target_compile_options(${_glslang_target} PRIVATE $<IF:$<CXX_COMPILER_ID:MSVC>,/w,-w>)
            endif()
        endif()
    endforeach()
endif()

# --- stb: header-only libraries (stb_truetype for fonts) --------------------
# Pinned to a master commit (stb has no release tags). Consumers compile the
# implementation themselves (STB_IMAGE_IMPLEMENTATION in one source file).
FetchContent_Declare(stb
    URL https://github.com/nothings/stb/archive/2c980bb59875b0d32144a71867fbdebb2f77cd20.tar.gz
    URL_HASH SHA256=9a955b1b49a4410088a2e0ee2a9c057c3c907d0c1d75454144cb980aca0ba515
    SOURCE_SUBDIR _no_cmake)
FetchContent_MakeAvailable(stb)
add_library(openma_stb INTERFACE)
target_include_directories(openma_stb SYSTEM INTERFACE "${stb_SOURCE_DIR}")
add_library(OpenMA::stb ALIAS openma_stb)

# --- Tests -------------------------------------------------------------------
if(OPENMA_BUILD_TESTS)
    set(gtest_force_shared_crt ON)
    set(INSTALL_GTEST OFF)
    set(BUILD_GMOCK OFF)
    FetchContent_Declare(GTest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.18.0
        GIT_SHALLOW TRUE
        SYSTEM
        FIND_PACKAGE_ARGS 1.14 NAMES GTest)
    FetchContent_MakeAvailable(GTest)
    if(NOT TARGET GTest::gtest_main AND TARGET gtest_main)
        add_library(GTest::gtest_main ALIAS gtest_main)
    endif()
endif()

find_package(Threads REQUIRED)
