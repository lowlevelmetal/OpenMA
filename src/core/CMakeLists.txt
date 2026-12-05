# Adapted from OpenMM2 (GPL-3.0-or-later, same author).
configure_file(Version.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/core/Version.h" @ONLY)

add_library(ma_core STATIC
    Log.cpp
    Ini.cpp
    Paths.cpp
    StringUtil.cpp
    File.cpp
    Libm.cpp
    Trace.cpp
    Crc32.cpp
    Scalar.cpp
    Vector.cpp
    Matrix.cpp
    Transform.cpp
    Geometry.cpp
    Random.cpp
    Timer.cpp
    CmdLine.cpp
    LaunchData.cpp
    GameSettings.cpp
    Pending.cpp)
target_include_directories(ma_core PUBLIC
    "${PROJECT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(ma_core PUBLIC OpenMA::options Threads::Threads)
if(WIN32)
    target_link_libraries(ma_core PUBLIC shell32 ole32)
endif()
add_library(OpenMA::core ALIAS ma_core)
