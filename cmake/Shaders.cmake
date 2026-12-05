# Adapted from OpenMM2 (GPL-3.0-or-later, same author).
# Shader build pipeline.
#
# Shaders are written once in GLSL without a #version line, using the macros
# defined in src/render/shaders/prelude_*.glsl. At build time each shader is
# combined with a backend prelude, a stage define (MA_VERTEX / MA_FRAGMENT)
# and the common prelude (prelude_common.glsl):
#   * Vulkan: prelude_vk.glsl + common + source -> SPIR-V (glslc / glslangValidator)
#   * OpenGL: prelude_gl.glsl + common + source -> GLSL 3.30 source text
# and the results are embedded into a generated C++ source file. The
# preludes themselves are embedded as text too, for the shaders the device
# compiles at runtime (Device::createShader).

find_program(OPENMA_GLSLC glslc)
find_program(OPENMA_GLSLANG glslangValidator)

if(OPENMA_ENABLE_VULKAN AND NOT OPENMA_GLSLC AND NOT OPENMA_GLSLANG)
    message(FATAL_ERROR "Vulkan renderer requires glslc or glslangValidator to compile shaders "
                        "(install shaderc/glslang or the Vulkan SDK).")
endif()

set(OPENMA_SHADER_TOOL "${CMAKE_CURRENT_LIST_DIR}/ShaderTool.cmake")

# openma_embed_shaders(<target> PRELUDE_DIR <dir> SOURCES <files...> [TEXTS <files...>])
#
# Adds a generated source to <target> that defines, for each shader file
# `name.stage`, the symbols declared in render/ShaderBlobs.h, and for each
# text file `name.ext` a null-terminated `name_glsl` array.
function(openma_embed_shaders target)
    cmake_parse_arguments(ARG "" "PRELUDE_DIR" "SOURCES;TEXTS" ${ARGN})
    set(gen_dir "${CMAKE_CURRENT_BINARY_DIR}/shaders")
    file(MAKE_DIRECTORY "${gen_dir}")
    set(common "${ARG_PRELUDE_DIR}/prelude_common.glsl")

    set(outputs)
    set(entries)
    foreach(src IN LISTS ARG_SOURCES)
        get_filename_component(abs "${src}" ABSOLUTE)
        get_filename_component(fname "${src}" NAME)
        string(REPLACE "." "_" ident "${fname}")
        string(REGEX REPLACE "^.*\\." "" stage "${fname}")
        if(stage STREQUAL "vert")
            set(stage_define MA_VERTEX)
        else()
            set(stage_define MA_FRAGMENT)
        endif()

        if(OPENMA_ENABLE_VULKAN)
            set(vk_src "${gen_dir}/${fname}.vk.glsl")
            set(spv "${gen_dir}/${fname}.spv")
            if(OPENMA_GLSLC)
                set(compile_cmd "${OPENMA_GLSLC}" -fshader-stage=${stage} --target-env=vulkan1.1 -O
                                -Werror -o "${spv}" "${vk_src}")
            else()
                set(compile_cmd "${OPENMA_GLSLANG}" -S ${stage} --target-env vulkan1.1 -o "${spv}" "${vk_src}")
            endif()
            add_custom_command(
                OUTPUT "${spv}"
                COMMAND "${CMAKE_COMMAND}" -DMODE=concat "-DPRELUDE=${ARG_PRELUDE_DIR}/prelude_vk.glsl|${common}"
                        "-DDEFINE=${stage_define}" "-DINPUT=${abs}" "-DOUTPUT=${vk_src}" -P "${OPENMA_SHADER_TOOL}"
                COMMAND ${compile_cmd}
                DEPENDS "${abs}" "${ARG_PRELUDE_DIR}/prelude_vk.glsl" "${common}" "${OPENMA_SHADER_TOOL}"
                COMMENT "Compiling SPIR-V ${fname}"
                VERBATIM)
            list(APPEND outputs "${spv}")
            list(APPEND entries "spv:${ident}:${spv}")
        endif()

        if(OPENMA_ENABLE_OPENGL)
            set(gl_src "${gen_dir}/${fname}.gl.glsl")
            # glslangValidator (when available) checks the desktop GLSL at
            # build time, so OpenGL shader errors are not found only at runtime.
            set(validate_cmd)
            if(OPENMA_GLSLANG)
                set(validate_cmd COMMAND "${OPENMA_GLSLANG}" -S ${stage} "${gl_src}")
            endif()
            add_custom_command(
                OUTPUT "${gl_src}"
                COMMAND "${CMAKE_COMMAND}" -DMODE=concat "-DPRELUDE=${ARG_PRELUDE_DIR}/prelude_gl.glsl|${common}"
                        "-DDEFINE=${stage_define}" "-DINPUT=${abs}" "-DOUTPUT=${gl_src}" -P "${OPENMA_SHADER_TOOL}"
                ${validate_cmd}
                DEPENDS "${abs}" "${ARG_PRELUDE_DIR}/prelude_gl.glsl" "${common}" "${OPENMA_SHADER_TOOL}"
                COMMENT "Preparing GLSL ${fname}"
                VERBATIM)
            list(APPEND outputs "${gl_src}")
            list(APPEND entries "glsl:${ident}:${gl_src}")
        endif()
    endforeach()

    foreach(text IN LISTS ARG_TEXTS)
        get_filename_component(abs "${text}" ABSOLUTE)
        get_filename_component(ident "${text}" NAME_WE)
        list(APPEND outputs "${abs}")
        list(APPEND entries "glsl:${ident}:${abs}")
    endforeach()

    set(blob_cpp "${gen_dir}/ShaderBlobs.cpp")
    string(REPLACE ";" "|" entries_arg "${entries}")
    add_custom_command(
        OUTPUT "${blob_cpp}"
        COMMAND "${CMAKE_COMMAND}" -DMODE=embed "-DENTRIES=${entries_arg}" "-DOUTPUT=${blob_cpp}"
                -P "${OPENMA_SHADER_TOOL}"
        DEPENDS ${outputs} "${OPENMA_SHADER_TOOL}"
        COMMENT "Embedding shaders"
        VERBATIM)
    target_sources(${target} PRIVATE "${blob_cpp}")
endfunction()
