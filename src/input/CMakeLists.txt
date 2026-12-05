# The input module: the original's input layer (the pad driver's
# translation, the channel table, the rumble mixer and the input recorder).
add_library(ma_input STATIC
    Channels.cpp
    XboxPad.cpp
    Rumble.cpp
    Recorder.cpp
    InputLayer.cpp)
target_link_libraries(ma_input PUBLIC OpenMA::core)
add_library(OpenMA::input ALIAS ma_input)
