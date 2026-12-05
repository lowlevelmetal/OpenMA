// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
// From OpenMM2: the software mixer's structure (handles, fixed-point
// resampling, gain ramps); its DirectSound model is OpenMA's.
#include "audio/Mixer.h"

#include "audio/Volume.h"
#include "core/Libm.h"

#include <algorithm>
#include <cstring>

namespace ma::audio {
namespace {

constexpr std::uint32_t kIndexBits = 10; // kMaxVoices = 1024
constexpr std::uint32_t kIndexMask = (1u << kIndexBits) - 1;
constexpr int kSpeakers = 6; // FL FR FC LFE BL BR
constexpr int kTargets = 7;  // the speakers and a mix-in buffer's input
constexpr int kSubmixTarget = 6;
constexpr int kMaxChannels = 8;
constexpr double kFixedOne = 4294967296.0; // positions are 32.32 fixed point
constexpr float kSampleScale = 1.0f / 32768.0f;
// ITU-R BS.775 stereo downmix weight of the centre and back channels.
constexpr float kDownmix = 0.70710678f;

// DSOUND 0x294019: buffers with these capabilities (DSBCAPS_MIXIN and the
// effect-input kinds) or with DSBCAPS_CTRL3D start with no headroom, the
// others with 600 mB.
constexpr std::uint32_t kCapsNoHeadroom = 0x00182000;
constexpr std::uint32_t kDefaultHeadroom = 600;

VoiceHandle makeHandle(std::size_t index, std::uint32_t generation) {
    return (generation << kIndexBits) | static_cast<std::uint32_t>(index);
}

// The speaker (or the submix) a mix bin is heard on; -1 for the effect
// sends, which are not rendered. The 3D bins go to the corner speakers
// (inferred: the 3D bins carry the HRTF output for the crosstalk effect in
// the DSP image, which is not modelled).
int targetOf(std::uint32_t bin) {
    switch (bin) {
    case mixbin::kFrontLeft:
    case mixbin::kFrontRight:
    case mixbin::kFrontCenter:
    case mixbin::kLowFrequency:
    case mixbin::kBackLeft:
    case mixbin::kBackRight:
        return static_cast<int>(bin);
    case mixbin::k3DFrontLeft:
        return 0;
    case mixbin::k3DFrontRight:
        return 1;
    case mixbin::k3DBackLeft:
        return 4;
    case mixbin::k3DBackRight:
        return 5;
    case mixbin::kSubmix:
        return kSubmixTarget;
    default:
        return -1;
    }
}

} // namespace

struct Mixer::Voice {
    struct Settings3D {
        ds3d::Mode mode = ds3d::Mode::Normal;
        Vec3 position;
        Vec3 velocity;
        float minDistance = ds3d::kDefaultMinDistance;
        float maxDistance = ds3d::kDefaultMaxDistance;
        std::vector<float> curve;
    };
    struct Packet {
        std::vector<std::int16_t> samples;
        std::size_t frames = 0;
        int channels = 0; // of the format it was decoded in (setFormat may change the stream's)
        std::shared_ptr<PacketStatus> status;
    };

    bool active = false;
    std::uint32_t generation = 0;
    bool stream = false;
    std::uint32_t caps = 0;
    WaveFormat format;

    // Mix bins: the slots in order, the volumes by bin id (DSOUND keeps them
    // per bin id, so setMixBinVolumes on a bin not in the list is remembered).
    std::uint32_t binCount = 0;
    std::array<std::uint32_t, mixbin::kMaxPerVoice> bins{};
    std::array<std::int32_t, mixbin::kCount + 1> binVolume{};
    std::int32_t volume = 0;
    std::uint32_t headroom = 0;
    VoiceHandle output = 0; // the mix-in buffer this voice is routed into

    Settings3D settings; // in effect
    Settings3D pending;  // with the deferred changes
    bool pendingDirty = false;

    // Buffers
    std::shared_ptr<const PcmBuffer> data;
    bool playing = false;
    bool looping = false;
    bool paused = false;
    std::uint64_t position = 0; // 32.32 source frames

