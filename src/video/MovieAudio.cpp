#include "video/MovieAudio.h"

#include "core/Log.h"

#include <algorithm>
#include <array>
#include <format>

namespace ma::video {
namespace {

constexpr std::array<std::array<Speaker, 2>, 4> kMovie51Bins = {{
    {Speaker::FrontLeft, Speaker::FrontRight},
    {Speaker::Center, Speaker::Center},
    {Speaker::LowFrequency, Speaker::LowFrequency},
    {Speaker::BackLeft, Speaker::BackRight},
}};
constexpr int kMovie51BinCount[4] = {2, 1, 1, 2};

constexpr Speaker kFrontPair[2] = {Speaker::FrontLeft, Speaker::FrontRight};

bool fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
    return false;
}

} // namespace

std::span<const Speaker> movie51MixBins(int track) {
    // MA 0x00206eb0 BinkMovie::SetupAudioTracks, AudioType 5.1: the mix
    // bins it passes to BinkSetMixBins for tracks 0 to 3 ({0, 1}, {2}, {3},
    // {4, 5} in DSMIXBIN numbering).
    if (track < 0 || track >= 4)
        return {};
    const auto& bins = kMovie51Bins[static_cast<std::size_t>(track)];
    return {bins.data(), static_cast<std::size_t>(kMovie51BinCount[track])};
}

void mixTo51(std::span<const TrackMix> tracks, std::size_t frames, std::span<float> out) {
    frames = std::min(frames, out.size() / kSpeakerCount);
    std::fill(out.begin(), out.begin() + static_cast<std::ptrdiff_t>(frames * kSpeakerCount), 0.0f);
    for (const TrackMix& t : tracks) {
        if (t.channels <= 0 || t.bins.empty())
            continue;
        const auto ch = static_cast<std::size_t>(t.channels);
        const std::size_t n = std::min(frames, t.samples.size() / ch);
        for (std::size_t f = 0; f < n; ++f) {
            const float* in = t.samples.data() + f * ch;
            float* o = out.data() + f * kSpeakerCount;
            for (std::size_t b = 0; b < t.bins.size(); ++b)
                o[static_cast<int>(t.bins[b])] += in[b % ch] * t.gain;
        }
    }
}

void interleave51(std::span<const float> track0, std::span<const float> track1, std::span<const float> track2,
                  std::span<const float> track3, std::size_t frames, std::span<float> out) {
    const TrackMix tracks[4] = {
        {track0, 2, movie51MixBins(0)},
        {track1, 1, movie51MixBins(1)},
        {track2, 1, movie51MixBins(2)},
        {track3, 2, movie51MixBins(3)},
    };
    mixTo51(tracks, frames, out);
}

std::shared_ptr<MovieAudio> MovieAudio::open(std::shared_ptr<const RandomAccessFile> file,
                                             std::shared_ptr<const BinkFile> bink,
                                             std::span<const std::uint32_t> trackIds, std::uint32_t fpsNum,
                                             std::uint32_t fpsDen, std::string* error) {
    if (!file || !bink) {
        fail(error, "no file");
        return nullptr;
    }
    if (trackIds.empty()) {
        fail(error, "no audio track selected");
        return nullptr;
    }
    std::shared_ptr<MovieAudio> audio(new MovieAudio());
    audio->m_file = std::move(file);
    audio->m_bink = std::move(bink);
    audio->m_fpsNum = fpsNum ? fpsNum : 1;
    audio->m_fpsDen = fpsDen ? fpsDen : 1;
    const auto& list = audio->m_bink->audioTracks();
    for (std::uint32_t id : trackIds) {
        const auto it = std::ranges::find(list, id, &BinkAudioTrack::id);
        if (it == list.end()) {
            fail(error, std::format("no audio track with id {}", id));
            return nullptr;
        }
        Track t;
        t.index = static_cast<int>(it - list.begin());
        t.id = id;
        std::string err;
        if (!t.decoder.init(it->sampleRate, it->flags, audio->m_bink->revision(), &err)) {
            fail(error, std::format("audio track {}: {}", id, err));
            return nullptr;
        }
        t.channels = t.decoder.channels();
        if (audio->m_rate == 0)
            audio->m_rate = it->sampleRate;
        else if (audio->m_rate != it->sampleRate) {
            fail(error, std::format("audio track {} has {} Hz where the first has {} Hz", id, it->sampleRate,
                                    audio->m_rate));
            return nullptr;
        }
        audio->m_tracks.push_back(std::move(t));
    }
    const bool game51 = audio->m_tracks.size() == 4;
    for (std::size_t i = 0; i < audio->m_tracks.size(); ++i) {
        Track& t = audio->m_tracks[i];
        const std::span<const Speaker> bins = game51 ? movie51MixBins(static_cast<int>(i)) : kFrontPair;
        t.bins.assign(bins.begin(), bins.end());
    }
    return audio;
}

