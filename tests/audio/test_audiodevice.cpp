// The SDL3 output, on SDL's "dummy" audio driver only: the test opens no
// real device, so nothing reaches the speakers, and it renders silence.
#include "audio/AudioDevice.h"
#include "audio/Mixer.h"

#include <gtest/gtest.h>

#include <chrono>
#include <cstdlib>
#include <memory>
#include <thread>

using namespace ma;
using namespace ma::audio;

namespace {

void useDummyAudioDriver() {
#ifdef _WIN32
    _putenv_s("SDL_AUDIO_DRIVER", "dummy");
#else
    setenv("SDL_AUDIO_DRIVER", "dummy", 1);
#endif
}

} // namespace

TEST(AudioDevice, PullsTheMixerOnTheDummyDriver) {
    useDummyAudioDriver();
    auto mixer = std::make_shared<Mixer>();
    BufferDesc d;
    d.format = WaveFormat::pcm(1, Mixer::kSampleRate, 16);
    const VoiceHandle h = mixer->createBuffer(d);
    auto silence = std::make_shared<PcmBuffer>();
    silence->channels = 1;
    silence->sampleRate = Mixer::kSampleRate;
    silence->samples.assign(4800, 0);
    ASSERT_TRUE(mixer->setBufferData(h, silence));
    ASSERT_TRUE(mixer->play(h, kPlayLooping));

    for (const OutputLayout layout : {OutputLayout::Stereo, OutputLayout::Surround51}) {
        AudioDevice device;
        std::string error;
        if (!device.open(mixer, layout, &error))
            GTEST_SKIP() << "SDL's dummy audio driver is unavailable: " << error;
        ASSERT_EQ(device.driverName(), "dummy");
        EXPECT_TRUE(device.isOpen());
        EXPECT_FALSE(device.deviceName().empty());
        // SDL's audio thread pulls the mixer: the looping buffer moves on.
        const std::uint64_t start = mixer->position(h);
        bool moved = false;
        for (int i = 0; i < 200 && !moved; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            moved = mixer->position(h) != start;
        }
        EXPECT_TRUE(moved);
        device.setPaused(true);
        device.setPaused(false);
        device.close();
        EXPECT_FALSE(device.isOpen());
        EXPECT_TRUE(device.driverName().empty());
    }
}

// OpenMA: a device name SDL does not list opens the default output (the
// [Audio] Device of a device that has gone), and the master volume's gain is
// kept as set.
TEST(AudioDevice, AnUnknownDeviceNameOpensTheDefault) {
    useDummyAudioDriver();
    auto mixer = std::make_shared<Mixer>();
    AudioDevice device;
    EXPECT_EQ(device.gain(), 1.0f);
    std::string error;
    if (!device.open(mixer, OutputLayout::Stereo, "OpenMA test: no such device", &error))
        GTEST_SKIP() << "SDL's dummy audio driver is unavailable: " << error;
    EXPECT_TRUE(device.isOpen());
    device.setGain(0.5f);
    EXPECT_EQ(device.gain(), 0.5f);
    device.close();
    EXPECT_FALSE(device.isOpen());
}
