#pragma once

// The WAVEBank stream (mgSound\StreamXBoxWAVEBank.cpp; vtable 0x2e9bf8,
// 0x5c bytes, constructor 0x31d60; local/re/maps/audio.md 3.5): PCM or Xbox
// ADPCM read from a bank's file (or a loose file) in four packets of about
// 150 ms through an asynchronous file reader, and submitted to a pooled
// DirectSound stream. Its state machine runs in Update on the stream thread;
// the game's thread sets requests in the flag word under the sound lock.
//
// Its fade quirk is kept: FadeTo takes a duration but always fades over
// 0.5 s.

#include "engine/sound/FileMediaObject.h"
#include "engine/sound/SoundMgr.h"
#include "engine/sound/SoundStream.h"

#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

namespace ma::engine {

class WaveBankStream final : public SoundStream {
public:
    // The flag word (+0x08).
    static constexpr std::uint32_t kOpen = 0x1;
    static constexpr std::uint32_t kPauseRequested = 0x2;
    static constexpr std::uint32_t kLooping = 0x4;
    static constexpr std::uint32_t kFadeRequested = 0x8;
    static constexpr std::uint32_t kStopRequested = 0x10;
    static constexpr std::uint32_t kPlaying = 0x20;
    static constexpr std::uint32_t kPaused = 0x40;
    static constexpr std::uint32_t kFading = 0x80;
    static constexpr std::uint32_t kStopWhenSilent = 0x100;
    static constexpr std::uint32_t kDucked = 0x200;
    static constexpr std::uint32_t kVolumeDirty = 0x400;
    static constexpr std::uint32_t kEndOfData = 0x800;
    static constexpr std::uint32_t kSubmitted = 0x1000;

    // The fade's length whatever FadeTo is asked (0x3f000000).
    static constexpr float kFadeSeconds = 0.5f;

    // MA 0x00031d60 WaveBankStream::WaveBankStream(owner)
    explicit WaveBankStream(SoundMgr* owner);
    // slot 0 MA 0x000329f0 (deleting), MA 0x00032970
    // WaveBankStream::~WaveBankStream: closed when open (under the lock).
    ~WaveBankStream() override;

    // slot 4 MA 0x00032610 WaveBankStream::Open
    bool open(std::shared_ptr<const RandomAccessFile> file, std::uint32_t offset, std::uint32_t size,
              const audio::WaveFormat* format) override;
    // slot 5 MA 0x000327a0 WaveBankStream::Close
    bool close() override;
    // slot 6 MA 0x00031e00 WaveBankStream::Play
    bool play(bool loop) override;
    // slot 7 MA 0x00031e40 WaveBankStream::Stop
    bool stop() override;
    // slot 8 MA 0x000327e0 WaveBankStream::SetMixBinVolumes
    bool setMixBinVolumes(std::int32_t frontLeft, std::int32_t frontRight, std::int32_t center,
                          std::int32_t lowFrequency, std::int32_t backLeft, std::int32_t backRight) override;
    // slot 9 MA 0x00031e90 WaveBankStream::FadeTo
    bool fadeTo(std::int32_t volume, float seconds, bool stopWhenSilent) override;
    // slot 10 MA 0x00031fb0 WaveBankStream::SetMasterVolume
    bool setMasterVolume(std::int32_t volume) override;
    // slot 11 MA 0x00031f80 WaveBankStream::GetVolume
    bool getVolume(std::int32_t* volume) override;
    // slot 12 MA 0x001946e0 (a shared setter of +0x34)
    bool setVolumeType(std::int32_t type) override;
    // slot 13 MA 0x00031b10 WaveBankStream::GetVolumeType (a shared getter)
    std::int32_t volumeType() override;
    // slot 14 MA 0x00032020 WaveBankStream::Duck
    bool duck(bool duck) override;
    // slot 15 MA 0x00032080 WaveBankStream::Pause
    bool pause(bool pause) override;
    // slot 16 MA 0x000320e0 WaveBankStream::IsPaused
    bool isPaused() override;
    // slot 17 MA 0x00032110 WaveBankStream::IsPlaying
    bool isPlaying() override;
    // slot 18 MA 0x00032830 WaveBankStream::Update
    bool update() override;

