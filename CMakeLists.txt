# Adapted from OpenMM2 (GPL-3.0-or-later, same author).
cmake_minimum_required(VERSION 3.25...4.0)

project(OpenMA
    VERSION 0.1.0
    DESCRIPTION "Open source reimplementation of MechAssault"
    HOMEPAGE_URL "https://github.com/lowlevelmetal/OpenMA"
    LANGUAGES C CXX)

if(PROJECT_SOURCE_DIR STREQUAL PROJECT_BINARY_DIR)
    message(FATAL_ERROR "In-source builds are not supported. Use a build directory or a preset.")
endif()

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")

option(OPENMA_BUILD_TESTS "Build unit tests" ON)
option(OPENMA_BUILD_TOOLS "Build developer tools (matool, rendertest)" ON)
option(OPENMA_ENABLE_VULKAN "Build the Vulkan renderer" ON)
option(OPENMA_ENABLE_OPENGL "Build the OpenGL fallback renderer" ON)
option(OPENMA_USE_SYSTEM_DEPS "Prefer system packages over fetching dependencies" ON)
option(OPENMA_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

if(NOT OPENMA_ENABLE_VULKAN AND NOT OPENMA_ENABLE_OPENGL)
    message(FATAL_ERROR "At least one renderer (Vulkan or OpenGL) must be enabled.")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 11)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

# Keep all runtime artifacts together so the game, tools and tests can find
# each other (and shared libraries) without installation.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/lib")

include(CompilerOptions)
include(Dependencies)
include(Shaders)
include(Fonts)
include(PortModules)

# Source modules in dependency order; see src/CMakeLists.txt for what each
# one holds. A module is built only once src/<module>/CMakeLists.txt exists,
# so modules land independently without editing this list. A module may link
# only modules listed before it.
set(OPENMA_MODULES core vfs fmt model moe platform render xgfx input audio video ui net nal engine game app)

add_subdirectory(src)

if(OPENMA_BUILD_TOOLS)
    add_subdirectory(tools)
endif()

if(OPENMA_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

include(Packaging)
