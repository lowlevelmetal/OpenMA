#include "engine/sound/SoundVoice.h"

#include "audio/Ds3d.h"
#include "audio/Volume.h"
#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/bootstrap/StaticObjects.h"
#include "engine/sound/MulDiv.h"
#include "engine/sound/SoundMgr.h"
#include "engine/sound/SoundResource.h"

#include <array>

namespace ma::engine {

namespace {

// The sound statistics' stopwatches (B01's statics: index 0 at MA 0x367510,
// indices 1-4 at 0x367548 + 0x30 * (i - 1)):
// BindResource times the second, Release the third, SetPosition the fourth,
// SetVelocity the fifth.
Stopwatch& stopwatch(int index) {
    return statics::soundStopwatches()[static_cast<std::size_t>(index)];
}

constexpr int kBindStopwatch = 1;     // 0x367548
constexpr int kReleaseStopwatch = 2;  // 0x367578
constexpr int kPositionStopwatch = 3; // 0x3675a8
constexpr int kVelocityStopwatch = 4; // 0x3675d8

} // namespace

// MA 0x00030b60 SoundVoice::SoundVoice
SoundVoice::SoundVoice(SoundMgr* owner, std::int32_t type) : m_owner(owner) {
    reset();
    createBuffer(type);
}

// MA 0x00030bd0 SoundVoice::~SoundVoice
SoundVoice::~SoundVoice() {
    release(0);
    if (m_buffer != 0) {
        if (audio::Mixer* ds = m_owner->directSound())
            ds->release(m_buffer);
        m_buffer = 0;
    }
}

// MA 0x0002fff0 SoundVoice::EnableManualAttenuation
bool SoundVoice::enableManualAttenuation() {
    if ((m_flags & kAllocated) != 0 && m_type == SoundMgr::kVoice2D) {
        m_flags |= kManualAttenuation;
        return true;
    }
    return false;
}

// MA 0x00030050 SoundVoice::Reset
void SoundVoice::reset() {
    m_masterVolume = 0xffff;
    for (std::int32_t& level : m_mixBinLevels)
        level = 0xffff;
    m_unknown60 = 0xffff;
    m_flags = 0;
    m_volume = 0;
    m_volumeType = 0;
    m_sampleRate = 0;
    m_unknown1c = 0x2000;
    m_unknown18 = 0;
    m_durationMs = 0;
    m_priority = 1;
    m_3dMode = 1;
    m_coneOutsideAngle = 360;
    m_coneInsideAngle = 360;
    m_unknown6c = 0;
    m_unknown70 = 0;
    m_unknown74 = 1.0f;
    m_velocity = {};
    m_minDistance = 1.0f;
    m_maxDistance = 1.0e9f;
    m_position = {};
    m_resource = nullptr;
}

// MA 0x00030130 SoundVoice::Play
bool SoundVoice::play() {
    if ((m_flags & kAllocated) == 0 || m_type == SoundMgr::kVoiceMix)
        return false;
    if (m_type == SoundMgr::kVoice3D || m_type == SoundMgr::kVoiceMix)
        ++m_owner->m_plays3D;
    else
        ++m_owner->m_plays2D;
    const std::uint32_t flags = ((m_flags & kLooping) != 0 ? audio::kPlayLooping : 0u) | audio::kPlayFromStart;
    audio::Mixer* ds = m_owner->directSound();
    if (ds && ds->play(m_buffer, flags)) {
        m_flags &= ~kPendingStart;
        return true;
    }
    return false;
}

// MA 0x000301e0 SoundVoice::Stop
bool SoundVoice::stop() {
    if ((m_flags & kAllocated) != 0 && m_type == SoundMgr::kVoiceMix)
        return false;
    if ((m_flags & kStopIssued) != 0)
        return true;
    if (m_buffer != 0) {
        audio::Mixer* ds = m_owner->directSound();
        if (ds && ds->stop(m_buffer)) {
            m_flags |= kStopIssued;
            return true;
        }
    }
    return false;
}

// MA 0x00030240 SoundVoice::IsPlaying
bool SoundVoice::isPlaying() const {
    if ((m_flags & kAllocated) != 0 && m_type == SoundMgr::kVoiceMix)
        return true;
    if (m_buffer != 0)
        if (audio::Mixer* ds = m_owner->directSound())
            return (ds->getStatus(m_buffer) & audio::kStatusPlaying) != 0;
    return false;
}

// MA 0x00030280 SoundVoice::IsPaused
bool SoundVoice::isPaused() const {
    if ((m_flags & kAllocated) != 0 && m_type == SoundMgr::kVoiceMix)
        return false;
    if (m_buffer != 0)
        if (audio::Mixer* ds = m_owner->directSound())
            return (ds->getStatus(m_buffer) & audio::kStatusPaused) != 0;
    return false;
}

// MA 0x000302c0 SoundVoice::Set3DMode: the game's 0 (off), 1 (normal) and 2
// (head-relative) are DirectSound's DISABLE, NORMAL and HEADRELATIVE.
bool SoundVoice::set3DMode(std::int32_t mode) {
    if ((m_flags & kAllocated) == 0 || (m_type != SoundMgr::kVoice3D && m_type != SoundMgr::kVoiceMix))
        return false;
    audio::ds3d::Mode dsMode;
    if (mode == 0)
        dsMode = audio::ds3d::Mode::Disable;
    else if (mode == 1)
        dsMode = audio::ds3d::Mode::Normal;
    else if (mode == 2)
        dsMode = audio::ds3d::Mode::HeadRelative;
    else
        return false;
    audio::Mixer* ds = m_owner->directSound();
    if (!ds || !ds->setMode(m_buffer, dsMode, audio::Apply::Deferred))
        return false;
    m_3dMode = mode;
    return true;
}

// MA 0x00030340 SoundVoice::Release
bool SoundVoice::release(std::int32_t) {
    stopwatch(kReleaseStopwatch).start(false);
    if ((m_flags & kAllocated) == 0) {
        m_flags |= kReleaseRequested;
        stopwatch(kReleaseStopwatch).stop();
        return true;
    }
    notifyObservers(0);
    m_owner->removeActiveVoice(this);
    audio::Mixer* ds = m_owner->directSound();
    if (m_buffer != 0 && ds) {
        if ((m_flags & kAllocated) == 0 || m_type != SoundMgr::kVoiceMix) {
            // A buffer still playing is stopped (StopEx, immediate) and waited for.
            const std::uint32_t status = ds->getStatus(m_buffer);
            if ((status & audio::kStatusPlaying) != 0) {
                ds->stop(m_buffer);
                while ((ds->getStatus(m_buffer) & audio::kStatusPlaying) != 0) {
                }
            }
        }
        std::uint32_t headroom = 0;
        if (m_type == SoundMgr::kVoice2D) {
            headroom = 600;
        } else {
            ds->setMaxDistance(m_buffer, 1.0e9f, audio::Apply::Deferred);
            ds->setMinDistance(m_buffer, 1.0f, audio::Apply::Deferred);
        }
        ds->setHeadroom(m_buffer, headroom);
    }
    if (m_resource)
        m_resource->decRef();
    reset();
    applyMillibels(audio::kMinMillibels);
    stopwatch(kReleaseStopwatch).stop();
    return true;
}

// MA 0x00030480 SoundVoice::SetLooping
bool SoundVoice::setLooping() {
    m_flags |= kLooping;
    return true;
}

// MA 0x000304a0 SoundVoice::ClearLooping
bool SoundVoice::clearLooping() {
    m_flags &= ~kLooping;
    return true;
}

// MA 0x000304c0 SoundVoice::SetHeadroom
bool SoundVoice::setHeadroom(std::int32_t millibels) {
    if ((m_flags & kAllocated) == 0 || millibels < 0 || millibels > 10000)
        return false;
    audio::Mixer* ds = m_owner->directSound();
    return ds && ds->setHeadroom(m_buffer, static_cast<std::uint32_t>(millibels));
}

// MA 0x000304f0 SoundVoice::SetMixBinLevels: the six speaker bins of a 2D
// voice (SetMixBins, then SetMixBinVolumes, whose result counts).
bool SoundVoice::setMixBinLevels(std::int32_t frontLeft, std::int32_t frontRight, std::int32_t center,
                                 std::int32_t lowFrequency, std::int32_t backLeft, std::int32_t backRight) {
    if ((m_flags & kAllocated) == 0 || m_type != SoundMgr::kVoice2D)
        return false;
    namespace bin = audio::mixbin;
    const std::array<audio::MixBinVolume, 6> bins{{
        {bin::kFrontLeft, audio::volumeToMillibels(frontLeft)},
        {bin::kFrontRight, audio::volumeToMillibels(frontRight)},
        {bin::kFrontCenter, audio::volumeToMillibels(center)},
        {bin::kLowFrequency, audio::volumeToMillibels(lowFrequency)},
        {bin::kBackLeft, audio::volumeToMillibels(backLeft)},
        {bin::kBackRight, audio::volumeToMillibels(backRight)},
    }};
    audio::Mixer* ds = m_owner->directSound();
    if (!ds)
        return false;
    ds->setMixBins(m_buffer, bins);
    if (!ds->setMixBinVolumes(m_buffer, bins))
        return false;
    m_mixBinLevels[0] = frontLeft;
    m_mixBinLevels[1] = frontRight;
    m_mixBinLevels[2] = center;
    m_mixBinLevels[4] = backLeft;
    m_mixBinLevels[3] = lowFrequency;
    m_mixBinLevels[5] = backRight;
    return true;
}

// MA 0x00030610 SoundVoice::SetVolume: event volume x master volume / 0xffff,
// halved when ducked, unless the volume follows the manual attenuation. The
// table lookup MA 0x00033570 VolumeToMillibels is the audio module's
// audio::volumeToMillibels.
bool SoundVoice::setVolume(std::int32_t volume) {
    if ((m_flags & kAllocated) == 0)
        return false;
    if (volume < 0 || volume > 0xffff)
        return false;
    m_volume = volume;
    if ((m_flags & kManualAttenuation) == 0) {
        std::int32_t v = mulDiv(volume, m_masterVolume, 0xffff);
        if ((m_flags & kDucked) != 0)
            v >>= 1;
        if (!applyMillibels(audio::volumeToMillibels(v)))
            return false;
        notifyChanged();
    }
    return true;
}

// MA 0x00030690 SoundVoice::SetMasterVolume
bool SoundVoice::setMasterVolume(std::int32_t volume) {
    if ((m_flags & kAllocated) == 0)
        return false;
    if (volume < 0 || volume > 0xffff)
        return false;
    m_masterVolume = volume;
    if ((m_flags & kManualAttenuation) == 0) {
        std::int32_t v = mulDiv(m_volume, volume, 0xffff);
        if ((m_flags & kDucked) != 0)
            v >>= 1;
        if (!applyMillibels(audio::volumeToMillibels(v)))
            return false;
        notifyChanged();
    }
    return true;
}

// MA 0x00030710 SoundVoice::SetVolumeType
bool SoundVoice::setVolumeType(std::int32_t type) {
    if ((m_flags & kAllocated) == 0)
        return false;
    m_volumeType = type;
    return true;
}

// MA 0x00030740 SoundVoice::SetOutputMixVoice
bool SoundVoice::setOutputMixVoice(SoundVoice* mixVoice) {
    if ((m_flags & kAllocated) == 0)
        return false;
    audio::VoiceHandle output = 0;
    if (mixVoice) {
        if (mixVoice->m_type != SoundMgr::kVoiceMix)
            return false;
        output = mixVoice->m_buffer;
    }
    audio::Mixer* ds = m_owner->directSound();
    const bool ok = ds && ds->setOutputBuffer(m_buffer, output);
    if (ok)
        m_flags |= kRoutedToMix;
    return ok;
}

// MA 0x000307a0 SoundVoice::SetMinDistance (2D voices only keep it, for the
// manual attenuation)
bool SoundVoice::setMinDistance(float distance) {
    if ((m_flags & kAllocated) == 0)
        return false;
    if (m_type == SoundMgr::kVoice3D || m_type == SoundMgr::kVoiceMix) {
        audio::Mixer* ds = m_owner->directSound();
        if (!ds || !ds->setMinDistance(m_buffer, distance, audio::Apply::Deferred))
            return false;
    }
    m_minDistance = distance;
    return true;
}

// MA 0x00030800 SoundVoice::SetMaxDistance
bool SoundVoice::setMaxDistance(float distance) {
    if ((m_flags & kAllocated) == 0)
        return false;
    if (m_type == SoundMgr::kVoice3D || m_type == SoundMgr::kVoiceMix) {
        audio::Mixer* ds = m_owner->directSound();
        if (!ds || !ds->setMaxDistance(m_buffer, distance, audio::Apply::Deferred))
            return false;
    }
    m_maxDistance = distance;
    return true;
}

// MA 0x00030860 SoundVoice::SetVelocity (3D and mix voices)
bool SoundVoice::setVelocity(const Vec3& velocity) {
    bool ok = false;
    stopwatch(kVelocityStopwatch).start(false);
    if ((m_flags & kAllocated) != 0 && (m_type == SoundMgr::kVoice3D || m_type == SoundMgr::kVoiceMix)) {
        audio::Mixer* ds = m_owner->directSound();
        if (ds && ds->setVelocity(m_buffer, velocity, audio::Apply::Deferred)) {
            m_velocity = velocity;
            ok = true;
        }
    }
    stopwatch(kVelocityStopwatch).stop();
    return ok;
}

// MA 0x00030900 SoundVoice::SetPosition (2D voices keep it for the manual
// attenuation)
bool SoundVoice::setPosition(const Vec3& position) {
    if ((m_flags & kAllocated) == 0)
        return false;
    bool ok = false;
    stopwatch(kPositionStopwatch).start(false);
    if ((m_flags & kAllocated) == 0 || (m_type != SoundMgr::kVoice3D && m_type != SoundMgr::kVoiceMix)) {
        m_position = position;
        ok = true;
    } else {
        audio::Mixer* ds = m_owner->directSound();
        if (ds && ds->setPosition(m_buffer, position, audio::Apply::Deferred)) {
            m_position = position;
            ok = true;
        }
    }
    stopwatch(kPositionStopwatch).stop();
    return ok;
}

// MA 0x000309b0 SoundVoice::CreateBuffer: 2D and 3D buffers with a
// placeholder format (PCM, mono, 48 kHz, 16-bit) that BindResource replaces;
// a mix-in buffer without one. Types outside 1..3 make no buffer.
bool SoundVoice::createBuffer(std::int32_t type) {
    audio::Mixer* ds = m_owner->directSound();
    audio::BufferDesc desc;
    if (type > 0) {
        if (type < 3) {
            m_type = type;
            desc.format = audio::WaveFormat::pcm(1, 48000, 16);
            if (type == SoundMgr::kVoice3D)
                desc.flags |= audio::kCapsCtrl3D;
        } else {
            if (type != SoundMgr::kVoiceMix)
                return true;
            desc.flags |= audio::kCapsCtrl3D | audio::kCapsMixIn;
            m_type = SoundMgr::kVoiceMix;
        }
        if (ds)
            m_buffer = ds->createBuffer(desc);
    }
    return true;
}

// MA 0x00030a50 SoundVoice::UpdateManualAttenuation: a 2D voice with the flag
// fades linearly from its minimum distance to its maximum distance (as
// FastLength3 measures it). Beyond the maximum (measured from the listener,
// not from the minimum) it is silent; inside the minimum it plays at its
// volume; a range of 1 or less is not faded.
bool SoundVoice::updateManualAttenuation() {
    if ((m_flags & kAllocated) == 0 || m_type != SoundMgr::kVoice2D || (m_flags & kManualAttenuation) == 0)
        return true;
    Vec3 listener;
    m_owner->getListenerPosition(&listener);
    std::int32_t v =
        attenuatedVolume(m_position, listener, m_minDistance, m_maxDistance, m_volume, m_masterVolume);
    if ((m_flags & kDucked) != 0)
        v >>= 1;
    applyMillibels(audio::volumeToMillibels(v));
    return true;
}

// The arithmetic of MA 0x00030a50 (before the ducking).
std::int32_t SoundVoice::attenuatedVolume(const Vec3& position, const Vec3& listener, float minDistance,
                                          float maxDistance, std::int32_t volume, std::int32_t masterVolume) {
    const auto dx = static_cast<float>(static_cast<X87>(position.x) - static_cast<X87>(listener.x));
    const auto dy = static_cast<float>(static_cast<X87>(position.y) - static_cast<X87>(listener.y));
    const auto dz = static_cast<float>(static_cast<X87>(position.z) - static_cast<X87>(listener.z));
    // The distance past the minimum, stored as a float.
    const auto distance = static_cast<float>(math::fastLength3(dx, dy, dz) - static_cast<X87>(minDistance));
    const std::int32_t full = mulDiv(volume, masterVolume, 0xffff);
    std::int32_t v = full;
    if (!(distance < 0.0f)) {
        if (distance > maxDistance) {
            v = 0;
        } else {
            const X87 range = static_cast<X87>(maxDistance) - static_cast<X87>(minDistance);
            if (range > 1.0)
                v = ftol32((range - static_cast<X87>(distance)) * static_cast<X87>(full) / range);
        }
    }
    return v;
}

bool SoundVoice::applyMillibels(std::int32_t millibels) {
    m_lastMillibels = millibels;
    audio::Mixer* ds = m_owner->directSound();
    return ds && ds->setVolume(m_buffer, millibels);
}

// MA 0x00030c40 SoundVoice::Pause
bool SoundVoice::pause(bool pause) {
    if ((m_flags & kAllocated) == 0)
        return false;
    if (isPaused() == pause || m_buffer == 0)
        return false;
    audio::Mixer* ds = m_owner->directSound();
    return ds && ds->pause(m_buffer, pause ? audio::kPausePause : audio::kPauseResume);
}

// MA 0x00030ca0 SoundVoice::Duck (a mix voice is not ducked; a voice not
// allocated gets the flag)
bool SoundVoice::duck() {
    if ((m_flags & kAllocated) == 0 || m_type != SoundMgr::kVoiceMix) {
        m_flags |= kDucked;
        setVolume(m_volume);
        return true;
    }
    return false;
}

// MA 0x00030cd0 SoundVoice::Unduck
bool SoundVoice::unduck() {
    if ((m_flags & kAllocated) != 0 && (m_flags & kDucked) != 0) {
        m_flags &= ~kDucked;
        setVolume(m_volume);
        return true;
    }
    return false;
}

// MA 0x00030d00 SoundVoice::BindResource
bool SoundVoice::bindResource(SoundResource* resource) {
    bool ok = false;
    stopwatch(kBindStopwatch).start(false);
    const std::int32_t type = m_type;
    if (type > 0) {
        if (type < 3) {
            m_resource = resource;
            // OpenMA: no resource or format fails (the original reads
            // through the pointers; the 2D and 3D voices always get one).
            const audio::WaveFormat* format = resource ? resource->format() : nullptr;
            audio::Mixer* ds = m_owner->directSound();
            if (format) {
                m_sampleRate = format->samplesPerSec;
                // The length in ms: size * 8000 / (bits * channels * rate).
                const std::uint32_t denominator = static_cast<std::uint32_t>(format->bitsPerSample) *
                                                  static_cast<std::uint32_t>(format->channels) * m_sampleRate;
                m_durationMs = mulDiv(static_cast<std::int32_t>(resource->size()), 8000,
                                      static_cast<std::int32_t>(denominator));
                if (resource->loopStart() != 0 && resource->loopEnd() != 0)
                    m_flags |= kLoopRegion;
                // The resource's format; Xbox ADPCM with cbSize 2 and 64
                // samples per block (what the audio module's WaveFormat
                // implies for ADPCM).
                audio::WaveFormat bufferFormat = *format;
                if (format->formatTag == audio::kFormatXboxAdpcm) {
                    m_flags |= kAdpcm;
                    bufferFormat.cbSize = 2;
                } else {
                    m_flags |= kPcm;
                }
                if (ds && ds->setFormat(m_buffer, bufferFormat)) {
                    const auto data = resource->decoded(bufferFormat);
                    if (data && ds->setBufferData(m_buffer, data)) {
                        bool done = true;
                        if (m_type == SoundMgr::kVoice3D) {
                            namespace bin = audio::mixbin;
                            const std::array<audio::MixBinVolume, 6> bins{{
                                {bin::k3DFrontLeft, 0},
                                {bin::k3DBackLeft, 0},
                                {bin::k3DFrontRight, 0},
                                {bin::k3DBackRight, 0},
                                {bin::kFrontCenter, 0},
                                {bin::kI3DL2, 0},
                            }};
                            done = ds->setRolloffCurve(m_buffer, audio::ds3d::kGameRolloffCurve,
                                                       audio::Apply::Deferred) &&
                                   ds->setMixBins(m_buffer, bins);
                        }
                        if (done) {
                            ok = true;
                            if (m_owner->duckCount() != 0)
                                duck();
                        }
                    }
                }
            }
        } else if (type == SoundMgr::kVoiceMix) {
            ok = true;
        }
    }
    stopwatch(kBindStopwatch).stop();
    return ok;
}

} // namespace ma::engine