MovieAudio::~MovieAudio() = default;

int MovieAudio::channels(int track) const {
    return track >= 0 && track < trackCount() ? m_tracks[static_cast<std::size_t>(track)].channels : 0;
}

std::uint32_t MovieAudio::trackId(int track) const {
    return track >= 0 && track < trackCount() ? m_tracks[static_cast<std::size_t>(track)].id : 0;
}

int MovieAudio::totalChannels() const {
    int n = 0;
    for (const Track& t : m_tracks)
        n += t.channels;
    return n;
}

void MovieAudio::setMixBins(int track, std::span<const Speaker> bins) {
    std::scoped_lock lock(m_mutex);
    if (track >= 0 && track < trackCount())
        m_tracks[static_cast<std::size_t>(track)].bins.assign(bins.begin(), bins.end());
}

// MA 0x002ccae0 (Bink's DirectSound voice update) with the volume callback
// at 0x002cd030: the volume, clamped to 32767, indexes a 128-entry table of
// 20 log10(i / 127) dB by volume * 127 / 32767 (an integer division).
float binkVolumeGain(int binkVolume) {
    const int volume = std::clamp(binkVolume, 0, 32767);
    const int step = volume * 127 / 32767; // step 0, -100 dB: silence
    return static_cast<float>(step) / 127.0f;
}

void MovieAudio::setVolume(int track, int binkVolume) {
    std::scoped_lock lock(m_mutex);
    if (track >= 0 && track < trackCount())
        m_tracks[static_cast<std::size_t>(track)].gain = binkVolumeGain(binkVolume);
}

// Decodes the audio of the next Bink frame into the tracks' FIFOs. False
// when there is none (the end, not looping).
bool MovieAudio::demuxNext() {
    if (m_demuxEnded)
        return false;
    const std::uint32_t frameCount = m_bink->frameCount();
    if (m_nextFrame >= frameCount) {
        if (!m_loop || frameCount == 0) {
            m_demuxEnded = true;
            return false;
        }
        // Looping starts the sound over with fresh decoders (inferred).
        m_nextFrame = 0;
        for (Track& t : m_tracks)
            t.decoder.flush();
    }
    const std::uint32_t frame = m_nextFrame++;
    std::string err;
    if (!m_bink->readFrame(*m_file, frame, m_frameData, &err) ||
        !m_bink->splitFrame(m_frameData, m_packets, &err)) {
        if (m_errors++ < 8)
            log::warn("video: movie audio, frame {}: {}", frame, err);
        return true;
    }
    for (Track& t : m_tracks) {
        const std::span<const std::byte> packet = m_packets.audio[static_cast<std::size_t>(t.index)];
        if (packet.empty())
            continue;
        m_decoded.clear();
        if (!t.decoder.decodePacket(packet, m_decoded, &err) && m_errors++ < 8)
            log::warn("video: movie audio, frame {} track {}: {}", frame, t.id, err);
        // The last packet of a movie may decode its last block past the
        // samples it announces; only the announced ones are played
        // (inferred from the data: in every retail movie the announced
        // samples add up to the pictures' duration).
        const auto ch = static_cast<std::size_t>(t.channels);
        std::size_t frames = m_decoded.size() / ch;
        const std::size_t announced = binkAudioPacketSamples(packet, t.channels);
        if (announced > 0 && announced < frames)
            frames = announced;
        std::size_t first = 0;
        if (t.skip) {
            first = static_cast<std::size_t>(std::min<std::uint64_t>(t.skip, frames));
            t.skip -= first;
        }
        t.fifo.insert(t.fifo.end(), m_decoded.begin() + static_cast<std::ptrdiff_t>(first * ch),
                      m_decoded.begin() + static_cast<std::ptrdiff_t>(frames * ch));
    }
    return true;
}

