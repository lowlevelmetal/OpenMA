// Tests on the retail movies (OPENMA_GAME_DATA, a folder of the disc's
// files): the loose movies under Movie\ and the ones inside movies.mgf.
//
//   RetailBink.EveryMovieDecodes  every frame and every audio packet of
//                                 every movie decodes without error
//   RetailBink.MatchesFFmpeg      the first 120 frames and all of track 0's
//                                 sound are bit-identical to FFmpeg's
//                                 decoders (needs ffmpeg; OPENMA_FFMPEG names
//                                 another executable than the one in PATH)
//   RetailBink.SurvivesDamagedPackets  damaged copies of real packets
//                                 decode or fail cleanly
//   RetailBink.PlaysTheIntro      the movie player on MAIntro.bik
//
// The FFmpeg comparison runs `ffmpeg -cpuflags 0` (its C code paths): FFmpeg
// does the audio transform in float with hand-written SIMD by default,
// whose different operation order changes the last bits. Against that
// default the test bounds the difference instead (kSimdBound).

#include "TestData.h"
#include "core/File.h"
#include "core/StringUtil.h"
#include "video/BinkAudio.h"
#include "video/BinkFile.h"
#include "video/BinkVideo.h"
#include "video/Movie.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <format>
#include <mutex>
#include <random>
#include <thread>

#ifdef _WIN32
#define OPENMA_POPEN _popen
#define OPENMA_PCLOSE _pclose
#define OPENMA_POPEN_READ "rb"
#else
#define OPENMA_POPEN popen
#define OPENMA_PCLOSE pclose
#define OPENMA_POPEN_READ "r" // glibc refuses "rb"
#endif

using namespace ma;
using namespace ma::video;

namespace {

struct RetailMovie {
    std::string name;
    std::shared_ptr<const RandomAccessFile> file;
    std::filesystem::path path; // the loose file, empty inside movies.mgf
    bool loose = false;
};

// The movies inside an archive. TODO(vfs): read movies.mgf through the
// archive reader once it lands; until then the movies are found by their
// headers, which works because the archive stores them uncompressed.
void findEmbedded(const std::filesystem::path& archive, std::vector<RetailMovie>& out) {
    std::shared_ptr<const RandomAccessFile> mgf = OsFile::open(archive);
    if (!mgf)
        return;
    const std::vector<std::byte> data = mgf->readAll();
    std::size_t at = 0;
    while (at + BinkFile::kFixedHeaderSize <= data.size()) {
        const auto* hit = static_cast<const std::byte*>(std::memchr(data.data() + at, 'B', data.size() - at));
        if (!hit)
            break;
        at = static_cast<std::size_t>(hit - data.data());
        const auto rest = std::span(data).subspan(at);
        if (rest.size() >= 3 && rest[1] == std::byte{'I'} && rest[2] == std::byte{'K'}) {
            const auto bink = BinkFile::parse(rest);
            if (bink && bink->fileSize() <= rest.size()) {
                out.push_back({std::format("movies.mgf@{:#x}", at),
                               std::make_shared<SubFile>(mgf, at, bink->fileSize()),
                               {},
                               false});
                at += bink->fileSize();
                continue;
            }
        }
        ++at;
    }
}

const std::vector<RetailMovie>& retailMovies() {
    static const std::vector<RetailMovie> movies = [] {
        std::vector<RetailMovie> list;
        const auto* data = test::gameData();
        if (!data || data->isImage)
            return list;
        std::error_code ec;
        for (const auto& top : std::filesystem::directory_iterator(data->path, ec)) {
            const std::string name = str::fromPath(top.path().filename());
            if (str::iequals(name, "Movie") && top.is_directory(ec)) {
                for (const auto& e : std::filesystem::recursive_directory_iterator(top.path(), ec)) {
                    if (e.is_regular_file(ec) && str::iendsWith(str::fromPath(e.path().filename()), ".bik")) {
                        std::shared_ptr<const RandomAccessFile> f = OsFile::open(e.path());
                        if (f)
                            list.push_back(
                                {str::fromPath(std::filesystem::relative(e.path(), data->path, ec)),
                                 std::move(f), e.path(), true});
                    }
                }
            } else if (str::iequals(name, "movies.mgf")) {
                findEmbedded(top.path(), list);
            }
        }
        std::ranges::sort(list, {}, &RetailMovie::name);
        return list;
    }();
    return movies;
}

#define REQUIRE_RETAIL_MOVIES()                                                                              \
    do {                                                                                                     \
        MA_REQUIRE_GAME_DATA();                                                                              \
        if (test::gameData()->isImage)                                                                       \
            GTEST_SKIP() << "the movie tests read a folder of the disc's files (disc images need the vfs)";  \
        ASSERT_FALSE(retailMovies().empty()) << "no .bik under Movie\\ or in movies.mgf";                    \
    } while (0)

// Runs `work(i)` for every movie on a few threads; returns the failures.
template <class Work>
std::vector<std::string> forEachMovie(Work work) {
    const auto& movies = retailMovies();
    std::atomic<std::size_t> next{0};
    std::mutex mutex;
    std::vector<std::string> failures;
    const unsigned workers = std::clamp(std::thread::hardware_concurrency(), 1u, 8u);
    std::vector<std::thread> threads;
    for (unsigned w = 0; w < workers; ++w)
        threads.emplace_back([&] {
            for (std::size_t i; (i = next++) < movies.size();) {
                std::string failure = work(movies[i]);
                if (!failure.empty()) {
                    std::scoped_lock lock(mutex);
                    failures.push_back(movies[i].name + ": " + failure);
                }
            }
        });
    for (auto& t : threads)
        t.join();
    return failures;
}

// The sound of one track as the decoder gives it, packet after packet.
class TrackStream {
public:
    TrackStream(const BinkFile& bink, const RandomAccessFile& file, int track)
        : m_bink(bink), m_file(file), m_track(static_cast<std::size_t>(track)) {
        const auto& t = bink.audioTracks()[m_track];
        m_ok = m_decoder.init(t.sampleRate, t.flags, bink.revision(), &m_error);
    }
    bool ok() const { return m_ok; }
    const std::string& error() const { return m_error; }
    int channels() const { return m_decoder.channels(); }

