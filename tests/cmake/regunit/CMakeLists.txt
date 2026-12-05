# A small project built by RegunitGlobTest.cmake: units registered through
# .regunit files, as the port's modules are (cmake/PortModules.cmake).
cmake_minimum_required(VERSION 3.25...4.0)
project(RegunitGlob LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include("${OPENMA_SOURCE_DIR}/cmake/PortModules.cmake")

add_subdirectory(units)
add_executable(regunit_glob main.cpp)
target_link_libraries(regunit_glob PRIVATE OpenMA::units)
target_compile_definitions(regunit_glob PRIVATE "RESULT_FILE=\"${CMAKE_BINARY_DIR}/units.txt\"")
# Every build runs it, writing the units it registered.
add_custom_target(run_regunit_glob ALL COMMAND regunit_glob VERBATIM)
add_dependencies(run_regunit_glob regunit_glob)
