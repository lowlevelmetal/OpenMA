# Readers of the game's data formats (docs/formats/, docs/parity/fmt.md).
add_library(ma_fmt STATIC
    ChunkIO.cpp
    Scan.cpp
    IniFile.cpp
    Swizzle.cpp
    Dxt.cpp
    PicImage.cpp
    DdsImage.cpp
    TextTable.cpp
    Font.cpp
    EnginePath.cpp
    Geometry.cpp
    Mesh.cpp
    Material.cpp
    SceneFile.cpp
    MovieDesc.cpp
    RoadFile.cpp
    PathGraph.cpp
    EffectFile.cpp
    MissionTables.cpp)
target_link_libraries(ma_fmt PUBLIC OpenMA::core)
add_library(OpenMA::fmt ALIAS ma_fmt)