    std::size_t take(std::span<float> out) {
        std::size_t n = 0;
        while (n < out.size() && fill()) {
            const std::size_t k = std::min(out.size() - n, m_buf.size() - m_pos);
            std::copy_n(m_buf.begin() + static_cast<std::ptrdiff_t>(m_pos), k,
                        out.begin() + static_cast<std::ptrdiff_t>(n));
            m_pos += k;
            n += k;
        }
        return n;
    }

private:
    bool fill() {
        while (m_ok && m_pos >= m_buf.size()) {
            if (m_frame >= m_bink.frameCount())
                return false;
            m_buf.clear();
            m_pos = 0;
            std::string err;
            if (!m_bink.readFrame(m_file, m_frame, m_data, &err) ||
                !m_bink.splitFrame(m_data, m_packets, &err) ||
                (!m_packets.audio[m_track].empty() &&
                 !m_decoder.decodePacket(m_packets.audio[m_track], m_buf, &err))) {
                m_ok = false;
                m_error = std::format("frame {}: {}", m_frame, err);
            }
            ++m_frame;
        }
        return m_ok;
    }

    const BinkFile& m_bink;
    const RandomAccessFile& m_file;
    std::size_t m_track;
    BinkAudioDecoder m_decoder;
    bool m_ok = false;
    std::string m_error;
    std::uint32_t m_frame = 0;
    std::vector<std::byte> m_data;
    BinkFramePackets m_packets;
    std::vector<float> m_buf;
    std::size_t m_pos = 0;
};

class Pipe {
public:
    explicit Pipe(const std::string& command) : m_file(OPENMA_POPEN(command.c_str(), OPENMA_POPEN_READ)) {}
    ~Pipe() { close(); }
    Pipe(const Pipe&) = delete;
    Pipe& operator=(const Pipe&) = delete;
    bool open() const { return m_file != nullptr; }
    std::size_t read(void* out, std::size_t bytes) {
        std::size_t got = 0;
        while (m_file && got < bytes) {
            const std::size_t n = std::fread(static_cast<char*>(out) + got, 1, bytes - got, m_file);
            if (n == 0)
                break;
            got += n;
        }
        return got;
    }
    // The bytes left, read and dropped.
    std::uint64_t drain() {
        char buf[65536];
        std::uint64_t total = 0;
        for (std::size_t n; (n = read(buf, sizeof(buf))) > 0;)
            total += n;
        return total;
    }
    int close() {
        if (!m_file)
            return -1;
        const int status = OPENMA_PCLOSE(m_file);
        m_file = nullptr;
        return status;
    }

private:
    std::FILE* m_file;
};

std::string ffmpegExecutable() {
    const char* env = std::getenv("OPENMA_FFMPEG");
    return env && *env ? env : "ffmpeg";
}

std::string quoted(const std::filesystem::path& p) {
    return "\"" + str::fromPath(p) + "\"";
}

bool ffmpegAvailable() {
    static const bool available = [] {
        Pipe p("\"" + ffmpegExecutable() + "\" -hide_banner -version");
        if (!p.open())
            return false;
        p.drain();
        return p.close() == 0;
    }();
    return available;
}

std::string ffmpegCommand(bool cOnly, const std::filesystem::path& input, const std::string& outputArgs) {
    return std::format("\"{}\" -nostdin -hide_banner -v error {}-i {} {} -", ffmpegExecutable(),
                       cOnly ? "-cpuflags 0 " : "", quoted(input), outputArgs);
}

constexpr int kCompareFrames = 120;

// The largest difference allowed against FFmpeg's SIMD transforms: one
// 16-bit step. The DCT-III's last stage multiplies a difference of two
// transform outputs by 0.5 / sin(pi (2i + 1) / 4N), 652 for the first and
// last samples of a 2048-point block, which magnifies the SIMD code's
// different rounding there; past a movie's first block those samples are
// faded out by the overlap and the differences stay near 1e-6.
constexpr double kSimdBound = 1.0 / 32768.0;

std::string compareVideo(const RetailMovie& m, const BinkFile& bink, const std::filesystem::path& input) {
    BinkVideoDecoder dec;
    std::string err;
    if (!dec.init(bink.fourcc(), bink.videoFlags(), bink.width(), bink.height(), &err))
        return err;
    const int frames = std::min<int>(kCompareFrames, static_cast<int>(bink.frameCount()));
    Pipe ff(ffmpegCommand(
        true, input,
        std::format("-map 0:v:0 -frames:v {} -fps_mode passthrough -f rawvideo -pix_fmt yuv420p", frames)));
    if (!ff.open())
        return "cannot run ffmpeg";
    std::vector<std::byte> data;
    BinkFramePackets packets;
    YuvFrame pic;
    std::vector<std::uint8_t> ref;
    std::string failure;
    for (int i = 0; i < frames && failure.empty(); ++i) {
        if (!bink.readFrame(*m.file, static_cast<std::uint32_t>(i), data, &err) ||
            !bink.splitFrame(data, packets, &err) || !dec.decode(packets.video, &err)) {
            failure = std::format("frame {}: {}", i, err);
            break;
        }
        dec.picture(pic);
        const std::vector<std::uint8_t>* planes[3] = {&pic.y, &pic.u, &pic.v};
        for (int p = 0; p < 3 && failure.empty(); ++p) {
            ref.resize(planes[p]->size());
            if (ff.read(ref.data(), ref.size()) != ref.size())
                failure = std::format("ffmpeg gave {} frames, not {}", i, frames);
            else if (ref != *planes[p]) {
                const auto at = std::ranges::mismatch(ref, *planes[p]).in1 - ref.begin();
                failure = std::format("frame {} plane {} differs at byte {}", i, p, at);
            }
        }
    }
    const std::uint64_t extra = ff.drain();
    const int status = ff.close();
    if (failure.empty() && extra)
        failure = std::format("ffmpeg gave {} more bytes", extra);
    if (failure.empty() && status != 0)
        failure = std::format("ffmpeg failed ({})", status);
    return failure.empty() ? "" : "video: " + failure;
}

struct AudioResult {
    std::uint64_t ours = 0, theirs = 0; // samples (all channels)
    std::uint64_t differing = 0;
    double maxAbs = 0;
    double maxAbsLater = 0; // past the movie's first block
    int maxS16 = 0;
    std::string error;
};

// Compares track 0 with ffmpeg's f32le (bit for bit, and the largest
// difference) or s16le (our samples converted with floatToS16).
AudioResult compareAudio(const RetailMovie& m, const BinkFile& bink, const std::filesystem::path& input,
                         bool cOnly, bool s16) {
    AudioResult r;
    TrackStream ours(bink, *m.file, 0);
    if (!ours.ok()) {
        r.error = ours.error();
        return r;
    }
    Pipe ff(ffmpegCommand(cOnly, input, s16 ? "-map 0:a:0 -f s16le" : "-map 0:a:0 -f f32le"));
    if (!ff.open()) {
        r.error = "cannot run ffmpeg";
        return r;
    }
    constexpr std::size_t kChunk = 16384;
    std::vector<float> mine(kChunk), theirsF(kChunk);
    std::vector<std::int16_t> theirsS(kChunk);
    const std::uint64_t firstBlock = 1920u * static_cast<std::uint64_t>(ours.channels());
    for (;;) {
        const std::size_t want = kChunk;
        const std::size_t got =
            s16 ? ff.read(theirsS.data(), want * 2) / 2 : ff.read(theirsF.data(), want * 4) / 4;
        const std::size_t have = ours.take(std::span(mine).first(got));
        r.theirs += got;
        r.ours += have;
        for (std::size_t i = 0; i < std::min(got, have); ++i) {
            if (s16) {
                const int d = std::abs(floatToS16(mine[i]) - theirsS[i]);
                r.differing += d != 0;
                r.maxS16 = std::max(r.maxS16, d);
            } else {
                r.differing +=
                    std::bit_cast<std::uint32_t>(mine[i]) != std::bit_cast<std::uint32_t>(theirsF[i]);
                const double d = std::abs(mine[i] - theirsF[i]);
                r.maxAbs = std::max(r.maxAbs, d);
                if (r.theirs - got + i >= firstBlock)
                    r.maxAbsLater = std::max(r.maxAbsLater, d);
            }
        }
        if (got < want)
            break;
    }
    std::vector<float> rest(kChunk);
    for (std::size_t n; (n = ours.take(rest)) > 0;)
        r.ours += n;
    if (!ours.ok())
        r.error = ours.error();
    const int status = ff.close();
    if (r.error.empty() && status != 0)
        r.error = std::format("ffmpeg failed ({})", status);
    return r;
}

} // namespace

