// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

#include "audio/Mixer.h"

#include <memory>
#include <string>

struct SDL_AudioStream;

namespace ma::audio {

// Plays a Mixer through the default output device (SDL3), pulled from SDL's
// audio thread, in 32-bit float at the mixer's 48 kHz.
class AudioDevice {
public:
    AudioDevice() = default;
    ~AudioDevice();
    AudioDevice(const AudioDevice&) = delete;
    AudioDevice& operator=(const AudioDevice&) = delete;

    // Opens the default playback device in `layout` (stereo or 5.1); SDL
    // converts to what the device has.
    bool open(std::shared_ptr<Mixer> mixer, OutputLayout layout = OutputLayout::Stereo,
              std::string* error = nullptr);
    void close();
    bool isOpen() const { return m_stream != nullptr; }

    // Pauses output (e.g. when the window loses focus, if configured).
    void setPaused(bool paused);
    std::string deviceName() const;
    // The SDL audio driver in use ("pulseaudio", "wasapi", "dummy", ...);
    // empty when closed. SDL_AUDIO_DRIVER=dummy keeps sound off the speakers
    // (tests and headless runs).
    std::string driverName() const;

    // The channel count the device itself reports (2 for stereo, 6 for 5.1,
    // ...), to choose the layout before open(); 0 when unknown.
    static int defaultDeviceChannels();

private:
    static void callback(void* user, SDL_AudioStream* stream, int additional, int total);

    std::shared_ptr<Mixer> m_mixer;
    SDL_AudioStream* m_stream = nullptr;
    OutputLayout m_layout = OutputLayout::Stereo;
    int m_channels = 2;
    bool m_initedSubsystem = false;
};

} // namespace ma::audio
