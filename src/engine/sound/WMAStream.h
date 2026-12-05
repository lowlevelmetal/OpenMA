#pragma once

// The WMA stream (vtable 0x2e9b48, 0x94 bytes, constructor 0x31120;
// local/re/maps/audio.md 3.5): a loose WMA (ASF) file decoded by the XDK's
// WMA decoder into eight 8 KiB packets and submitted to a DirectSound stream
// of its own. SoundMgr::CreateStream tries it only for a loose file the
// WAVEBank stream refuses, which the retail data never has.
//
// The state machine is ported as the executable has it, quirks included:
// the decoder-made bit (the flag word's sign) is never set, so every Update
// makes the decoder again, and a packet decoded in full requests the stop.
// OpenMA has no WMA decoder (the XDK's WMADEC is a replaced library), so
// making one fails and Update does nothing.

#include "engine/sound/SoundStream.h"

#include "audio/Mixer.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace ma::engine {

// The decoder media object WmaCreateDecoder makes (WMADEC 0x002b0f29), as
// the stream uses it.
class WmaDecoder {
public:
    virtual ~WmaDecoder() = default;
    // slot 4 (+0x10): Process(NULL, output packet), the bytes written.
    virtual std::int32_t process(std::span<std::byte> out, std::uint32_t* completed) = 0;
    // slot 6 (+0x18): Flush (back to the start of the file).
    virtual std::int32_t flush() = 0;
    // slot 10 (+0x28): the media information the stream keeps at +0x30.
    virtual std::int32_t getInfo(std::array<std::uint32_t, 5>* info) = 0;
};

// WMADEC 0x002b0f29 WmaCreateDecoder(NULL, file, FALSE, 0x10000 lookahead, 8
// packets, 3, &format, &decoder). OpenMA: none, always null.
std::unique_ptr<WmaDecoder> createWmaDecoder(const std::shared_ptr<const RandomAccessFile>& file,
                                             audio::WaveFormat* format);

class WMAStream final : public SoundStream {
public:
    // The flag word (+0x08).
    static constexpr std::uint32_t kOpen = 0x1;
    static constexpr std::uint32_t kPlaying = 0x2;
    static constexpr std::uint32_t kPauseRequested = 0x4;
    static constexpr std::uint32_t kLooping = 0x8;
    static constexpr std::uint32_t kFadeRequested = 0x10;
    static constexpr std::uint32_t kStopRequested = 0x20;
    static constexpr std::uint32_t kPlayRequested = 0x40;
    static constexpr std::uint32_t kPaused = 0x80;
    static constexpr std::uint32_t kFading = 0x100;
    static constexpr std::uint32_t kStopWhenSilent = 0x200;
    static constexpr std::uint32_t kDucked = 0x400;
    static constexpr std::uint32_t kVolumeDirty = 0x800;
    static constexpr std::uint32_t kDecoderMade = 0x80000000; // tested, never set
    static constexpr std::uint32_t kPacketBytes = 0x2000;
    static constexpr std::uint32_t kPackets = 8;

    // MA 0x00031120 WMAStream::WMAStream(owner)
    explicit WMAStream(SoundMgr* owner);
    // slot 0 MA 0x00031af0 (deleting), MA 0x00031880 WMAStream::~WMAStream:
    // Close.
    ~WMAStream() override;