// Decodes until every track holds `frames` sample frames or the sound ends;
// returns how many can be read.
std::size_t MovieAudio::prepare(std::size_t frames) {
    const auto minBuffered = [this] {
        std::size_t n = SIZE_MAX;
        for (const Track& t : m_tracks)
            n = std::min(n, t.buffered());
        return n;
    };
    // A whole pass over the movie that adds nothing to the shortest track
    // means a track yields no sound (damaged or missing packets): the sound
    // ends there, where a looping movie would otherwise be demuxed forever.
    const std::uint32_t frameCount = m_bink->frameCount();
    std::size_t have = minBuffered();
    std::uint32_t idle = 0;
    while (have < frames && demuxNext()) {
        const std::size_t now = minBuffered();
        if (now > have) {
            have = now;
            idle = 0;
        } else if (++idle >= frameCount) {
            if (m_errors++ < 8)
                log::warn("video: movie audio: a track gave no sound for a whole pass; it ends");
            m_demuxEnded = true;
        }
    }
    std::size_t avail = minBuffered();
    if (m_demuxEnded) {
        // The tracks may end a little apart: the shorter ones go silent.
        avail = 0;
        for (const Track& t : m_tracks)
            avail = std::max(avail, t.buffered());
    }
    return std::min(avail, frames);
}

void MovieAudio::consume(Track& t, std::size_t frames) {
    t.head += std::min(frames, t.buffered()) * static_cast<std::size_t>(t.channels);
    if (t.head == t.fifo.size()) {
        t.fifo.clear();
        t.head = 0;
    } else if (t.head > (1u << 16)) {
        t.fifo.erase(t.fifo.begin(), t.fifo.begin() + static_cast<std::ptrdiff_t>(t.head));
        t.head = 0;
    }
}

std::size_t MovieAudio::read(std::span<float> out, std::size_t frames) {
    std::scoped_lock lock(m_mutex);
    frames = std::min(frames, out.size() / kSpeakerCount);
    std::fill(out.begin(), out.end(), 0.0f);
    if (m_paused || m_tracks.empty())
        return 0;
    const std::size_t n = prepare(frames);
    m_mixes.resize(m_tracks.size());
    for (std::size_t i = 0; i < m_tracks.size(); ++i) {
        const Track& t = m_tracks[i];
        const std::size_t have = std::min(n, t.buffered()) * static_cast<std::size_t>(t.channels);
        m_mixes[i] = {std::span(t.fifo).subspan(t.head, have), t.channels, t.bins, t.gain};
    }
    mixTo51(m_mixes, n, out);
    for (Track& t : m_tracks)
        consume(t, n);
    m_position += n;
    return n;
}

std::size_t MovieAudio::readTracks(std::span<float> out, std::size_t frames) {
    std::scoped_lock lock(m_mutex);
    const auto total = static_cast<std::size_t>(totalChannels());
    frames = total ? std::min(frames, out.size() / total) : 0;
    std::fill(out.begin(), out.end(), 0.0f);
    if (m_paused || m_tracks.empty())
        return 0;
    const std::size_t n = prepare(frames);
    std::size_t first = 0;
    for (Track& t : m_tracks) {
        const auto ch = static_cast<std::size_t>(t.channels);
        const std::size_t have = std::min(n, t.buffered());
        for (std::size_t f = 0; f < have; ++f)
            for (std::size_t c = 0; c < ch; ++c)
                out[f * total + first + c] = t.fifo[t.head + f * ch + c];
        consume(t, n);
        first += ch;
    }
    m_position += n;
    return n;
}

