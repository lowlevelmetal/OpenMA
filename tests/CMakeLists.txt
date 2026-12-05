# Adapted from OpenMM2 (GPL-3.0-or-later, same author).
# One test executable per module (tests/<module>/test_*.cpp) so a module can be
# tested in isolation. Tests needing retail game data read its location from
# OPENMA_GAME_DATA (the disc image, or a folder holding the disc's files) and
# skip when it is unset (MA_REQUIRE_GAME_DATA in TestData.h). CI never has
# game data.
include(GoogleTest)

foreach(module IN LISTS OPENMA_MODULES)
    set(dir "${CMAKE_CURRENT_SOURCE_DIR}/${module}")
    if(NOT IS_DIRECTORY "${dir}" OR NOT TARGET ma_${module})
        continue()
    endif()
    file(GLOB sources CONFIGURE_DEPENDS "${dir}/test_*.cpp")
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
    if(module STREQUAL "model")
        # model's retail tests inflate the disc's packed .mgf archives
        # themselves until the vfs module mounts the game data for tests
        # (TODO(vfs) in TestData.h).
        target_link_libraries(test_model PRIVATE OpenMA::miniz)
    endif()
    gtest_discover_tests(test_${module} DISCOVERY_MODE PRE_TEST)
endforeach()
