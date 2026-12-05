# Bink 1 movies: the container and the video and DCT audio decoders
# translated from FFmpeg (LGPL-2.1-or-later, distributed here under
# GPL-3.0-or-later; packaging/licenses/ffmpeg.txt, docs/formats/bink.md).
add_library(ma_video STATIC
    BinkAudio.cpp
    BinkFile.cpp
    BinkVideo.cpp
    FloatDct.cpp
    YuvFrame.cpp)
target_link_libraries(ma_video PUBLIC OpenMA::core)
add_library(OpenMA::video ALIAS ma_video)
