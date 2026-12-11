# Adapted from OpenMM2 (GPL-3.0-or-later, same author).
# One test executable per module (tests/<module>/**/test_*.cpp) so a module can
# be tested in isolation. The files are found by globbing, subdirectories
# included: a unit of the port adds its tests under
# tests/<module>/<subsystem>/. Tests needing retail game data read its
# location from OPENMA_GAME_DATA (the disc image, or a folder holding the
# disc's files) and skip when it is unset (MA_REQUIRE_GAME_DATA in
# TestData.h). CI never has game data.
include(GoogleTest)

foreach(module IN LISTS OPENMA_MODULES)
    set(dir "${CMAKE_CURRENT_SOURCE_DIR}/${module}")
    if(NOT IS_DIRECTORY "${dir}" OR NOT TARGET ma_${module})
        continue()
    endif()
    file(GLOB_RECURSE sources CONFIGURE_DEPENDS "${dir}/test_*.cpp")
    list(SORT sources)
    if(NOT sources)
        continue()
    endif()
    add_executable(test_${module} ${sources} "${CMAKE_CURRENT_SOURCE_DIR}/TestData.cpp")
    target_include_directories(test_${module} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    # TestData mounts the retail data with the vfs module.
    target_link_libraries(test_${module} PRIVATE ma_${module} OpenMA::vfs GTest::gtest_main)
    if(module STREQUAL "vfs")
        # vfs/test_mgf compresses its synthetic archives' blocks.
        target_link_libraries(test_vfs PRIVATE OpenMA::miniz)
    endif()
    if(module STREQUAL "core")
        # core/test_libm reads the sources: the ported game code calls no C
        # runtime transcendental function.
        target_compile_definitions(test_core PRIVATE OPENMA_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
    endif()
    if(module STREQUAL "app")
        # app/test_settings_access reads the sources: no key or gamepad button opens a settings overlay.
        target_compile_definitions(test_app PRIVATE OPENMA_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
    endif()
    gtest_discover_tests(test_${module} DISCOVERY_MODE PRE_TEST)
endforeach()

# The registration of the port's units (cmake/PortModules.cmake): a new
# <UnitId>.regunit file is picked up by the next build, no list edited. The
# script configures and builds a small project twice, adding a unit between.
add_test(NAME cmake.RegunitGlob
    COMMAND "${CMAKE_COMMAND}"
        "-DOPENMA_SOURCE_DIR=${PROJECT_SOURCE_DIR}"
        "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/regunit_glob"
        "-DGENERATOR=${CMAKE_GENERATOR}"
        "-DMAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}"
        "-DCXX_COMPILER=${CMAKE_CXX_COMPILER}"
        "-DCONFIG=$<CONFIG>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/RegunitGlobTest.cmake")