    // Streams
    std::deque<Packet> packets;
    std::uint32_t maxPackets = 4;
    bool started = false; // has had data since creation or the last flush

    // Mix-in buffers: this block's input, mono at the output rate.
    std::vector<float> input;

    // Render state: per source channel, the gain to each target.
    std::array<std::array<float, kTargets>, kMaxChannels> gain{};
    std::array<std::array<float, kTargets>, kMaxChannels> lastGain{};
    bool fresh = true; // no ramp into the first block
    double rate = 1.0; // source frames per output frame

    bool is3D() const { return (caps & kCapsCtrl3D) != 0; }
    bool isMixIn() const { return (caps & kCapsMixIn) != 0; }
    int channels() const {
        if (isMixIn())
            return 1;
        if (!stream && data)
            return data->channels;
        return format.channels;
    }
};

Mixer::Mixer() {
    m_voices.resize(kMaxVoices);
}

Mixer::~Mixer() = default;

Mixer::Voice* Mixer::lookup(VoiceHandle h) {
    const std::size_t index = h & kIndexMask;
    if (h == 0 || index >= m_voices.size() || !m_voices[index])
        return nullptr;
    Voice& v = *m_voices[index];
    return v.active && v.generation == (h >> kIndexBits) ? &v : nullptr;
}

const Mixer::Voice* Mixer::lookup(VoiceHandle h) const {
    return const_cast<Mixer*>(this)->lookup(h);
}

VoiceHandle Mixer::allocate() {
    // Slot 0 is never used, so no handle is 0.
    for (std::size_t i = 1; i < m_voices.size(); ++i) {
        if (!m_voices[i])
            m_voices[i] = std::make_unique<Voice>();
        Voice& v = *m_voices[i];
        if (v.active)
            continue;
        const std::uint32_t generation = ((v.generation + 1) & ((1u << (32 - kIndexBits)) - 1)) | 1u;
        v = Voice{};
        v.active = true;
        v.generation = generation;
        return makeHandle(i, generation);
    }
    return 0;
}

// DSOUND 0x2924d3 with no mix bins given: the 3D set for 3D voices, else the
// set for the channel count (mono and stereo: front left and right; four:
// the corners; six: all speakers), all at 0 mB.
void Mixer::applyDefaultBins(Voice& v) {
    static constexpr std::uint32_t k3D[] = {6, 8, 7, 9, 10};
    static constexpr std::uint32_t kFront[] = {0, 1};
    static constexpr std::uint32_t kQuad[] = {0, 1, 4, 5};
    static constexpr std::uint32_t kSix[] = {0, 1, 2, 3, 4, 5};
    std::span<const std::uint32_t> set;
    if (v.is3D()) {
        set = k3D;
    } else {
        switch (v.format.channels >> 1) {
        case 0:
        case 1:
            set = kFront;
            break;
        case 2:
            set = kQuad;
            break;
        default:
            set = kSix;
            break;
        }
    }
    v.binCount = static_cast<std::uint32_t>(set.size());
    for (std::size_t i = 0; i < set.size(); ++i) {
        v.bins[i] = set[i];
        v.binVolume[set[i]] = 0;
    }
}

VoiceHandle Mixer::createBuffer(const BufferDesc& desc) {
    if (desc.format && !isPlayableFormat(*desc.format))
        return 0;
    std::lock_guard lock(m_mutex);
    const VoiceHandle h = allocate();
    if (!h)
        return 0;
    Voice& v = *lookup(h);
    v.caps = desc.flags;
    if (desc.format)
        v.format = *desc.format;
    v.headroom = (v.caps & (kCapsNoHeadroom | kCapsCtrl3D)) ? 0 : kDefaultHeadroom;
    if (desc.mixBins.empty() || !assignMixBins(v, desc.mixBins))
        applyDefaultBins(v);
    return h;
}

VoiceHandle Mixer::createStream(const StreamDesc& desc) {
    if (!isPlayableFormat(desc.format) || desc.maxAttachedPackets == 0)
        return 0;
    std::lock_guard lock(m_mutex);
    const VoiceHandle h = allocate();
    if (!h)
        return 0;
    Voice& v = *lookup(h);
    v.stream = true;
    v.caps = desc.flags & ~(kCapsCtrl3D | kCapsMixIn); // streams are 2D (as the game uses them)
    v.format = desc.format;
    v.maxPackets = desc.maxAttachedPackets;
    v.headroom = (v.caps & kCapsNoHeadroom) ? 0 : kDefaultHeadroom;
    v.input.clear();
    if (desc.mixBins.empty() || !assignMixBins(v, desc.mixBins))
        applyDefaultBins(v);
    return h;
}

void Mixer::release(VoiceHandle h) {
    std::shared_ptr<const PcmBuffer> keep; // freed outside the lock
    std::lock_guard lock(m_mutex);
    Voice* v = lookup(h);
    if (!v)
        return;
    for (auto& p : v->packets)
        if (p.status)
            p.status->store(kPacketFlushed);
    keep = std::move(v->data);
    v->packets.clear();
    v->active = false;
}

bool Mixer::setMixBinHeadroom(std::uint32_t bin, std::uint32_t headroom) {
    if (bin >= mixbin::kCount)
        return false;
    std::lock_guard lock(m_mutex);
    m_binHeadroom[bin] = headroom;
    return true;
}

std::uint32_t Mixer::mixBinHeadroom(std::uint32_t bin) const {
    std::lock_guard lock(m_mutex);
    return bin < mixbin::kCount ? m_binHeadroom[bin] : 0;
}

void Mixer::setListenerPosition(const Vec3& position, Apply apply) {
    std::lock_guard lock(m_mutex);
    m_pendingListener.position = position;
    if (apply == Apply::Immediate)
        m_listener.position = position;
}

void Mixer::setListenerVelocity(const Vec3& velocity, Apply apply) {
    std::lock_guard lock(m_mutex);
    m_pendingListener.velocity = velocity;
    if (apply == Apply::Immediate)
        m_listener.velocity = velocity;
}

void Mixer::setListenerOrientation(const Vec3& front, const Vec3& top, Apply apply) {
    std::lock_guard lock(m_mutex);
    m_pendingListener.front = front;
    m_pendingListener.top = top;
    if (apply == Apply::Immediate) {
        m_listener.front = front;
        m_listener.top = top;
    }
}

void Mixer::setDistanceFactor(float factor, Apply apply) {
    std::lock_guard lock(m_mutex);
    m_pendingListener.distanceFactor = factor;
    if (apply == Apply::Immediate)
        m_listener.distanceFactor = factor;
}

void Mixer::setRolloffFactor(float factor, Apply apply) {
    std::lock_guard lock(m_mutex);
    m_pendingListener.rolloffFactor = factor;
    if (apply == Apply::Immediate)
        m_listener.rolloffFactor = factor;
}

void Mixer::setDopplerFactor(float factor, Apply apply) {
    std::lock_guard lock(m_mutex);
    m_pendingListener.dopplerFactor = factor;
    if (apply == Apply::Immediate)
        m_listener.dopplerFactor = factor;
}

void Mixer::commitDeferredSettings() {
    std::lock_guard lock(m_mutex);
    m_listener = m_pendingListener;
    for (auto& slot : m_voices) {
        if (slot && slot->active && slot->pendingDirty) {
            slot->settings = slot->pending;
            slot->pendingDirty = false;
        }
    }
}

ds3d::Listener Mixer::listener() const {
    std::lock_guard lock(m_mutex);
    return m_listener;
}

bool Mixer::setFormat(VoiceHandle h, const WaveFormat& format) {
    if (!isPlayableFormat(format))
        return false;
    std::lock_guard lock(m_mutex);
    Voice* v = lookup(h);
    if (!v || v->isMixIn())
        return false;
    v->format = format;
    return true;
}

bool Mixer::setVolume(VoiceHandle h, std::int32_t millibels) {
    std::lock_guard lock(m_mutex);
    Voice* v = lookup(h);
    if (!v)
        return false;
    v->volume = millibels; // DSOUND 0x2925ee stores it unchecked
    return true;
}

// DSOUND 0x29260a: stored unchecked (the XDK documents 0..10000).
bool Mixer::setHeadroom(VoiceHandle h, std::uint32_t millibels) {
    std::lock_guard lock(m_mutex);
    Voice* v = lookup(h);
    if (!v)
        return false;
    v->headroom = millibels;
    return true;
}

// DSOUND 0x2924d3: the slots in the given order and each bin's volume; a
// voice routed into a mix-in buffer keeps the submix bin as well (last slot).
bool Mixer::assignMixBins(Voice& v, std::span<const MixBinVolume> bins) {
    if (bins.size() > mixbin::kMaxPerVoice)
        return false;
    for (const auto& b : bins)
        if (b.bin >= mixbin::kCount)
            return false;
    v.binCount = static_cast<std::uint32_t>(bins.size());
    for (std::size_t i = 0; i < bins.size(); ++i) {
        v.bins[i] = bins[i].bin;
        v.binVolume[bins[i].bin] = bins[i].volume;
    }
    if (v.output) {
        bool present = false;
        for (std::uint32_t i = 0; i < v.binCount; ++i)
            present = present || v.bins[i] == mixbin::kSubmix;
        if (!present) {
            if (v.binCount > mixbin::kMaxPerVoice - 1)
                v.binCount = mixbin::kMaxPerVoice - 1;
            v.bins[v.binCount++] = mixbin::kSubmix;
            v.binVolume[mixbin::kSubmix] = 0;
        }
    }
    return true;
}

bool Mixer::setMixBins(VoiceHandle h, std::span<const MixBinVolume> bins) {
    std::lock_guard lock(m_mutex);
    Voice* v = lookup(h);
    return v && assignMixBins(*v, bins);
}

bool Mixer::setMixBinVolumes(VoiceHandle h, std::span<const MixBinVolume> bins) {
    for (const auto& b : bins)
        if (b.bin >= mixbin::kCount)
            return false;
    std::lock_guard lock(m_mutex);
    Voice* v = lookup(h);
    if (!v)
        return false;
    for (const auto& b : bins)
        v->binVolume[b.bin] = b.volume;
    return true;
}

// DSOUND 0x2935d5 / 0x2934a2: leaving a mix-in buffer drops the last slot
// (the submix bin); entering one makes the submix bin the only slot.
bool Mixer::setOutputBuffer(VoiceHandle h, VoiceHandle mixIn) {
    std::lock_guard lock(m_mutex);
    Voice* v = lookup(h);
    if (!v || h == mixIn)
        return false;
    if (mixIn) {
        const Voice* dest = lookup(mixIn);
        if (!dest || !dest->isMixIn())
            return false;
    }
    if (v->output == mixIn)
        return true;
    if (v->output && v->binCount > 0)
        --v->binCount;
    v->output = mixIn;
    if (mixIn) {
        v->binCount = 1;
        v->bins[0] = mixbin::kSubmix;
    }
    return true;
}

bool Mixer::setMode(VoiceHandle h, ds3d::Mode mode, Apply apply) {
    std::lock_guard lock(m_mutex);
    Voice* v = lookup(h);
    if (!v || !v->is3D())
        return false;
    v->pending.mode = mode;
    if (apply == Apply::Immediate)
        v->settings.mode = mode;
    else
        v->pendingDirty = true;
    return true;
}

bool Mixer::setPosition(VoiceHandle h, const Vec3& position, Apply apply) {
    std::lock_guard lock(m_mutex);
    Voice* v = lookup(h);
    if (!v || !v->is3D())
        return false;
    v->pending.position = position;
    if (apply == Apply::Immediate)
        v->settings.position = position;
    else
        v->pendingDirty = true;
    return true;
}

bool Mixer::setVelocity(VoiceHandle h, const Vec3& velocity, Apply apply) {
    std::lock_guard lock(m_mutex);
    Voice* v = lookup(h);
    if (!v || !v->is3D())
        return false;
    v->pending.velocity = velocity;
    if (apply == Apply::Immediate)
        v->settings.velocity = velocity;
    else
        v->pendingDirty = true;
    return true;
}

bool Mixer::setMinDistance(VoiceHandle h, float distance, Apply apply) {
    std::lock_guard lock(m_mutex);
    Voice* v = lookup(h);
    if (!v || !v->is3D())
        return false;
    v->pending.minDistance = distance;
    if (apply == Apply::Immediate)
        v->settings.minDistance = distance;
    else
        v->pendingDirty = true;
    return true;
}

bool Mixer::setMaxDistance(VoiceHandle h, float distance, Apply apply) {
    std::lock_guard lock(m_mutex);
    Voice* v = lookup(h);
    if (!v || !v->is3D())
        return false;
    v->pending.maxDistance = distance;
    if (apply == Apply::Immediate)
        v->settings.maxDistance = distance;
    else
        v->pendingDirty = true;
    return true;
}

bool Mixer::setRolloffCurve(VoiceHandle h, std::span<const float> points, Apply apply) {
    std::lock_guard lock(m_mutex);
    Voice* v = lookup(h);
    if (!v || !v->is3D())
        return false;
    // The library keeps the caller's pointer (DSOUND 0x29375b); the game's
    // curve is a constant, so a copy behaves the same.
    v->pending.curve.assign(points.begin(), points.end());
    if (apply == Apply::Immediate)
        v->settings.curve = v->pending.curve;
    else
        v->pendingDirty = true;
    return true;
}

bool Mixer::pause(VoiceHandle h, std::uint32_t pause) {
    std::lock_guard lock(m_mutex);
    Voice* v = lookup(h);
    if (!v)
        return false;
    v->paused = pause == kPausePause;
    return true;
}

std::uint32_t Mixer::getStatus(VoiceHandle h) const {
    std::lock_guard lock(m_mutex);
    const Voice* v = lookup(h);
    if (!v)
        return 0;
    std::uint32_t status = 0;
    if (v->stream) {
        if (v->packets.size() < v->maxPackets)
            status |= kStreamStatusReady;
        if (!v->packets.empty())
            status |= kStreamStatusPlaying;
        if (v->paused)
            status |= kStreamStatusPaused;
        if (v->started && v->packets.empty())
            status |= kStreamStatusStarved;
        return status;
    }
    if (v->playing) {
        status |= kStatusPlaying;
        if (v->paused)
            status |= kStatusPaused;
        if (v->looping)
            status |= kStatusLooping;
    }
    return status;
}

bool Mixer::setBufferData(VoiceHandle h, std::shared_ptr<const PcmBuffer> data) {
    if (!data || data->channels < 1 || data->channels > kMaxChannels || data->sampleRate <= 0)
        return false;
    std::shared_ptr<const PcmBuffer> old; // freed outside the lock
    std::lock_guard lock(m_mutex);
    Voice* v = lookup(h);
    if (!v || v->stream || v->isMixIn())
        return false;
    old = std::move(v->data);
    v->data = std::move(data);
    v->position = 0;
    return true;
}

bool Mixer::play(VoiceHandle h, std::uint32_t flags) {
    std::lock_guard lock(m_mutex);
    Voice* v = lookup(h);
    if (!v || v->stream)
        return false;
    if (flags & kPlayFromStart)
        v->position = 0;
    v->looping = (flags & kPlayLooping) != 0;
    if (!v->playing)
        v->fresh = true;
    v->playing = true;
    return true;
}

bool Mixer::stop(VoiceHandle h) {
    std::lock_guard lock(m_mutex);
    Voice* v = lookup(h);
    if (!v || v->stream)
        return false;
    v->playing = false;
    return true;
}

std::uint64_t Mixer::position(VoiceHandle h) const {
    std::lock_guard lock(m_mutex);
    const Voice* v = lookup(h);
    return v ? v->position >> 32 : 0;
}

bool Mixer::process(VoiceHandle h, std::span<const std::byte> packet, std::shared_ptr<PacketStatus> status) {
    std::lock_guard lock(m_mutex);
    Voice* v = lookup(h);
    if (!v || !v->stream || v->packets.size() >= v->maxPackets)
        return false;
    Voice::Packet p;
    if (!decodeAppend(v->format, packet, p.samples))
        return false;
    p.channels = v->format.channels;
    p.frames = p.samples.size() / static_cast<std::size_t>(p.channels);
    p.status = std::move(status);
    if (p.status)
        p.status->store(kPacketPending);
    if (v->packets.empty() && !v->started)
        v->fresh = true;
    v->packets.push_back(std::move(p));
    v->started = true;
    return true;
}

bool Mixer::flush(VoiceHandle h) {
    std::lock_guard lock(m_mutex);
    Voice* v = lookup(h);
    if (!v || !v->stream)
        return false;
    for (auto& p : v->packets)
        if (p.status)
            p.status->store(kPacketFlushed);
    v->packets.clear();
    v->position = 0;
    v->started = false;
    return true;
}

bool Mixer::discontinuity(VoiceHandle h) {
    std::lock_guard lock(m_mutex);
    const Voice* v = lookup(h);
    return v && v->stream;
}

int Mixer::activeVoices() const {
    std::lock_guard lock(m_mutex);
    int n = 0;
    for (const auto& slot : m_voices) {
        if (!slot || !slot->active)
            continue;
        const Voice& v = *slot;
        if (v.stream ? !v.packets.empty() && !v.paused : v.playing && !v.paused && v.data)
            ++n;
    }
    return n;
}

// The gains of one voice for this block (DSOUND 0x296fc9): per channel, the
// slots of its share of the bins, each at volume - headroom + the bin's
// volume, plus for 3D voices (unless their mode is Disable) the distance
// attenuation and, on the 3D bins, the pan.
void Mixer::computeGains(Voice& v, const ds3d::Listener& listener) {
    const int channels = std::min(v.channels(), kMaxChannels);
    const std::int64_t level = static_cast<std::int64_t>(v.volume) - static_cast<std::int64_t>(v.headroom);
    const bool threeD = v.is3D() && v.settings.mode != ds3d::Mode::Disable;
    std::int32_t base = 0;
    std::array<std::int32_t, 4> pan{};
    std::int32_t doppler = 0;
    if (threeD) {
        ds3d::Source s;
        s.position = v.settings.position;
        s.velocity = v.settings.velocity;
        s.minDistance = v.settings.minDistance;
        s.maxDistance = v.settings.maxDistance;
        s.mode = v.settings.mode;
        s.rolloffCurve = v.settings.curve;
        s.muteAtMaxDistance = (v.caps & kCapsMute3DAtMaxDistance) != 0;
        const ds3d::Result r = ds3d::calculate(listener, s);
        base = r.distanceMillibels;
        pan = r.panMillibels;
        doppler = r.dopplerPitch;
    }

    int sourceRate = kSampleRate;
    if (!v.isMixIn())
        sourceRate =
            v.stream ? static_cast<int>(v.format.samplesPerSec) : (v.data ? v.data->sampleRate : kSampleRate);
    v.rate = static_cast<double>(sourceRate) / kSampleRate;
    if (doppler != 0 && !v.isMixIn()) {
        // The voice's pitch in 1/4096 octave plus the doppler shift, held to
        // a signed 16-bit pitch (inferred: the MCPX pitch register; the
        // library's -32767 "at the speed of sound" ends up at the bottom).
        const double pitch = 4096.0 * libm::log2(v.rate) + static_cast<double>(doppler);
        v.rate = libm::exp2(std::clamp(pitch, -32768.0, 32767.0) / 4096.0);
    }

    for (auto& g : v.gain)
        g.fill(0.0f);
    if (channels <= 0)
        return;
    const std::uint32_t perChannel = v.binCount / static_cast<std::uint32_t>(channels);
    for (int c = 0; c < channels; ++c) {
        for (std::uint32_t s = c * perChannel; s < (c + 1) * perChannel; ++s) {
            const std::uint32_t bin = v.bins[s];
            const int target = targetOf(bin);
            if (target < 0)
                continue; // I3DL2 and effect sends: stored, not rendered
            std::int64_t l = level + v.binVolume[bin];
            if (threeD) {
                // DSOUND 0x296fc9 sums the 3D terms of the centre and 3D bins
                // in 32 bits and keeps the sum only when it is negative
                // (else 0); the other bins get the distance term as it is.
                const auto panned = [base](std::int32_t panTerm) -> std::int64_t {
                    const auto sum = static_cast<std::int32_t>(static_cast<std::uint32_t>(base) +
                                                               static_cast<std::uint32_t>(panTerm));
                    return sum < 0 ? sum : 0;
                };
                if (bin == mixbin::kFrontCenter)
                    // Open: DSOUND 0x29546e feeds the centre of a voice whose
                    // fifth bin is the centre from tables over +-45 degrees
                    // of azimuth and elevation; not ported, so silent.
                    l += panned(kMinMillibels);
                else if (bin >= mixbin::k3DFrontLeft && bin <= mixbin::k3DBackRight)
                    l += panned(pan[bin - mixbin::k3DFrontLeft]);
                else
                    l += base;
            }
            v.gain[static_cast<std::size_t>(c)][static_cast<std::size_t>(target)] += millibelsToGain(l);
        }
    }
}

void Mixer::renderVoice(Voice& v, int frames, float* speakers) {
    const int channels = std::min(v.channels(), kMaxChannels);
    if (channels <= 0)
        return;
    float* submix = nullptr;
    if (v.output) {
        Voice* dest = lookup(v.output);
        if (dest && dest->isMixIn() && dest->input.size() == static_cast<std::size_t>(frames))
            submix = dest->input.data();
    }
    if (v.fresh) {
        v.lastGain = v.gain;
        v.fresh = false;
    }
    std::array<std::array<float, kTargets>, kMaxChannels> cur = v.lastGain;
    std::array<std::array<float, kTargets>, kMaxChannels> step{};
    const float invFrames = 1.0f / static_cast<float>(frames);
    for (int c = 0; c < channels; ++c)
        for (int t = 0; t < kTargets; ++t)
            step[c][t] = (v.gain[c][t] - v.lastGain[c][t]) * invFrames;
    v.lastGain = v.gain;

    // The source frames of this block, at the output rate.
    m_scratch.assign(static_cast<std::size_t>(frames) * channels, 0.0f);
    float* src = m_scratch.data();
    int produced = 0;
    if (v.isMixIn()) {
        std::copy(v.input.begin(), v.input.end(), src);
        produced = frames;
    } else if (!v.stream) {
        const PcmBuffer& data = *v.data;
        const std::size_t length = data.frames();
        if (length == 0) {
            v.playing = false;
            return;
        }
        const std::uint64_t end = static_cast<std::uint64_t>(length) << 32;
        const auto step32 = static_cast<std::uint64_t>(v.rate * kFixedOne);
        for (; produced < frames; ++produced) {
            if (v.position >= end) {
                if (!v.looping) {
                    v.playing = false;
                    v.position = 0;
                    break;
                }
                v.position %= end;
            }
            const auto idx = static_cast<std::size_t>(v.position >> 32);
            std::size_t next = idx + 1;
            if (next >= length)
                next = v.looping ? 0 : idx;
            const float frac = static_cast<float>(v.position & 0xFFFFFFFFu) * (1.0f / 4294967296.0f);
            const std::int16_t* a = data.samples.data() + idx * channels;
            const std::int16_t* b = data.samples.data() + next * channels;
            for (int c = 0; c < channels; ++c)
                src[produced * channels + c] = (a[c] + (b[c] - a[c]) * frac) * kSampleScale;
            v.position += step32;
        }
    } else {
        const auto step32 = static_cast<std::uint64_t>(v.rate * kFixedOne);
        for (; produced < frames; ++produced) {
            // Packets that have played complete in order.
            while (!v.packets.empty() && (v.position >> 32) >= v.packets.front().frames) {
                v.position -= static_cast<std::uint64_t>(v.packets.front().frames) << 32;
                if (v.packets.front().status)
                    v.packets.front().status->store(kPacketSuccess);
                v.packets.pop_front();
            }
            if (v.packets.empty()) {
                v.position = 0; // starved
                break;
            }
            const Voice::Packet& p = v.packets.front();
            const auto idx = static_cast<std::size_t>(v.position >> 32);
            // A packet keeps the channel count it was decoded with; channels
            // it does not have are silent.
            const std::int16_t* a = p.samples.data() + idx * static_cast<std::size_t>(p.channels);
            const std::int16_t* b = a;
            int bChannels = p.channels;
            if (idx + 1 < p.frames) {
                b = a + p.channels;
            } else if (v.packets.size() > 1 && v.packets[1].frames > 0) {
                b = v.packets[1].samples.data();
                bChannels = v.packets[1].channels;
            }
            const float frac = static_cast<float>(v.position & 0xFFFFFFFFu) * (1.0f / 4294967296.0f);
            for (int c = 0; c < channels; ++c) {
                const int sa = c < p.channels ? a[c] : 0;
                const int sb = c < bChannels ? b[c] : 0;
                src[produced * channels + c] = (sa + (sb - sa) * frac) * kSampleScale;
            }
            v.position += step32;
        }
        // A packet that ended exactly at the block's end completes now.
        while (!v.packets.empty() && (v.position >> 32) >= v.packets.front().frames) {
            v.position -= static_cast<std::uint64_t>(v.packets.front().frames) << 32;
            if (v.packets.front().status)
                v.packets.front().status->store(kPacketSuccess);
            v.packets.pop_front();
        }
    }

    for (int i = 0; i < produced; ++i) {
        float* out = speakers + i * kSpeakers;
        for (int c = 0; c < channels; ++c) {
            const float s = src[i * channels + c];
            auto& g = cur[c];
            const auto& d = step[c];
            for (int t = 0; t < kSpeakers; ++t) {
                g[t] += d[t];
                out[t] += s * g[t];
            }
            g[kSubmixTarget] += d[kSubmixTarget];
            if (submix)
                submix[i] += s * g[kSubmixTarget];
        }
    }
}

void Mixer::mix(float* out, int frames, OutputLayout layout) {
    std::lock_guard lock(m_mutex);
    const int outChannels = outputChannels(layout);
    if (frames <= 0)
        return;
    std::memset(out, 0, sizeof(float) * static_cast<std::size_t>(frames) * outChannels);
    m_speakers.assign(static_cast<std::size_t>(frames) * kSpeakers, 0.0f);

    // Mix-in buffers collect this block's input first.
    for (auto& slot : m_voices)
        if (slot && slot->active && slot->isMixIn())
            slot->input.assign(static_cast<std::size_t>(frames), 0.0f);

    for (int pass = 0; pass < 2; ++pass) {
        for (auto& slot : m_voices) {
            if (!slot || !slot->active)
                continue;
            Voice& v = *slot;
            if (v.isMixIn() != (pass == 1))
                continue;
            const bool sounding = v.isMixIn() || (v.stream ? !v.packets.empty() : v.playing && v.data);
            if (!sounding || v.paused)
                continue;
            computeGains(v, m_listener);
            renderVoice(v, frames, m_speakers.data());
        }
    }

    const float* sp = m_speakers.data();
    if (layout == OutputLayout::Surround51) {
        for (int i = 0; i < frames * kSpeakers; ++i)
            out[i] = std::clamp(sp[i], -1.0f, 1.0f);
        return;
    }
    // Stereo: the ITU downmix; the LFE channel is left out (inferred: the
    // game sends LFE-only sounds to the front pair itself when the console
    // has no digital output, MA 0x1832a0).
    for (int i = 0; i < frames; ++i) {
        const float* s = sp + i * kSpeakers;
        const float l = s[0] + kDownmix * (s[2] + s[4]);
        const float r = s[1] + kDownmix * (s[2] + s[5]);
        out[i * 2] = std::clamp(l, -1.0f, 1.0f);
        out[i * 2 + 1] = std::clamp(r, -1.0f, 1.0f);
    }
}

} // namespace ma::audio
