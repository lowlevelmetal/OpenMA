#include "engine/sound/WMAStream.h"

#include "audio/Volume.h"
#include "core/X87.h"
#include "engine/sound/SoundMgr.h"

#include <chrono>

namespace ma::engine {

namespace {

// GetTickCount (XAPI): milliseconds since start, wrapping at 2^32. OpenMA
// counts from the first call on the steady clock.
std::uint32_t tickCount() {
    using Clock = std::chrono::steady_clock;
    static const Clock::time_point start = Clock::now();
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count();
    return static_cast<std::uint32_t>(ms);
}

// The tick count as an unsigned value (FILD, plus 2^32 when the sign bit is
// set) times 0.001f, kept on the x87 stack.
X87 tickSeconds() {
    return static_cast<X87>(tickCount()) * static_cast<X87>(0.001f);
}

} // namespace

std::unique_ptr<WmaDecoder> createWmaDecoder(const std::shared_ptr<const RandomAccessFile>&, audio::WaveFormat*) {
    return nullptr;
}

// MA 0x00031120 WMAStream::WMAStream
WMAStream::WMAStream(SoundMgr* owner) : m_owner(owner) {
    for (auto& status : m_status)
        status = std::make_shared<audio::PacketStatus>(0u);
    m_masterVolume = owner->masterVolume(SoundMgr::kVolumeMusic);
    m_volume = 0xffff;
    m_volumeType = SoundMgr::kVolumeMusic;
}

// MA 0x00031880 WMAStream::~WMAStream
WMAStream::~WMAStream() {
    close();
}

audio::Mixer* WMAStream::mixer() const {
    return m_owner->directSound();
}

// MA 0x00031000 WMAStream::IsAsfFile: the 16 bytes at the file's position
// (the start: CreateStream opened it just before), the position put back.
bool WMAStream::isAsfFile(const RandomAccessFile* file) {
    if (!file)
        return false;
    static constexpr std::array<std::uint8_t, 16> kAsfHeader = {
        0x30, 0x26, 0xb2, 0x75, 0x8e, 0x66, 0xcf, 0x11, 0xa6, 0xd9, 0x00, 0xaa, 0x00, 0x62, 0xce, 0x6c};
    std::array<std::byte, 16> bytes{};
    if (file->readAt(0, bytes) != bytes.size())
        return false;
    for (std::size_t i = 0; i < bytes.size(); ++i)
        if (bytes[i] != std::byte{kAsfHeader[i]})
            return false;
    return true;
}

// MA 0x000310d0 WMAStream::Cleanup
void WMAStream::cleanup() {
    m_decoder.reset();
    if (m_dsStream != 0) {
        if (audio::Mixer* ds = mixer())
            ds->release(m_dsStream);
    }
    if (!m_buffer.empty())
        std::vector<std::byte>().swap(m_buffer); // XPhysicalFree
    m_file.reset(); // CloseHandle
    m_dsStream = 0;
    m_flags = 0;
}

// MA 0x000311a0 WMAStream::Open
bool WMAStream::open(std::shared_ptr<const RandomAccessFile> file, std::uint32_t, std::uint32_t,
                     const audio::WaveFormat*) {
    if ((m_flags & kOpen) != 0)
        return false;
    if (!isAsfFile(file.get()))
        return false;
    m_file = std::move(file);
    m_buffer.assign(static_cast<std::size_t>(kPacketBytes) * kPackets, std::byte{0}); // XPhysicalAlloc(0x10000)
    m_flags = kOpen;
    return true;
}

// MA 0x00031200 WMAStream::Close: the DirectSound stream flushed and waited
// for, the holder told, out of the manager's list, cleaned up.
bool WMAStream::close() {
    if ((m_flags & kOpen) == 0)
        return false;
    // OpenMA: only with a DirectSound stream (the original calls through the
    // null pointer when Update never made one).
    audio::Mixer* ds = mixer();
    if (ds && m_dsStream != 0) {
        ds->flush(m_dsStream);
        // The original waits while the stream plays or is paused; the mixer
        // keeps a paused stream paused after a flush, so the port waits only
        // while it plays (inferred: the XDK's flush ends the pause).
        while ((ds->getStatus(m_dsStream) & audio::kStreamStatusPlaying) != 0) {
        }
    }
    notifyObservers(0);
    m_owner->unregisterStream(this);
    cleanup();
    return true;
}

// MA 0x00030fb0 (slot 6): the play is a request Update carries out.
bool WMAStream::play(bool loop) {
    if ((m_flags & kOpen) == 0)
        return false;
    if (loop)
        m_flags |= kLooping;
    m_flags |= kPlayRequested;
    return true;
}

// MA 0x00031260 (slot 7)
bool WMAStream::stop() {
    if ((m_flags & kOpen) == 0 || (m_flags & kPlaying) == 0)
        return false;
    m_flags |= kStopRequested;
    return true;
}

// MA 0x000319c0 WMAStream::SetMixBinVolumes
bool WMAStream::setMixBinVolumes(std::int32_t frontLeft, std::int32_t frontRight, std::int32_t center,
                                 std::int32_t lowFrequency, std::int32_t backLeft, std::int32_t backRight) {
    if ((m_flags & kOpen) == 0)
        return false;
    m_owner->lock();
    const bool ok = applyMixBinVolumes(frontLeft, frontRight, center, lowFrequency, backLeft, backRight);
    m_owner->unlock();
    return ok;
}

// MA 0x00031280 (slot 9)
bool WMAStream::fadeTo(std::int32_t volume, float seconds, bool stopWhenSilent) {
    if ((m_flags & kOpen) == 0)
        return false;
    m_fadeTarget = volume;
    m_fadeDuration = seconds;
    m_flags |= kFadeRequested;
    if (stopWhenSilent)
        m_flags |= kStopWhenSilent;
    return true;
}

// MA 0x000312d0 (slot 10)
bool WMAStream::setMasterVolume(std::int32_t volume) {
    if ((m_flags & kOpen) == 0)
        return false;
    m_masterVolume = volume;
    if ((m_flags & kFading) == 0) {
        m_fadeTarget = m_volume;
        m_fadeDuration = 0.0f;
        m_flags |= kFadeRequested;
    }
    return true;
}

// MA 0x00031310 (slot 11)
bool WMAStream::getVolume(std::int32_t* volume) {
    if ((m_flags & kOpen) == 0)
        return false;
    *volume = m_volume;
    return true;
}

// MA 0x00030fe0 (slot 12)
bool WMAStream::setVolumeType(std::int32_t type) {
    m_volumeType = type;
    return true;
}

// MA 0x00030ff0 (slot 13, an /OPT:ICF getter of +0x70)
std::int32_t WMAStream::volumeType() {
    return m_volumeType;
}

// MA 0x00031330 (slot 14)
bool WMAStream::duck(bool duck) {
    if ((m_flags & kOpen) == 0)
        return false;
    if (!duck)
        m_flags &= ~kDucked;
    else
        m_flags |= kDucked | kVolumeDirty;
    return true;
}

// MA 0x00031370 (slot 15)
bool WMAStream::pause(bool pause) {
    if ((m_flags & kOpen) == 0 || (m_flags & kPlaying) == 0)
        return false;
    if (!pause)
        m_flags &= ~kPauseRequested;
    else
        m_flags |= kPauseRequested;
    return true;
}

// MA 0x000313b0 (slot 16): the pause request.
bool WMAStream::isPaused() {
    if ((m_flags & kOpen) == 0)
        return false;
    return (m_flags & kPauseRequested) != 0;
}

// MA 0x000313d0 (slot 17)
bool WMAStream::isPlaying() {
    if ((m_flags & kOpen) == 0)
        return false;
    return (m_flags & kPlaying) != 0;
}

// MA 0x000313f0 WMAStream::ApplyMixBinVolumes (as the WAVEBank stream's)
bool WMAStream::applyMixBinVolumes(std::int32_t frontLeft, std::int32_t frontRight, std::int32_t center,
                                   std::int32_t lowFrequency, std::int32_t backLeft, std::int32_t backRight) {
    using audio::volumeToMillibels;
    namespace bin = audio::mixbin;
    std::vector<audio::MixBinVolume> bins;
    switch (m_channels) {
    case 1:
        bins = {{bin::kFrontLeft, volumeToMillibels(frontLeft)},
                {bin::kFrontRight, volumeToMillibels(frontRight)},
                {bin::kFrontCenter, volumeToMillibels(center)},
                {bin::kBackLeft, volumeToMillibels(backLeft)},
                {bin::kBackRight, volumeToMillibels(backRight)}};
        break;
    case 2:
    case 4:
        bins = {{bin::kFrontLeft, volumeToMillibels(frontLeft)},
                {bin::kFrontRight, volumeToMillibels(frontRight)},
                {bin::kBackLeft, volumeToMillibels(backLeft)},
                {bin::kBackRight, volumeToMillibels(backRight)}};
        break;
    case 6:
        bins = {{bin::kFrontLeft, volumeToMillibels(frontLeft)},
                {bin::kFrontRight, volumeToMillibels(frontRight)},
                {bin::kFrontCenter, volumeToMillibels(center)},
                {bin::kLowFrequency, volumeToMillibels(lowFrequency)},
                {bin::kBackLeft, volumeToMillibels(backLeft)},
                {bin::kBackRight, volumeToMillibels(backRight)}};
        break;
    default:
        return false;
    }
    audio::Mixer* ds = mixer();
    return ds && ds->setMixBins(m_dsStream, bins) && ds->setMixBinVolumes(m_dsStream, bins);
}

// MA 0x000315d0 WMAStream::UpdateFade: a fade over its own duration on the
// tick count: rate = (target - volume) / duration, base = volume - rate * t,
// then volume = t * rate + base until the end.
void WMAStream::updateFade() {
    audio::Mixer* ds = mixer();
    const auto setVolume = [&](std::int32_t v) {
        if (ds)
            ds->setVolume(m_dsStream, audio::volumeToMillibels(v));
    };
    if ((m_flags & kFadeRequested) != 0) {
        if (!(static_cast<X87>(m_fadeDuration) > 0.0)) {
            setVolume(m_fadeTarget);
            m_volume = m_fadeTarget;
        } else {
            const X87 now = tickSeconds();
            m_flags |= kFading;
            const X87 rate =
                (static_cast<X87>(m_fadeTarget) - static_cast<X87>(m_volume)) / static_cast<X87>(m_fadeDuration);
            m_fadeRate = static_cast<float>(rate);
            m_fadeBase = static_cast<float>(static_cast<X87>(m_volume) - rate * now);
            m_fadeEnd = static_cast<float>(now + static_cast<X87>(m_fadeDuration));
        }
        m_flags &= ~kFadeRequested;
    }
    if ((m_flags & kFading) != 0 && (m_flags & kPlaying) != 0 && (m_flags & kPauseRequested) == 0) {
        const X87 now = tickSeconds();
        std::int32_t v;
        if (!(now >= static_cast<X87>(m_fadeEnd))) {
            v = ftol32(now * static_cast<X87>(m_fadeRate) + static_cast<X87>(m_fadeBase));
        } else {
            v = m_fadeTarget;
            if ((m_flags & kStopWhenSilent) != 0 && v == 0)
                m_flags |= kStopRequested;
            m_flags &= ~(kFading | kStopWhenSilent);
        }
        setVolume(v);
        m_volume = v;
    }
    if ((m_flags & kVolumeDirty) != 0) {
        std::int32_t v = m_volume;
        if ((m_flags & kDucked) != 0)
            v >>= 1;
        else
            m_flags &= ~kVolumeDirty;
        setVolume(v);
    }
}

// MA 0x00031750 WMAStream::DecodePacket: up to 8 KiB decoded into the packet;
// at the end of the file a looping stream starts again (Flush) and fills the
// rest. As read in the executable, a packet filled in one go, or the end of a
// stream that does not loop, requests the stop.
bool WMAStream::decodePacket(std::uint32_t index) {
    std::span<std::byte> out = std::span<std::byte>(m_buffer).subspan(static_cast<std::size_t>(index) * kPacketBytes,
                                                                     kPacketBytes);
    std::uint32_t total = 0;
    do {
        std::uint32_t completed = 0;
        if (m_decoder->process(out, &completed) < 0)
            return false;
        total += completed;
        if (completed >= out.size() || (m_flags & kLooping) == 0) {
            m_flags |= kStopRequested;
            return true;
        }
        out = out.subspan(completed);
        if (m_decoder->flush() < 0)
            return false;
    } while (total < kPacketBytes);
    return true;
}

// MA 0x00031810 WMAStream::SubmitPacket
bool WMAStream::submitPacket(std::uint32_t index) {
    audio::Mixer* ds = mixer();
    const auto packet = std::span<const std::byte>(m_buffer).subspan(static_cast<std::size_t>(index) * kPacketBytes,
                                                                     kPacketBytes);
    return ds && ds->process(m_dsStream, packet, m_status[index]);
}

// MA 0x000318e0 WMAStream::LazyCreate: the decoder, the DirectSound stream (8
// packets, the decoder's format), the media information and the mix bins;
// on success the flags become exactly kOpen (the decoder-made bit is never
// set, so it runs again on the next update).
bool WMAStream::lazyCreate() {
    if ((m_flags & kDecoderMade) != 0)
        return true;
    m_decoder = createWmaDecoder(m_file, &m_format);
    if (!m_decoder)
        return false;
    m_channels = m_format.channels;
    audio::Mixer* ds = mixer();
    if (!ds)
        return false;
    audio::StreamDesc desc;
    desc.maxAttachedPackets = kPackets;
    desc.format = m_format;
    m_dsStream = ds->createStream(desc);
    if (m_dsStream == 0)
        return false;
    if (m_decoder->getInfo(&m_info) < 0)
        return false;
    if (!applyMixBinVolumes(0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff)) {
        cleanup();
        return false;
    }
    for (auto& status : m_status)
        status->store(0);
    m_flags = kOpen;
    return true;
}

// MA 0x00031a10 WMAStream::Update
bool WMAStream::update() {
    if ((m_flags & kOpen) == 0)
        return false;
    if (!lazyCreate())
        return false;
    updateFade();
    if ((m_flags & kPlayRequested) != 0) {
        m_flags &= ~kPlayRequested;
        m_flags |= kPlaying;
    }
    audio::Mixer* ds = mixer();
    if ((m_flags & kPauseRequested) != 0) {
        if ((m_flags & kPaused) == 0) {
            if (ds)
                ds->pause(m_dsStream, audio::kPausePause);
            m_flags |= kPaused;
        }
    } else if ((m_flags & kPaused) != 0) {
        if (ds)
            ds->pause(m_dsStream, audio::kPauseResume);
        m_flags &= ~kPaused;
    }
    if ((m_flags & kPlaying) != 0) {
        while (true) {
            std::uint32_t index = 0;
            while (index < kPackets && m_status[index]->load() == audio::kPacketPending)
                ++index;
            if (index >= kPackets)
                break;
            if (!decodePacket(index) || !submitPacket(index))
                return false;
        }
    }
    if ((m_flags & kStopRequested) != 0) {
        m_flags = kOpen;
        m_unknown6c = 0;
    }
    return true;
}

} // namespace ma::engine