std::uint64_t MovieAudio::position() const {
    std::scoped_lock lock(m_mutex);
    return m_position;
}

double MovieAudio::positionSeconds() const {
    std::scoped_lock lock(m_mutex);
    return m_rate ? static_cast<double>(m_position) / m_rate : 0.0;
}

bool MovieAudio::finished() const {
    std::scoped_lock lock(m_mutex);
    if (!m_demuxEnded)
        return false;
    for (const Track& t : m_tracks)
        if (t.buffered())
            return false;
    return true;
}

void MovieAudio::setPaused(bool paused) {
    std::scoped_lock lock(m_mutex);
    m_paused = paused;
}

bool MovieAudio::paused() const {
    std::scoped_lock lock(m_mutex);
    return m_paused;
}

void MovieAudio::setLooping(bool loop) {
    std::scoped_lock lock(m_mutex);
    m_loop = loop;
    if (loop && m_demuxEnded) {
        // Ended already: go on with the next pass.
        m_demuxEnded = false;
    }
}

// Fills the tracks' starts[] up to Bink frame `upToFrame` (inclusive, when
// it exists) from the packets' size fields: per frame and track a u32
// packet size, then the packet, whose first u32 is the decoded size.
bool MovieAudio::scanStarts(std::uint32_t upToFrame) {
    const auto& frames = m_bink->frames();
    const std::size_t trackTotal = m_bink->audioTracks().size();
    upToFrame = std::min<std::uint32_t>(upToFrame, m_bink->frameCount());
    for (Track& t : m_tracks)
        if (t.starts.empty())
            t.starts.push_back(0);
    std::vector<std::uint32_t> announced(trackTotal);
    while (m_tracks.front().starts.size() <= upToFrame) {
        const std::size_t k = m_tracks.front().starts.size() - 1; // the frame to scan
        const BinkFrameEntry& e = frames[k];
        std::uint64_t at = e.offset;
        const std::uint64_t end = static_cast<std::uint64_t>(e.offset) + e.size;
        for (std::size_t i = 0; i < trackTotal; ++i) {
            std::byte word[4];
            announced[i] = 0;
            if (at + 4 > end || !m_file->readExact(at, word))
                return false;
            const std::uint32_t size = loadLE<std::uint32_t>(word);
            if (size >= 4 && at + 8 <= end && m_file->readExact(at + 4, word))
                announced[i] = loadLE<std::uint32_t>(word);
            at += 4ull + size;
        }
        for (Track& t : m_tracks) {
            const std::uint64_t samples =
                announced[static_cast<std::size_t>(t.index)] / (2u * static_cast<std::uint32_t>(t.channels));
            t.starts.push_back(t.starts.back() + samples);
        }
    }
    return true;
}

void MovieAudio::seek(std::uint32_t frame) {
    std::scoped_lock lock(m_mutex);
    if (m_tracks.empty())
        return;
    frame = std::min(frame, m_bink->frameCount());
    const std::uint64_t target =
        static_cast<std::uint64_t>(frame) * m_fpsDen * static_cast<std::uint64_t>(m_rate) / m_fpsNum;
    for (Track& t : m_tracks) {
        t.fifo.clear();
        t.head = 0;
        t.skip = 0;
        t.decoder.flush();
    }
    m_nextFrame = 0;
    m_demuxEnded = false;
    m_position = target;
    if (frame == 0)
        return;
    // The last Bink frame whose packets start at or before the target (by
    // the first track: a file's tracks announce the same lengths).
    std::uint32_t k = 0;
    while (k < m_bink->frameCount()) {
        if (m_tracks.front().starts.size() <= k + 1u && !scanStarts(k + 1))
            break;
        if (m_tracks.front().starts.size() <= k + 1u || m_tracks.front().starts[k + 1] > target)
            break;
        ++k;
    }
    m_nextFrame = k;
    for (Track& t : m_tracks) {
        const std::uint64_t start = k < t.starts.size() ? t.starts[k] : 0;
        t.skip = target > start ? target - start : 0;
    }
}

} // namespace ma::video
