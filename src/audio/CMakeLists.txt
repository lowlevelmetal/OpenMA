# The audio module: the game's sound data (.d1Bank banks, Xbox ADPCM), the
# volume and 3D rules the game's sound code relies on, and a software mixer
# with the semantics of the Xbox DirectSound calls the game makes, played
# through SDL3. The game's own sound code (SoundMgr, ChatterBox) is ported
# later on top of Mixer.
add_library(ma_audio STATIC
    WaveFormat.cpp
    XboxAdpcm.cpp
    PcmBuffer.cpp
    D1Bank.cpp
    Volume.cpp
    Ds3d.cpp
    Wav.cpp
    Mixer.cpp
    AudioDevice.cpp)
target_link_libraries(ma_audio
    PUBLIC OpenMA::core
    PRIVATE SDL3::SDL3)
add_library(OpenMA::audio ALIAS ma_audio)
