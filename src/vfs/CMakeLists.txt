# Adapted from OpenMM2 (GPL-3.0-or-later, same author).
# ma_vfs: read-only sources of the game's files (a folder of the disc's files,
# the Xbox disc image, the .mgf archives), the mount stack, and the port of
# the engine's own file layer (path normalisation, FileManager, StreamIO).
add_library(ma_vfs STATIC
    Vfs.cpp
    DirectoryFs.cpp
    XdvdfsImage.cpp
    PackedMgf.cpp
    MgfArchive.cpp
    XbeIdentity.cpp
    GameSource.cpp
    Glob.cpp
    Path.cpp
    FileManager.cpp
    StreamIO.cpp
    FileCache.cpp)
target_link_libraries(ma_vfs
    PUBLIC OpenMA::core
    PRIVATE OpenMA::miniz)
add_library(OpenMA::vfs ALIAS ma_vfs)