    // MA 0x00031b20 WaveBankStream::ComputePacketSize: a multiple of
    // blockAlign * 512 (0x800 at least, and for 4-byte frames) nearest below
    // 150 ms of data, one unit at least.
    static std::uint32_t computePacketSize(const audio::WaveFormat& format);

    std::uint32_t flags() const { return m_flags; }
    std::uint32_t packetSize() const { return m_packetSize; }
    std::uint32_t position() const { return m_position; }
    std::uint32_t remaining() const { return m_remaining; }
    std::int32_t currentVolume() const { return m_volume; }
    std::int32_t masterVolume() const { return m_masterVolume; }
    std::int32_t effectiveVolume() const { return m_effectiveVolume; }
    float fadeStart() const { return m_fadeStart; }
    float fadeEnd() const { return m_fadeEnd; }
    audio::VoiceHandle dsStream() const { return m_dsStream; }
    const StreamPacket& packet(int index) const { return (*m_packets)[static_cast<std::size_t>(index)]; }
    // OpenMA: the last volume sent to the DirectSound stream, in millibels.
    std::int32_t lastMillibels() const { return m_lastMillibels; }

private:
    // IDirectSoundStream_SetVolume, remembering the value.
    bool applyMillibels(std::int32_t millibels);
    // MA 0x00031b60 WaveBankStream::ResetPackets
    void resetPackets();
    // MA 0x00031bc0 WaveBankStream::FindReadyPacket
    bool findReadyPacket(std::uint32_t* index) const;
    // MA 0x00031c30 WaveBankStream::ReadPacket
    bool readPacket(std::uint32_t index);
    // MA 0x00032140 WaveBankStream::ApplyMixBinVolumes
    bool applyMixBinVolumes(std::int32_t frontLeft, std::int32_t frontRight, std::int32_t center,
                            std::int32_t lowFrequency, std::int32_t backLeft, std::int32_t backRight);
    // MA 0x00032320 WaveBankStream::UpdateFade
    void updateFade();
    // MA 0x000324a0 WaveBankStream::Cleanup
    void cleanup();
    // MA 0x00032550 WaveBankStream::SubmitPacket
    bool submitPacket(std::uint32_t index);

    audio::Mixer* mixer() const;

    // +0x08. OpenMA: atomic, as the game's thread tests it without the lock
    // while the stream thread changes it (the original's plain word).
    std::atomic<std::uint32_t> m_flags{0};
    SoundMgr* m_owner = nullptr;                     // +0x0c
    std::unique_ptr<FileMediaObject> m_file;         // +0x10
    audio::VoiceHandle m_dsStream = 0;               // +0x14
    std::array<StreamPacket, kStreamPackets>* m_packets = nullptr; // +0x18, the pool entry's
    std::vector<std::byte> m_buffer;                 // +0x1c, 4 packets (XPhysicalAlloc)
    std::uint32_t m_packetSize = 0;                  // +0x20
    std::uint32_t m_startOffset = 0;                 // +0x24
    std::uint32_t m_dataSize = 0;                    // +0x28
    std::uint32_t m_position = 0;                    // +0x2c
    std::uint32_t m_remaining = 0;                   // +0x30
    std::int32_t m_volumeType = 2;                   // +0x34
    std::uint32_t m_channels = 0;                    // +0x38
    std::int32_t m_volume = 0;                       // +0x3c
    std::int32_t m_masterVolume = 0;                 // +0x40
    std::int32_t m_effectiveVolume = 0;              // +0x44 (while fading)
    std::int32_t m_fadeTarget = 0;                   // +0x48
    float m_fadeDuration = 0.0f;                     // +0x4c
    float m_fadeEnd = 0.0f;                          // +0x50
    float m_fadeStart = 0.0f;                        // +0x54
    float m_lastUpdate = 0.0f;                       // +0x58
    std::int32_t m_lastMillibels = 0;                // OpenMA
};

} // namespace ma::engine