TEST(RetailBink, EveryMovieDecodes) {
    REQUIRE_RETAIL_MOVIES();
    std::atomic<std::uint64_t> frames{0}, loose{0}, embedded{0};
    const auto failures = forEachMovie([&](const RetailMovie& m) -> std::string {
        std::string err;
        const auto bink = BinkFile::read(*m.file, &err);
        if (!bink)
            return err;
        if (bink->fileSize() != m.file->size())
            return std::format("header size {} for a file of {}", bink->fileSize(), m.file->size());
        (m.loose ? loose : embedded)++;
        if (m.loose) {
            // census.md 2.4: every cut-scene is 640x480 with 5.1 sound in
            // four 48 kHz DCT tracks, two stereo (0 and 3) and two mono.
            if (bink->width() != 640 || bink->height() != 480 || bink->audioTracks().size() != 4)
                return std::format("{}x{} with {} tracks", bink->width(), bink->height(),
                                   bink->audioTracks().size());
            for (std::size_t t = 0; t < 4; ++t) {
                const auto& tr = bink->audioTracks()[t];
                if (tr.sampleRate != 48000 || !tr.usesDct() ||
                    tr.channels() != ((t == 0 || t == 3) ? 2 : 1) || tr.id != t)
                    return std::format("track {}: {} Hz, flags {:#x}, id {}", t, tr.sampleRate, tr.flags,
                                       tr.id);
            }
        }
        BinkVideoDecoder video;
        if (!video.init(bink->fourcc(), bink->videoFlags(), bink->width(), bink->height(), &err))
            return err;
        std::vector<BinkAudioDecoder> audio(bink->audioTracks().size());
        for (std::size_t t = 0; t < audio.size(); ++t) {
            const auto& tr = bink->audioTracks()[t];
            if (!audio[t].init(tr.sampleRate, tr.flags, bink->revision(), &err))
                return std::format("track {}: {}", t, err);
        }
        std::vector<std::uint64_t> announced(audio.size()), decoded(audio.size());
        std::vector<std::byte> data;
        BinkFramePackets packets;
        std::vector<float> samples;
        for (std::uint32_t i = 0; i < bink->frameCount(); ++i) {
            if (!bink->readFrame(*m.file, i, data, &err) || !bink->splitFrame(data, packets, &err) ||
                !video.decode(packets.video, &err))
                return std::format("frame {}: {}", i, err);
            for (std::size_t t = 0; t < audio.size(); ++t) {
                if (packets.audio[t].empty())
                    continue;
                samples.clear();
                if (!audio[t].decodePacket(packets.audio[t], samples, &err))
                    return std::format("frame {} track {}: {}", i, t, err);
                const auto ch = static_cast<std::uint64_t>(audio[t].channels());
                // A packet decodes to whole blocks: what it announces, but
                // for the movie's last packet, which may stop short of a
                // block's end.
                if (announced[t] != decoded[t])
                    return std::format("track {}: a short packet before frame {}", t, i);
                announced[t] += binkAudioPacketSamples(packets.audio[t], audio[t].channels());
                decoded[t] += samples.size() / ch;
                if (decoded[t] < announced[t])
                    return std::format("frame {} track {}: {} samples for {} announced", i, t, decoded[t],
                                       announced[t]);
            }
        }
        frames += bink->frameCount();
        return "";
    });
    for (const auto& f : failures)
        ADD_FAILURE() << f;
    std::printf("%llu movies under Movie\\, %llu in movies.mgf, %llu frames\n",
                static_cast<unsigned long long>(loose.load()),
                static_cast<unsigned long long>(embedded.load()),
                static_cast<unsigned long long>(frames.load()));
    EXPECT_GT(loose.load(), 0u);
    EXPECT_GT(embedded.load(), 0u);
}

