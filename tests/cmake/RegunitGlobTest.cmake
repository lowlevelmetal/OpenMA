# Proves that a unit's new .regunit file and sources are picked up by the next
# build without editing any list (local/re/port/PLAN.md 4.9): configures and
# builds the project in regunit/ (units registered through .regunit files, as
# cmake/PortModules.cmake does for the port's modules), then adds units and
# builds again, without configuring.
#
#   cmake -DOPENMA_SOURCE_DIR=<repo> -DWORK_DIR=<scratch dir> -DGENERATOR=<generator>
#         [-DMAKE_PROGRAM=<path>] [-DCXX_COMPILER=<path>] [-DCONFIG=<config>] -P RegunitGlobTest.cmake
foreach(var OPENMA_SOURCE_DIR WORK_DIR GENERATOR)
    if(NOT DEFINED ${var})
        message(FATAL_ERROR "${var} is not set")
    endif()
endforeach()

file(REMOVE_RECURSE "${WORK_DIR}")
file(COPY "${OPENMA_SOURCE_DIR}/tests/cmake/regunit/" DESTINATION "${WORK_DIR}/src")

set(args -S "${WORK_DIR}/src" -B "${WORK_DIR}/build" -G "${GENERATOR}" "-DOPENMA_SOURCE_DIR=${OPENMA_SOURCE_DIR}")
if(MAKE_PROGRAM)
    list(APPEND args "-DCMAKE_MAKE_PROGRAM=${MAKE_PROGRAM}")
endif()
if(CXX_COMPILER)
    list(APPEND args "-DCMAKE_CXX_COMPILER=${CXX_COMPILER}")
endif()
if(CONFIG)
    list(APPEND args "-DCMAKE_BUILD_TYPE=${CONFIG}")
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" ${args} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE out)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "configuring the test project failed:\n${out}")
endif()

function(expect_units expected)
    set(build --build "${WORK_DIR}/build")
    if(CONFIG)
        list(APPEND build --config "${CONFIG}")
    endif()
    execute_process(COMMAND "${CMAKE_COMMAND}" ${build} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE out)
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "building the test project failed:\n${out}")
    endif()
    file(READ "${WORK_DIR}/build/units.txt" got)
    if(NOT got STREQUAL expected)
        message(FATAL_ERROR "registered units:\n${got}expected:\n${expected}")
    endif()
endfunction()

function(add_unit dir unit)
    string(TOLOWER "${unit}" lower)
    file(WRITE "${WORK_DIR}/src/units/${dir}/${unit}.cpp"
"#include <string>
#include <vector>

namespace demo::${lower} {

void register${unit}(std::vector<std::string>& registry) {
    registry.push_back(\"${unit}\");
}

} // namespace demo::${lower}
")
    file(WRITE "${WORK_DIR}/src/units/${dir}/${unit}.regunit" "demo::${lower}::register${unit}\n")
endfunction()

expect_units("A01\n")
# A new unit in a directory of its own: the next build finds it.
add_unit(b02 B02)
expect_units("A01\nB02\n")
# The units are called in the order of their ids, wherever their files are.
add_unit(b02/deeper A00)
expect_units("A00\nA01\nB02\n")
# A unit removed goes too.
file(REMOVE_RECURSE "${WORK_DIR}/src/units/b02/deeper")
expect_units("A01\nB02\n")

file(REMOVE_RECURSE "${WORK_DIR}")
