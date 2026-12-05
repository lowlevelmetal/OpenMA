set(generated "${CMAKE_CURRENT_BINARY_DIR}/RegisterUnits.gen.cpp")
openma_generate_register_units(
    OUTPUT "${generated}"
    FUNCTION demo::registerUnits
    PARAMETER "std::vector<std::string>&"
    INCLUDES "Units.h"
    ROOTS "${CMAKE_CURRENT_SOURCE_DIR}")
openma_port_module(units SOURCES "${generated}")
target_include_directories(ma_units PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