TEST(RetailBink, MatchesFFmpeg) {
    REQUIRE_RETAIL_MOVIES();
    if (!ffmpegAvailable())
        GTEST_SKIP() << "ffmpeg not found (set OPENMA_FFMPEG to its path)";
    test::TempDir temp("video");
    std::mutex logMutex;
    double worstSimd = 0, worstSimdLater = 0;
    int worstSimdS16 = 0;
    std::uint64_t simdDiffering = 0, totalSamples = 0;
    const auto failures = forEachMovie([&](const RetailMovie& m) -> std::string {
        std::string err;
        const auto bink = BinkFile::read(*m.file, &err);
        if (!bink)
            return err;
        std::filesystem::path input = m.path;
        if (!m.loose) {
            // ffmpeg reads a movie of the archive from a copy.
            input = temp.path() / (std::format("{}.bik", std::hash<std::string>{}(m.name)));
            if (!file::writeAtomic(input, m.file->readAll()))
                return "cannot write a copy for ffmpeg";
        }
        std::string failure = compareVideo(m, *bink, input);
        if (failure.empty() && !bink->audioTracks().empty()) {
            const AudioResult c = compareAudio(m, *bink, input, true, false);
            const AudioResult cs16 = compareAudio(m, *bink, input, true, true);
            const AudioResult simd = compareAudio(m, *bink, input, false, false);
            const AudioResult simds16 = compareAudio(m, *bink, input, false, true);
            for (const AudioResult* r : {&c, &cs16, &simd, &simds16})
                if (failure.empty() && !r->error.empty())
                    failure = "audio: " + r->error;
            if (failure.empty() && (c.ours != c.theirs || c.ours == 0))
                failure = std::format("audio: {} samples, ffmpeg {}", c.ours, c.theirs);
            else if (failure.empty() && c.differing)
                failure = std::format("audio (C transforms): {} of {} samples differ, by up to {}",
                                      c.differing, c.ours, c.maxAbs);
            else if (failure.empty() && cs16.differing)
                failure = std::format("audio s16 (C transforms): {} samples differ", cs16.differing);
            else if (failure.empty() && (simd.maxAbs > kSimdBound || simds16.maxS16 > 1))
                failure = std::format("audio (SIMD transforms): differences up to {} ({} in 16 bits)",
                                      simd.maxAbs, simds16.maxS16);
            std::scoped_lock lock(logMutex);
            worstSimd = std::max(worstSimd, simd.maxAbs);
            worstSimdLater = std::max(worstSimdLater, simd.maxAbsLater);
            worstSimdS16 = std::max(worstSimdS16, simds16.maxS16);
            simdDiffering += simds16.differing;
            totalSamples += simds16.ours;
        }
        if (!m.loose) {
            std::error_code ec;
            std::filesystem::remove(input, ec);
        }
        return failure;
    });
    for (const auto& f : failures)
        ADD_FAILURE() << f;
    std::printf(
        "%zu movies bit-identical to ffmpeg -cpuflags 0 (video %d frames, audio track 0); against its "
        "SIMD transforms: largest difference %.3g (%.3g past the first block), 16-bit samples differing "
        "%llu of %llu (by up to %d)\n",
        retailMovies().size() - failures.size(), kCompareFrames, worstSimd, worstSimdLater,
        static_cast<unsigned long long>(simdDiffering), static_cast<unsigned long long>(totalSamples),
        worstSimdS16);
}

