# The audio module: the game's sound data (.d1Bank banks, Xbox ADPCM) and
# the volume and 3D rules the game's sound code relies on. The mixer
# follows.
add_library(ma_audio STATIC
    WaveFormat.cpp
    XboxAdpcm.cpp
    PcmBuffer.cpp
    D1Bank.cpp
    Volume.cpp
    Ds3d.cpp
    Wav.cpp)
target_link_libraries(ma_audio
    PUBLIC OpenMA::core)
add_library(OpenMA::audio ALIAS ma_audio)
