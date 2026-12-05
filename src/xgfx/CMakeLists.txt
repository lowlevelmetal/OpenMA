# xgfx: the Direct3D 8 (Xbox) shaped layer over render/ (see Device.h).
add_library(ma_xgfx STATIC
    Xbe.cpp
    EmbeddedShaders.cpp
    VertexProgram.cpp
    VertexDeclaration.cpp
    Combiners.cpp
    FixedFunction.cpp
    ShaderGen.cpp
    StateMapping.cpp
    Swizzle.cpp
    Resources.cpp
    Device.cpp)
target_link_libraries(ma_xgfx PUBLIC OpenMA::render OpenMA::core)
add_library(OpenMA::xgfx ALIAS ma_xgfx)
