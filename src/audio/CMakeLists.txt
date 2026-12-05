# The audio module: the game's sound data (.d1Bank banks, Xbox ADPCM). The
# volume and 3D rules and the mixer follow.
add_library(ma_audio STATIC
    WaveFormat.cpp
    XboxAdpcm.cpp
    PcmBuffer.cpp
    D1Bank.cpp
    Wav.cpp)
target_link_libraries(ma_audio
    PUBLIC OpenMA::core)
add_library(OpenMA::audio ALIAS ma_audio)
