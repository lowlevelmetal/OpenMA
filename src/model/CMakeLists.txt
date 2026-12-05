# The Granny 2 (.gr2) reader and animation sampler that replace the RAD Granny
# runtime linked into the original (0x71990-0x7ab6f). See docs/formats/granny.md
# and docs/parity/model.md.
add_library(ma_model STATIC
    Gr2File.cpp
    FileInfo.cpp
    Transform.cpp
    BasisConversion.cpp
    Curve.cpp
    LocalPose.cpp
    Control.cpp
    ModelInstance.cpp)
target_link_libraries(ma_model PUBLIC OpenMA::core)
add_library(OpenMA::model ALIAS ma_model)