// Damaged copies of real packets (bytes changed, packets cut short) decode
// or fail cleanly, between the real ones; meant to run under the
// sanitizers too.
TEST(RetailBink, SurvivesDamagedPackets) {
    REQUIRE_RETAIL_MOVIES();
    std::mt19937 rng(2002);
    int tried = 0;
    for (const bool loose : {true, false}) {
        const auto& movies = retailMovies();
        const auto it = std::ranges::find(movies, loose, &RetailMovie::loose);
        if (it == movies.end())
            continue;
        std::string err;
        const auto bink = BinkFile::read(*it->file, &err);
        ASSERT_TRUE(bink) << it->name << ": " << err;
        BinkVideoDecoder video;
        ASSERT_TRUE(video.init(bink->fourcc(), bink->videoFlags(), bink->width(), bink->height(), &err))
            << err;
        std::vector<BinkAudioDecoder> audio(bink->audioTracks().size());
        for (std::size_t t = 0; t < audio.size(); ++t)
            ASSERT_TRUE(audio[t].init(bink->audioTracks()[t].sampleRate, bink->audioTracks()[t].flags,
                                      bink->revision(), &err))
                << err;
        std::vector<std::byte> data, damaged;
        BinkFramePackets packets;
        std::vector<float> samples;
        const auto damage = [&](std::span<const std::byte> packet) -> std::span<const std::byte> {
            damaged.assign(packet.begin(), packet.end());
            if (damaged.empty())
                return damaged;
            if (rng() % 3 == 0)
                damaged.resize(rng() % damaged.size());
            for (int k = static_cast<int>(rng() % 8); k >= 0 && !damaged.empty(); --k)
                damaged[rng() % damaged.size()] = static_cast<std::byte>(rng());
            return damaged;
        };
        const std::uint32_t frames = std::min<std::uint32_t>(bink->frameCount(), 300);
        for (std::uint32_t i = 0; i < frames; ++i) {
            ASSERT_TRUE(bink->readFrame(*it->file, i, data, &err) && bink->splitFrame(data, packets, &err))
                << err;
            for (int r = 0; r < 4; ++r) {
                (void)video.decode(damage(packets.video));
                for (std::size_t t = 0; t < audio.size(); ++t) {
                    samples.clear();
                    (void)audio[t].decodePacket(damage(packets.audio[t]), samples);
                }
                ++tried;
            }
            EXPECT_TRUE(video.decode(packets.video, &err)) << it->name << " frame " << i << ": " << err;
        }
        YuvFrame pic;
        video.picture(pic);
        EXPECT_EQ(pic.y.size(), static_cast<std::size_t>(bink->width() * bink->height()));
    }
    EXPECT_GT(tried, 0);
}

