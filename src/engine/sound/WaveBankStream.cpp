#include "engine/sound/WaveBankStream.h"

#include "audio/Volume.h"
#include "core/X87.h"
#include "engine/core/Debug.h"
#include "engine/core/Memory.h"
#include "engine/sound/MulDiv.h"
#include "engine/sound/SoundMemory.h"

#include <algorithm>

namespace ma::engine {

namespace {

// The "SoundMgr\Stream" heap (MA 0x00367608).
mem::Heap* g_streamHeap = nullptr;

constexpr const char* kSourceFile = "c:\\mrmake\\buildCore\\src\\mgSound\\StreamXBoxWAVEBank.cpp";

} // namespace

// MA 0x00031d60 WaveBankStream::WaveBankStream
WaveBankStream::WaveBankStream(SoundMgr* owner) : m_owner(owner) {
    mem::createHeapOnce(g_streamHeap, 0x7fffffff, "SoundMgr\\Stream");
    m_masterVolume = owner->masterVolume(SoundMgr::kVolumeMusic);
    m_volumeType = SoundMgr::kVolumeMusic;
}

// MA 0x00032970 WaveBankStream::~WaveBankStream
WaveBankStream::~WaveBankStream() {
    if ((m_flags & kOpen) != 0) {
        m_owner->lock();
        notifyObservers(0);
        m_owner->unregisterStream(this);
        cleanup();
        m_owner->unlock();
    }
}

audio::Mixer* WaveBankStream::mixer() const {
    return m_owner->directSound();
}

// MA 0x00031b20 WaveBankStream::ComputePacketSize
std::uint32_t WaveBankStream::computePacketSize(const audio::WaveFormat& format) {
    std::uint32_t unit = static_cast<std::uint32_t>(format.blockAlign) * 0x200;
    if (format.blockAlign == 4 || unit < 0x800)
        unit = 0x800;
    std::uint32_t bytes = static_cast<std::uint32_t>(mulDiv(static_cast<std::int32_t>(format.avgBytesPerSec), 150, 1000));
    if (bytes < unit)
        bytes = unit;
    return (bytes / unit) * unit;
}

// MA 0x00031b60 WaveBankStream::ResetPackets
void WaveBankStream::resetPackets() {
    for (StreamPacket& packet : *m_packets) {
        packet.size = m_packetSize;
        packet.status->store(0);
        packet.state = kPacketFree;
    }
}

// MA 0x00031bc0 WaveBankStream::FindReadyPacket: before the end of the data,
// the first packet not in flight (a read done, or a free or played one);
// after it, the first whose read is done but not submitted.
bool WaveBankStream::findReadyPacket(std::uint32_t* index) const {
    for (std::uint32_t i = 0; i < kStreamPackets; ++i) {
        const StreamPacket& packet = (*m_packets)[i];
        const bool inFlight = packet.status->load() == audio::kPacketPending;
        const bool ready = (m_flags & kEndOfData) == 0 ? !inFlight : (packet.state == kPacketRead && !inFlight);
        if (ready) {
            *index = i;
            return true;
        }
    }
    return false;
}

// MA 0x00031c30 WaveBankStream::ReadPacket
bool WaveBankStream::readPacket(std::uint32_t index) {
    StreamPacket& packet = (*m_packets)[index];
    const std::size_t start = static_cast<std::size_t>(m_packetSize) * index;
    std::uint32_t maxSize = m_packetSize;
    if (m_remaining < m_packetSize) {
        // The last packet: the bytes left, the read rounded up to the sector
        // (the file is unbuffered).
        packet.size = m_remaining;
        maxSize = (m_remaining + 0x7ff) & 0xfffff800u;
    }
    packet.state = kPacketRead;
    if (maxSize == 0 || m_packetSize < maxSize)
        verify("Invalid packet Size!", kSourceFile, 0x44e);
    // OpenMA: the read stays inside the stream's buffer (the original's last
    // packet of an odd format could read past it).
    const std::size_t length = std::min<std::size_t>(maxSize, m_buffer.size() - start);
    const std::int32_t hr = m_file->process(std::span<std::byte>(m_buffer).subspan(start, length), packet.status);
    m_position += packet.size;
    m_remaining -= packet.size;
    if (m_remaining == 0) {
        if ((m_flags & kLooping) == 0) {
            m_file->discontinuity();
            m_flags |= kEndOfData;
        } else {
            m_file->seek(m_startOffset);
            m_position = 0;
            m_remaining = m_dataSize;
        }
    }
    if (hr < 0 && hr != FileMediaObject::kPending) {
        packet.state = kPacketFree;
        packet.status->store(0);
        packet.size = m_packetSize;
    }
    return true;
}

// MA 0x00031e00 WaveBankStream::Play
bool WaveBankStream::play(bool loop) {
    if ((m_flags & kOpen) == 0)
        return false;
    m_owner->lock();
    if (loop)
        m_flags |= kLooping;
    m_flags |= kPlaying;
    m_owner->unlock();
    return true;
}

// MA 0x00031e40 WaveBankStream::Stop: an asynchronous FlushEx; Update sees the
// stream stop.
bool WaveBankStream::stop() {
    if ((m_flags & kOpen) == 0)
        return false;
    const bool playing = (m_flags & kPlaying) != 0;
    if (playing) {
        m_owner->lock();
        m_flags |= kStopRequested;
        if (audio::Mixer* ds = mixer())
            ds->flush(m_dsStream);
        m_owner->unlock();
    }
    return playing;
}

// MA 0x00031e90 WaveBankStream::FadeTo
bool WaveBankStream::fadeTo(std::int32_t volume, float seconds, bool stopWhenSilent) {
    if ((m_flags & kOpen) == 0)
        return false;
    if (volume < 0 || volume > 0xffff)
        return false;
    m_owner->lock();
    if (volume == m_volume) {
        // Fading to the volume it has: nothing, but to silence stops it.
        if (volume == 0)
            m_flags |= kStopRequested;
    } else if (!(seconds > 0.0f)) {
        m_flags &= ~(kFadeRequested | kFading | kStopWhenSilent);
        m_volume = volume;
        std::int32_t v = mulDiv(volume, m_masterVolume, 0xffff);
        if ((m_flags & kDucked) != 0)
            v >>= 1;
        applyMillibels(audio::volumeToMillibels(v));
    } else {
        // The quirk: the fade lasts 0.5 s whatever `seconds` says.
        m_flags |= kFadeRequested;
        m_fadeTarget = volume;
        m_fadeDuration = kFadeSeconds;
        if (stopWhenSilent)
            m_flags |= kStopWhenSilent;
    }
    m_owner->unlock();
    return true;
}

// MA 0x00031f80 WaveBankStream::GetVolume: the faded volume while fading.
bool WaveBankStream::getVolume(std::int32_t* volume) {
    if ((m_flags & kOpen) == 0)
        return false;
    // OpenMA: read under the lock (the stream thread writes these).
    m_owner->lock();
    *volume = (m_flags & kFading) != 0 ? m_effectiveVolume : m_volume;
    m_owner->unlock();
    return true;
}

// MA 0x00031fb0 WaveBankStream::SetMasterVolume
bool WaveBankStream::setMasterVolume(std::int32_t volume) {
    if ((m_flags & kOpen) == 0)
        return false;
    if (volume < 0 || volume > 0xffff)
        return false;
    m_owner->lock();
    m_masterVolume = volume;
    std::int32_t v = mulDiv(m_volume, volume, 0xffff);
    if ((m_flags & kDucked) != 0)
        v >>= 1;
    applyMillibels(audio::volumeToMillibels(v));
    m_owner->unlock();
    return true;
}

// MA 0x001946e0 (slot 12, an /OPT:ICF setter of +0x34)
bool WaveBankStream::setVolumeType(std::int32_t type) {
    // OpenMA: under the lock (SetMasterVolume reads it from the game's thread
    // while the stream thread may run).
    m_owner->lock();
    m_volumeType = type;
    m_owner->unlock();
    return true;
}

// MA 0x00031b10 WaveBankStream::GetVolumeType (slot 13, an /OPT:ICF getter)
std::int32_t WaveBankStream::volumeType() {
    return m_volumeType;
}

// MA 0x00032020 WaveBankStream::Duck: ducking halves the volume (-10 dB) and
// marks it to be applied; unducking clears the halving, the mark stays until
// UpdateFade applies it.
bool WaveBankStream::duck(bool duck) {
    if ((m_flags & kOpen) == 0)
        return false;
    m_owner->lock();
    if (!duck)
        m_flags &= ~kDucked;
    else
        m_flags |= kDucked | kVolumeDirty;
    m_owner->unlock();
    return true;
}

// MA 0x00032080 WaveBankStream::Pause: a request Update carries out.
bool WaveBankStream::pause(bool pause) {
    if ((m_flags & kOpen) == 0 || (m_flags & kPlaying) == 0)
        return false;
    m_owner->lock();
    if (!pause)
        m_flags &= ~kPauseRequested;
    else
        m_flags |= kPauseRequested;
    m_owner->unlock();
    return true;
}

// MA 0x000320e0 WaveBankStream::IsPaused
bool WaveBankStream::isPaused() {
    if ((m_flags & kOpen) == 0)
        return false;
    m_owner->lock();
    const std::uint32_t flags = m_flags;
    m_owner->unlock();
    return (flags & kPaused) != 0;
}

// MA 0x00032110 WaveBankStream::IsPlaying
bool WaveBankStream::isPlaying() {
    if ((m_flags & kOpen) == 0)
        return false;
    m_owner->lock();
    const std::uint32_t flags = m_flags;
    m_owner->unlock();
    return (flags & kPlaying) != 0;
}

// MA 0x00032140 WaveBankStream::ApplyMixBinVolumes: the speakers by channel
// count: mono to front left, front right, centre, back left and back right;
// stereo and four channels to the four corners; six channels one each.
bool WaveBankStream::applyMixBinVolumes(std::int32_t frontLeft, std::int32_t frontRight, std::int32_t center,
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

// MA 0x00032320 WaveBankStream::UpdateFade (stream thread): the fade's
// volume at the game time, then a volume marked by Duck.
void WaveBankStream::updateFade() {
    bool notSet = true;
    if ((m_flags & kPlaying) != 0 && (m_flags & kPauseRequested) == 0) {
        // The game clock (0x364610), stored as a float.
        const float now = static_cast<float>(m_owner->streamClock());
        if ((m_flags & kFadeRequested) != 0) {
            m_fadeStart = now;
            m_flags |= kFading;
            m_fadeEnd = static_cast<float>(static_cast<X87>(now) + static_cast<X87>(m_fadeDuration));
            m_lastUpdate = 0.0f;
            m_flags &= ~kFadeRequested;
        }
        if (!(m_lastUpdate == now)) {
            m_lastUpdate = now;
            if ((m_flags & kFading) != 0) {
                if (!(now >= m_fadeEnd)) {
                    // target + (start - target) * (duration - elapsed) / duration
                    const X87 left = static_cast<X87>(m_fadeDuration) -
                                     (static_cast<X87>(now) - static_cast<X87>(m_fadeStart));
                    const X87 target = static_cast<X87>(m_fadeTarget);
                    const X87 v = (static_cast<X87>(m_volume) - target) * left / static_cast<X87>(m_fadeDuration) +
                                  target;
                    m_effectiveVolume = mulDiv(ftol32(v), m_masterVolume, 0xffff);
                } else {
                    m_volume = m_fadeTarget;
                    m_effectiveVolume = mulDiv(m_fadeTarget, m_masterVolume, 0xffff);
                    if ((m_flags & kStopWhenSilent) != 0 && m_volume == 0)
                        m_flags |= kStopRequested;
                    m_flags &= ~(kFading | kStopWhenSilent);
                }
                if ((m_flags & kDucked) != 0)
                    m_effectiveVolume >>= 1;
                applyMillibels(audio::volumeToMillibels(m_effectiveVolume));
                notSet = false;
            }
        }
    }
    if ((m_flags & kVolumeDirty) != 0 && notSet) {
        // While fading the faded volume, which has the master volume in it
        // already, gets it again (as the original).
        std::int32_t v = (m_flags & kFading) != 0 ? mulDiv(m_effectiveVolume, m_masterVolume, 0xffff)
                                                  : mulDiv(m_volume, m_masterVolume, 0xffff);
        if ((m_flags & kDucked) != 0)
            v >>= 1;
        else
            m_flags &= ~kVolumeDirty;
        applyMillibels(audio::volumeToMillibels(v));
    }
}

bool WaveBankStream::applyMillibels(std::int32_t millibels) {
    m_lastMillibels = millibels;
    audio::Mixer* ds = mixer();
    return ds && ds->setVolume(m_dsStream, millibels);
}

// MA 0x000324a0 WaveBankStream::Cleanup
void WaveBankStream::cleanup() {
    const sound::OsUsageMark before = sound::osUsageMark();
    if (m_file) {
        m_file->flush();
        m_file.reset();
    }
    if (m_dsStream != 0)
        m_owner->releaseDSStream(m_dsStream);
    if (!m_buffer.empty())
        std::vector<std::byte>().swap(m_buffer); // XPhysicalFree
    sound::returnOsShrink(before, g_streamHeap);
    m_dsStream = 0;
    m_flags = 0;
}

// MA 0x00032550 WaveBankStream::SubmitPacket
bool WaveBankStream::submitPacket(std::uint32_t index) {
    StreamPacket& packet = (*m_packets)[index];
    const std::size_t start = static_cast<std::size_t>(m_packetSize) * index;
    const std::uint32_t size = packet.size;
    if (size == 0 || m_packetSize < size)
        verify("Invalid packet Size!", kSourceFile, 0x495);
    packet.state = (m_flags & kEndOfData) == 0 ? kPacketFree : 0u;
    const std::size_t length = std::min<std::size_t>(size, m_buffer.size() - start);
    audio::Mixer* ds = mixer();
    const bool ok = ds && ds->process(m_dsStream, std::span<const std::byte>(m_buffer).subspan(start, length),
                                      packet.status);
    packet.size = m_packetSize;
    if (!ok)
        return false;
    m_flags |= kSubmitted;
    return true;
}

// MA 0x00032610 WaveBankStream::Open
bool WaveBankStream::open(std::shared_ptr<const RandomAccessFile> file, std::uint32_t offset, std::uint32_t size,
                          const audio::WaveFormat* format) {
    if ((m_flags & kOpen) != 0)
        return false;
    // OpenMA: no format is a failure. SoundMgr::CreateStream opens loose files
    // with none, and the original then reads through the null pointer.
    if (!format)
        return false;
    if (format->formatTag != audio::kFormatXboxAdpcm && format->formatTag != audio::kFormatPcm)
        return false;
    const sound::OsUsageMark before = sound::osUsageMark();
    DSStreamPoolEntry* entry = m_owner->acquireDSStream(*format, kStreamPackets);
    if (!entry)
        return false;
    if (!entry->packets)
        entry->packets = std::make_unique<std::array<StreamPacket, kStreamPackets>>(); // mem::allocZeroed(0x30)
    m_packets = entry->packets.get();
    m_dsStream = entry->stream;
    m_channels = format->channels;
    if (applyMixBinVolumes(0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff)) {
        m_file = FileMediaObject::create(std::move(file), kStreamPackets);
        if (m_file) {
            m_startOffset = offset;
            m_dataSize = size;
            m_remaining = size;
            m_position = 0;
            m_packetSize = computePacketSize(*format);
            m_buffer.assign(static_cast<std::size_t>(m_packetSize) * kStreamPackets, std::byte{0});
            if (!m_buffer.empty()) {
                m_file->seek(m_startOffset);
                resetPackets();
                m_flags = kOpen;
                sound::chargeOsGrowth(before, g_streamHeap);
                return true;
            }
        }
    }
    cleanup();
    return false;
}

// MA 0x000327a0 WaveBankStream::Close
bool WaveBankStream::close() {
    if ((m_flags & kOpen) == 0)
        return false;
    m_owner->lock();
    notifyObservers(0);
    m_owner->unregisterStream(this);
    cleanup();
    m_owner->unlock();
    return true;
}

// MA 0x000327e0 WaveBankStream::SetMixBinVolumes
bool WaveBankStream::setMixBinVolumes(std::int32_t frontLeft, std::int32_t frontRight, std::int32_t center,
                                      std::int32_t lowFrequency, std::int32_t backLeft, std::int32_t backRight) {
    if ((m_flags & kOpen) == 0)
        return false;
    m_owner->lock();
    const bool ok = applyMixBinVolumes(frontLeft, frontRight, center, lowFrequency, backLeft, backRight);
    m_owner->unlock();
    return ok;
}

// MA 0x00032830 WaveBankStream::Update (no Ghidra function; Ghidra's
// MA 0x00032860 is its middle) (stream thread, under the lock): the
// fade; a pause request carried out; the reads collected; free packets read
// and read packets submitted while the stream plays; at the end of the data
// a stop once DirectSound has played everything, and closing down once it
// stopped.
bool WaveBankStream::update() {
    if ((m_flags & kOpen) == 0)
        return true;
    updateFade();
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
    if ((m_flags & kPaused) != 0)
        return true;
    m_file->doWork();
    if ((m_flags & kPlaying) != 0 && (m_flags & kStopRequested) == 0) {
        std::uint32_t index = 0;
        while (findReadyPacket(&index)) {
            const std::uint32_t state = (*m_packets)[index].state;
            if (state == kPacketFree) {
                readPacket(index);
            } else if (state == kPacketRead) {
                if (!submitPacket(index))
                    return false;
            } else {
                // OpenMA: a played packet of a stream that ended (state 0)
                // found again after a new Play. The original finds it forever
                // and hangs the stream thread; the port stops looking.
                break;
            }
        }
    }
    const auto status = [&] { return ds ? ds->getStatus(m_dsStream) : 0u; };
    if ((m_flags & kEndOfData) != 0 && (m_flags & kSubmitted) != 0 && (status() & audio::kStreamStatusPlaying) == 0) {
        m_flags &= ~kEndOfData;
        m_flags |= kStopRequested;
    }
    if ((m_flags & kStopRequested) != 0 && (status() & audio::kStreamStatusPlaying) == 0)
        m_flags = kOpen;
    return true;
}

} // namespace ma::engine
