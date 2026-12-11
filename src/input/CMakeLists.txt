# The input module: the original's input layer (the pad driver's
# translation, the channel table, the rumble mixer and the input recorder)
# and OpenMA's virtual Xbox controllers fed by the keyboard, the mouse and
# SDL gamepads, with their bindings, the pointer lock and direct mouse aim
# (the options rows that edit them are the ui module's).
add_library(ma_input STATIC
    Channels.cpp
    XboxPad.cpp
    Rumble.cpp
    Recorder.cpp
    InputLayer.cpp
    MouseAim.cpp
    PointerLock.cpp
    Bindings.cpp
    VirtualPad.cpp
    Pads.cpp)
target_link_libraries(ma_input PUBLIC OpenMA::core OpenMA::platform)
add_library(OpenMA::input ALIAS ma_input)
