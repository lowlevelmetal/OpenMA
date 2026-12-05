# Adapted from OpenMM2 (GPL-3.0-or-later, same author).
# Every tools/<name>/ with a CMakeLists.txt is a developer tool.
# Tools may register tests (rendertest's conformance check); tools/ is
# added before the top level enables testing, so enable it here too.
if(OPENMA_BUILD_TESTS)
    enable_testing()
endif()
file(GLOB tool_dirs LIST_DIRECTORIES true CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*")
foreach(dir IN LISTS tool_dirs)
    if(IS_DIRECTORY "${dir}" AND EXISTS "${dir}/CMakeLists.txt")
        add_subdirectory("${dir}")
    endif()
endforeach()
