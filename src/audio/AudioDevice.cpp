// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "audio/AudioDevice.h"

#include "core/Log.h"

#include <SDL3/SDL.h>

#include <utility>
#include <vector>

namespace ma::audio {

AudioDevice::~AudioDevice() {
    close();
}

bool AudioDevice::open(std::shared_ptr<Mixer> mixer, OutputLayout layout, std::string* error) {
    return open(std::move(mixer), layout, std::string(), error);
}

bool AudioDevice::open(std::shared_ptr<Mixer> mixer, OutputLayout layout, const std::string& outputName,
                       std::string* error) {
    close();
    if (!mixer) {
        if (error)
            *error = "no mixer";
        return false;
    }
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        if (error)
            *error = SDL_GetError();
        return false;
    }
    m_initedSubsystem = true;
    m_mixer = std::move(mixer);
    m_layout = layout;
    m_channels = outputChannels(layout);
    // SDL3's 5.1 order is FL FR FC LFE BL BR, the mixer's.
    const SDL_AudioSpec spec{SDL_AUDIO_F32, m_channels, Mixer::kSampleRate};
    SDL_AudioDeviceID device = SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;
    if (!outputName.empty()) {
        int count = 0;
        SDL_AudioDeviceID* ids = SDL_GetAudioPlaybackDevices(&count);
        for (int i = 0; ids && i < count; ++i) {
            const char* name = SDL_GetAudioDeviceName(ids[i]);
            if (name && outputName == name) {
                device = ids[i];
                break;
            }
        }
        SDL_free(ids);
        if (device == SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK)
            log::warn("audio: no output device '{}', using the default", outputName);
    }
    m_stream = SDL_OpenAudioDeviceStream(device, &spec, &AudioDevice::callback, this);
    if (!m_stream) {
        if (error)
            *error = SDL_GetError();
        close();
        return false;
    }
    SDL_ResumeAudioStreamDevice(m_stream);
    log::info("audio: output '{}', {} channels at {} Hz", deviceName(), m_channels, Mixer::kSampleRate);
    return true;
}

void AudioDevice::close() {
    if (m_stream) {
        SDL_DestroyAudioStream(m_stream);
        m_stream = nullptr;
    }
    if (m_initedSubsystem) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        m_initedSubsystem = false;
    }
    m_mixer.reset();
}

void AudioDevice::setPaused(bool paused) {
    if (!m_stream)
        return;
    if (paused)
        SDL_PauseAudioStreamDevice(m_stream);
    else
        SDL_ResumeAudioStreamDevice(m_stream);
}

std::string AudioDevice::deviceName() const {
    if (!m_stream)
        return {};
    const char* name = SDL_GetAudioDeviceName(SDL_GetAudioStreamDevice(m_stream));
    return name ? name : "default";
}

std::string AudioDevice::driverName() const {
    if (!m_stream)
        return {};
    const char* name = SDL_GetCurrentAudioDriver();
    return name ? name : std::string();
}

int AudioDevice::defaultDeviceChannels() {
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
        return 0;
    SDL_AudioSpec spec{};
    int channels = 0;
    if (SDL_GetAudioDeviceFormat(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr))
        channels = spec.channels;
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    return channels;
}

void AudioDevice::callback(void* user, SDL_AudioStream* stream, int additional, int /*total*/) {
    auto* self = static_cast<AudioDevice*>(user);
    if (additional <= 0 || !self->m_mixer)
        return;
    const int frameBytes = static_cast<int>(sizeof(float)) * self->m_channels;
    const int frames = additional / frameBytes;
    if (frames <= 0)
        return;
    // Audio thread: reuse a thread-local scratch buffer to avoid allocations.
    thread_local std::vector<float> buffer;
    buffer.resize(static_cast<std::size_t>(frames) * self->m_channels);
    self->m_mixer->mix(buffer.data(), frames, self->m_layout);
    if (const float gain = self->gain(); gain != 1.0f)
        for (float& v : buffer)
            v *= gain;
    SDL_PutAudioStreamData(stream, buffer.data(), frames * frameBytes);
}

} // namespace ma::audio