    // slot 4 MA 0x000311a0 WMAStream::Open: an ASF file only.
    bool open(std::shared_ptr<const RandomAccessFile> file, std::uint32_t offset, std::uint32_t size,
              const audio::WaveFormat* format) override;
    // slot 5 MA 0x00031200 WMAStream::Close
    bool close() override;
    // slot 6 MA 0x00030fb0
    bool play(bool loop) override;
    // slot 7 MA 0x00031260
    bool stop() override;
    // slot 8 MA 0x000319c0 WMAStream::SetMixBinVolumes
    bool setMixBinVolumes(std::int32_t frontLeft, std::int32_t frontRight, std::int32_t center,
                          std::int32_t lowFrequency, std::int32_t backLeft, std::int32_t backRight) override;
    // slot 9 MA 0x00031280: unlike the WAVEBank stream, the duration counts.
    bool fadeTo(std::int32_t volume, float seconds, bool stopWhenSilent) override;
    // slot 10 MA 0x000312d0: keeps the master volume (which the stream's
    // volume never uses) and, unless fading, re-applies the current volume.
    bool setMasterVolume(std::int32_t volume) override;
    // slot 11 MA 0x00031310
    bool getVolume(std::int32_t* volume) override;
    // slot 12 MA 0x00030fe0, slot 13 MA 0x00030ff0 (a shared getter of +0x70)
    bool setVolumeType(std::int32_t type) override;
    std::int32_t volumeType() override;
    // slot 14 MA 0x00031330
    bool duck(bool duck) override;
    // slot 15 MA 0x00031370
    bool pause(bool pause) override;
    // slot 16 MA 0x000313b0 (the pause request), slot 17 MA 0x000313d0
    bool isPaused() override;
    bool isPlaying() override;
    // slot 18 MA 0x00031a10 WMAStream::Update
    bool update() override;

    // MA 0x00031000 WMAStream::IsAsfFile: the file starts with the ASF header
    // object's GUID 75B22630-668E-11CF-A6D9-00AA0062CE6C.
    static bool isAsfFile(const RandomAccessFile* file);

    std::uint32_t flags() const { return m_flags; }

private:
    // MA 0x000310d0 WMAStream::Cleanup
    void cleanup();
    // MA 0x000313f0 WMAStream::ApplyMixBinVolumes
    bool applyMixBinVolumes(std::int32_t frontLeft, std::int32_t frontRight, std::int32_t center,
                            std::int32_t lowFrequency, std::int32_t backLeft, std::int32_t backRight);
    // MA 0x000315d0 WMAStream::UpdateFade (on GetTickCount)
    void updateFade();
    // MA 0x00031750 WMAStream::DecodePacket
    bool decodePacket(std::uint32_t index);
    // MA 0x00031810 WMAStream::SubmitPacket
    bool submitPacket(std::uint32_t index);
    // MA 0x000318e0 WMAStream::LazyCreate
    bool lazyCreate();

    audio::Mixer* mixer() const;

    std::atomic<std::uint32_t> m_flags{0};                // +0x08 (atomic: see WaveBankStream)
    SoundMgr* m_owner = nullptr;                          // +0x0c
    std::shared_ptr<const RandomAccessFile> m_file;       // +0x10 (the file handle)
    std::unique_ptr<WmaDecoder> m_decoder;                // +0x14
    audio::VoiceHandle m_dsStream = 0;                    // +0x18
    audio::WaveFormat m_format;                           // +0x1c, the decoder's output
    std::array<std::uint32_t, 5> m_info{};                // +0x30
    std::array<std::shared_ptr<audio::PacketStatus>, kPackets> m_status; // +0x44
    std::vector<std::byte> m_buffer;                      // +0x64, 8 packets (XPhysicalAlloc)
    std::uint32_t m_unknown6c = 0;                        // +0x6c, cleared when it stops
    std::int32_t m_volumeType = 2;                        // +0x70
    std::int32_t m_masterVolume = 0;                      // +0x74
    std::uint32_t m_channels = 0;                         // +0x78
    std::int32_t m_volume = 0xffff;                       // +0x7c
    std::int32_t m_fadeTarget = 0;                        // +0x80
    float m_fadeDuration = 0.0f;                          // +0x84
    float m_fadeEnd = 0.0f;                               // +0x88
    float m_fadeRate = 0.0f;                              // +0x8c
    float m_fadeBase = 0.0f;                              // +0x90
};

} // namespace ma::engine