TEST(RetailBink, PlaysTheIntro) {
    REQUIRE_RETAIL_MOVIES();
    const auto& movies = retailMovies();
    const auto it = std::ranges::find_if(movies, [](const RetailMovie& m) {
        return m.loose && str::iendsWith(m.name, "MAIntro.bik") &&
               str::lower(m.name).find("ntsc") != std::string::npos;
    });
    if (it == movies.end())
        GTEST_SKIP() << "no Movie/NTSC/MAIntro.bik";
    std::string err;
    MovieOptions opt;
    opt.audioTrackIds = std::vector<std::uint32_t>{0, 1, 2, 3}; // AudioType 5.1
    auto movie = Movie::open(it->file, opt, &err);
    ASSERT_TRUE(movie) << err;
    EXPECT_EQ(movie->frameCount(), 660);
    EXPECT_EQ(movie->fpsNumerator(), 2997u);
    EXPECT_EQ(movie->fpsDenominator(), 100u);
    auto audio = movie->audio();
    ASSERT_TRUE(audio) << movie->audioError();
    EXPECT_EQ(audio->totalChannels(), 6);

    // Ten seconds in 1/60 s steps, the sound pulled alongside: the frames
    // shown follow the clock and the sound keeps up.
    std::vector<float> buf(6 * 800);
    std::uint64_t pulled = 0;
    bool audible = false;
    for (int step = 1; step <= 600; ++step) {
        ASSERT_TRUE(movie->advance(1.0 / 60.0, &err) || err.empty()) << err;
        const auto n = audio->read(buf, 800);
        pulled += n;
        for (std::size_t i = 0; i < n * 6 && !audible; ++i)
            audible = buf[i] != 0.0f;
    }
    EXPECT_EQ(movie->framesShown(), static_cast<std::int64_t>(10.0 * 29.97) + 1);
    EXPECT_EQ(pulled, 600u * 800u);
    EXPECT_TRUE(audible);

    // To the end, the picture changing on the way and the sound ending
    // with it (the 5.1 tracks hold 22.04 s for 22.02 s of pictures).
    while (!movie->ended())
        movie->advance(0.1);
    EXPECT_EQ(movie->currentFrame(), 659);
    std::uint64_t rest = 0;
    for (std::size_t n; (n = audio->read(buf, 800)) > 0;)
        rest += n;
    EXPECT_TRUE(audio->finished());
    // The longest track's announced samples: the stereo tracks announce
    // 1057057, the mono ones 1057058 (their last packets decode 863 and
    // 862 more, which are not played).
    EXPECT_EQ(pulled + rest, 1057058u);

    // Back to a frame in the middle: the same picture as straight decoding.
    ASSERT_TRUE(movie->gotoFrame(400, &err)) << err;
    const YuvFrame seeked = movie->picture();
    auto straight = Movie::open(it->file, {}, &err);
    ASSERT_TRUE(straight) << err;
    for (int i = 0; i <= 400; ++i)
        ASSERT_TRUE(straight->decodeNext(&err)) << err;
    EXPECT_EQ(seeked.y, straight->picture().y);
    EXPECT_EQ(seeked.u, straight->picture().u);
    EXPECT_NEAR(audio->positionSeconds(), 400 / 29.97, 1e-4);
}
