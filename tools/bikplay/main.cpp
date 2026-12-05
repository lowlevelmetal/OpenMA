// Adapted from OpenMM2 (GPL-3.0-or-later, same author): tools/introplay.
// bikplay: checks and plays Bink movies with OpenMA's decoder.
//
//   bikplay <movie.bik> --info                       header, tracks, keyframes
//   bikplay <movie.bik> --yuv out.yuv [--frames N]   raw yuv420p, as ffmpeg -f rawvideo writes it
//   bikplay <movie.bik> --pcm out.f32|.s16 [--track N]
//                                                    one track's decoder output (f32le or s16le)
//   bikplay <movie.bik> --pcm51 out.f32              the game's 5.1 mix of four tracks
//   bikplay <movie.bik> --png <dir> <frame>...       frames as PNG
//   bikplay <movie.bik> [--loop] [--paused] [--tracks 0,1,2,3] [--backend auto|vulkan|opengl]
//                                                    plays it in a window with its sound
//
// In the window: Space pauses, Left and Right go 5 s back and forth, Home
// starts over, Esc quits; the window closes at the end unless --loop.
// --yuv and --pcm write what the ffmpeg comparison in test_video compares:
//
//   ffmpeg -cpuflags 0 -i movie.bik -frames:v N -fps_mode passthrough -f rawvideo -pix_fmt yuv420p ref.yuv
//   ffmpeg -cpuflags 0 -i movie.bik -map 0:a:0 -f f32le ref.f32

#include "core/File.h"
#include "core/Log.h"
#include "core/StringUtil.h"
#include "platform/Clock.h"
#include "platform/Input.h"
#include "platform/Platform.h"
#include "render/ImageUtil.h"
#include "render/Overlay2D.h"
#include "render/Renderer.h"
#include "video/BinkAudio.h"
#include "video/BinkFile.h"
#include "video/BinkVideo.h"
#include "video/Movie.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <print>

using namespace ma;

namespace {

struct Options {
    std::string path;
    std::string mode; // info, yuv, pcm, pcm51, png, play
    std::string output;
    int frames = -1;
    int track = 0;
    std::vector<int> pngFrames;
    std::optional<std::vector<std::uint32_t>> tracks;
    bool loop = false;
    bool paused = false;
    std::string backend;
};

bool parseArgs(int argc, char** argv, Options& o) {
    if (argc < 2)
        return false;
    o.path = argv[1];
    o.mode = "play";
    for (int i = 2; i < argc; ++i) {
        const std::string_view a = argv[i];
        auto next = [&]() -> std::string { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
        if (a == "--info") {
            o.mode = "info";
        } else if (a == "--yuv" || a == "--pcm" || a == "--pcm51") {
            o.mode = std::string(a.substr(2));
            o.output = next();
        } else if (a == "--png") {
            o.mode = "png";
            o.output = next();
            while (i + 1 < argc && argv[i + 1][0] != '-')
                o.pngFrames.push_back(static_cast<int>(str::parseInt(argv[++i]).value_or(0)));
        } else if (a == "--frames") {
            o.frames = static_cast<int>(str::parseInt(next()).value_or(-1));
        } else if (a == "--track") {
            o.track = static_cast<int>(str::parseInt(next()).value_or(0));
        } else if (a == "--tracks") {
            std::vector<std::uint32_t> ids;
            for (std::string_view s : str::split(next(), ','))
                if (auto v = str::parseInt(s))
                    ids.push_back(static_cast<std::uint32_t>(*v));
            o.tracks = std::move(ids);
        } else if (a == "--loop") {
            o.loop = true;
        } else if (a == "--paused") {
            o.paused = true;
        } else if (a == "--backend") {
            o.backend = next();
        } else {
            return false;
        }
    }
    return !(o.mode != "play" && o.mode != "info" && o.output.empty());
}

int info(const video::BinkFile& b) {
    std::println(
        "Bink 1 '{}', {}x{}, {} frames at {}/{} fps ({:.3f} s), largest frame {} bytes, video flags {:#x}",
        b.revision(), b.width(), b.height(), b.frameCount(), b.fpsNumerator(), b.fpsDenominator(),
        b.frameCount() * static_cast<double>(b.fpsDenominator()) / b.fpsNumerator(), b.largestFrameSize(),
        b.videoFlags());
    for (std::size_t t = 0; t < b.audioTracks().size(); ++t) {
        const auto& tr = b.audioTracks()[t];
        std::println("  audio track {}: id {}, {} Hz, {}, {} codec, flags {:#06x}, largest packet {} bytes",
                     t, tr.id, tr.sampleRate, tr.channels() == 2 ? "stereo" : "mono",
                     tr.usesDct() ? "DCT" : "RDFT", tr.flags, tr.maxDecodedSize);
    }
    std::string keys;
    int count = 0;
    for (std::uint32_t i = 0; i < b.frameCount(); ++i)
        if (b.frames()[i].keyframe && count++ < 32)
            keys += std::format(" {}", i);
    std::println("  {} keyframes:{}{}", count, keys, count > 32 ? " ..." : "");
    return 0;
}

int writeYuv(video::Movie& movie, const Options& o) {
    std::FILE* out = std::fopen(o.output.c_str(), "wb");
    if (!out) {
        std::println(stderr, "error: cannot write {}", o.output);
        return 1;
    }
    const int frames = o.frames < 0 ? movie.frameCount() : std::min(o.frames, movie.frameCount());
    int errors = 0;
    for (int i = 0; i < frames; ++i) {
        std::string err;
        movie.decodeNext(&err);
        if (!err.empty() && errors++ < 10)
            std::println(stderr, "{}", err);
        const video::YuvFrame& f = movie.picture();
        std::fwrite(f.y.data(), 1, f.y.size(), out);
        std::fwrite(f.u.data(), 1, f.u.size(), out);
        std::fwrite(f.v.data(), 1, f.v.size(), out);
    }
    std::fclose(out);
    std::println("{} frames -> {}", frames, o.output);
    return errors ? 1 : 0;
}

int writePcm(const video::BinkFile& b, const RandomAccessFile& file, const Options& o) {
    if (o.track < 0 || o.track >= static_cast<int>(b.audioTracks().size())) {
        std::println(stderr, "error: no audio track {}", o.track);
        return 1;
    }
    const auto& tr = b.audioTracks()[static_cast<std::size_t>(o.track)];
    video::BinkAudioDecoder dec;
    std::string err;
    if (!dec.init(tr.sampleRate, tr.flags, b.revision(), &err)) {
        std::println(stderr, "error: {}", err);
        return 1;
    }
    const bool s16 = str::iendsWith(o.output, ".s16");
    std::FILE* out = std::fopen(o.output.c_str(), "wb");
    if (!out) {
        std::println(stderr, "error: cannot write {}", o.output);
        return 1;
    }
    std::vector<std::byte> data;
    video::BinkFramePackets packets;
    std::vector<float> samples;
    std::vector<std::int16_t> pcm;
    std::uint64_t total = 0;
    int errors = 0;
    for (std::uint32_t i = 0; i < b.frameCount(); ++i) {
        if (!b.readFrame(file, i, data, &err) || !b.splitFrame(data, packets, &err)) {
            std::println(stderr, "frame {}: {}", i, err);
            ++errors;
            continue;
        }
        const auto packet = packets.audio[static_cast<std::size_t>(o.track)];
        if (packet.empty())
            continue;
        samples.clear();
        if (!dec.decodePacket(packet, samples, &err) && errors++ < 10)
            std::println(stderr, "frame {}: {}", i, err);
        if (s16) {
            pcm.resize(samples.size());
            video::floatToS16(samples, pcm);
            std::fwrite(pcm.data(), 2, pcm.size(), out);
        } else {
            std::fwrite(samples.data(), 4, samples.size(), out);
        }
        total += samples.size();
    }
    std::fclose(out);
    std::println("track {}: {} samples x {} channels at {} Hz -> {}", o.track, total / dec.channels(),
                 dec.channels(), dec.sampleRate(), o.output);
    return errors ? 1 : 0;
}

int writePcm51(video::Movie& movie, const Options& o) {
    auto audio = movie.audio();
    if (!audio || audio->trackCount() != 4) {
        std::println(stderr, "error: the 5.1 mix needs four audio tracks ({})", movie.audioError());
        return 1;
    }
    std::FILE* out = std::fopen(o.output.c_str(), "wb");
    if (!out) {
        std::println(stderr, "error: cannot write {}", o.output);
        return 1;
    }
    std::vector<float> buf(6 * 4096);
    std::uint64_t total = 0;
    for (std::size_t n; (n = audio->read(buf, 4096)) > 0;) {
        std::fwrite(buf.data(), 4, n * 6, out);
        total += n;
    }
    std::fclose(out);
    std::println("{} sample frames of 5.1 (FL FR C LFE BL BR) at {} Hz -> {}", total, audio->sampleRate(),
                 o.output);
    return 0;
}

int writePngs(video::Movie& movie, const Options& o) {
    int last = -1;
    for (int f : o.pngFrames)
        last = std::max(last, f);
    std::vector<std::uint8_t> rgba;
    for (int i = 0; i <= last && i < movie.frameCount(); ++i) {
        movie.decodeNext();
        if (std::ranges::find(o.pngFrames, i) == o.pngFrames.end())
            continue;
        movie.pictureRgba(rgba);
        render::Image img{static_cast<std::uint32_t>(movie.width()),
                          static_cast<std::uint32_t>(movie.height()), rgba};
        const auto path = str::toPath(o.output) / std::format("frame_{:05}.png", i);
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        if (!render::writePng(path, img)) {
            std::println(stderr, "error: cannot write {}", str::fromPath(path));
            return 1;
        }
        std::println("wrote {}", str::fromPath(path));
    }
    return 0;
}

// The movie's sound on the default output device: SDL pulls 5.1 float
// frames from MovieAudio (SDL mixes them down to the device's speakers).
class AudioOut {
public:
    explicit AudioOut(std::shared_ptr<video::MovieAudio> audio) : m_audio(std::move(audio)) {
        if (!m_audio || !SDL_InitSubSystem(SDL_INIT_AUDIO))
            return;
        const SDL_AudioSpec spec{SDL_AUDIO_F32, video::kSpeakerCount, m_audio->sampleRate()};
        m_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, &AudioOut::feed, this);
        if (!m_stream) {
            std::println(stderr, "audio: {} (playing silently on the wall clock)", SDL_GetError());
            return;
        }
        SDL_ResumeAudioStreamDevice(m_stream);
    }
    ~AudioOut() {
        if (m_stream)
            SDL_DestroyAudioStream(m_stream);
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
    AudioOut(const AudioOut&) = delete;
    AudioOut& operator=(const AudioOut&) = delete;

    // True while the sound plays and can be the movie's clock.
    bool clocked() const { return m_stream && !m_audio->finished(); }
    // Seconds of sound played: read by SDL less what it still holds.
    double playedSeconds() const {
        const double queued = static_cast<double>(std::max(SDL_GetAudioStreamQueued(m_stream), 0)) /
                              (sizeof(float) * video::kSpeakerCount * m_audio->sampleRate());
        return std::max(0.0, m_audio->positionSeconds() - queued);
    }

private:
    static void SDLCALL feed(void* user, SDL_AudioStream* stream, int additional, int) {
        auto* self = static_cast<AudioOut*>(user);
        const auto frames = static_cast<std::size_t>(additional) / (sizeof(float) * video::kSpeakerCount);
        self->m_buf.resize(frames * video::kSpeakerCount);
        const std::size_t n = self->m_audio->read(self->m_buf, frames);
        // Silence while paused keeps the device fed; nothing at the end.
        const std::size_t put = self->m_audio->paused() ? frames : n;
        if (put)
            SDL_PutAudioStreamData(stream, self->m_buf.data(),
                                   static_cast<int>(put * sizeof(float) * video::kSpeakerCount));
    }

    std::shared_ptr<video::MovieAudio> m_audio;
    SDL_AudioStream* m_stream = nullptr;
    std::vector<float> m_buf;
};

int play(video::Movie& movie, const Options& o) {
    std::string err;
    platform::InitOptions init;
    init.appName = "bikplay";
    init.gamepad = false;
    if (!platform::init(init, &err)) {
        std::println(stderr, "platform: {}", err);
        return 1;
    }
    render::RendererConfig rc;
    rc.settings.windowWidth = 960;
    rc.settings.windowHeight = 720;
    if (!o.backend.empty() && !render::parseBackend(o.backend, rc.settings.backend)) {
        std::println(stderr, "unknown backend {}", o.backend);
        return 2;
    }
    rc.settings.sanitize();
    rc.title = "bikplay - " + str::fromPath(str::toPath(o.path).filename());
    auto renderer = render::createRenderer(rc, &err);
    if (!renderer) {
        std::println(stderr, "renderer: {}", err);
        platform::shutdown();
        return 1;
    }
    {
        render::Device& dev = *renderer->device;
        render::Overlay2D overlay(dev);
        const auto w = static_cast<std::uint32_t>(movie.width()),
                   h = static_cast<std::uint32_t>(movie.height());
        render::TextureDesc desc;
        desc.width = w;
        desc.height = h;
        desc.debugName = "movie";
        const render::TextureHandle texture = dev.createTexture(desc);
        // The movie fitted to the 640x480 screen and centred, as the game's
        // BinkMovie::FitRect does (approximated: aspect kept).
        const float scale = std::min(640.0f / static_cast<float>(w), 480.0f / static_cast<float>(h));
        const float dw = static_cast<float>(w) * scale, dh = static_cast<float>(h) * scale;
        const float dx = (640.0f - dw) * 0.5f, dy = (480.0f - dh) * 0.5f;

        AudioOut sound(movie.audio());
        platform::Input input;
        platform::FrameClock clock;
        clock.setClamp(0.0, 0.5);
        std::vector<std::uint8_t> rgba;
        bool upload = true;
        bool running = true;
        while (running) {
            input.beginFrame();
            const auto ev = platform::pollEvents(&input);
            if (ev.quitRequested || input.keyPressed(platform::Key::Escape))
                break;
            if (ev.resized)
                dev.notifyResized();
            const double fps = movie.fps();
            if (input.keyPressed(platform::Key::Space))
                movie.setPaused(!movie.paused());
            if (input.keyPressed(platform::Key::Home))
                upload |= movie.gotoFrame(0, &err);
            if (input.keyPressed(platform::Key::Right))
                upload |= movie.gotoFrame(
                    std::min(movie.currentFrame() + static_cast<int>(5 * fps), movie.frameCount() - 1), &err);
            if (input.keyPressed(platform::Key::Left))
                upload |=
                    movie.gotoFrame(std::max(movie.currentFrame() - static_cast<int>(5 * fps), 0), &err);

            const double dt = clock.tick();
            err.clear();
            const bool changed = sound.clocked() && !movie.paused()
                                     ? movie.syncTo(sound.playedSeconds(), &err)
                                     : movie.advance(dt, &err);
            if (!err.empty())
                std::println(stderr, "{}", err);
            if (changed || upload) {
                movie.pictureRgba(rgba);
                dev.updateTexture(texture, 0, render::Rect{0, 0, w, h}, rgba.data());
                upload = false;
            }
            if (movie.ended() && !sound.clocked())
                running = false;

            if (!dev.beginFrame()) {
                platform::sleepPrecise(0.01);
                continue;
            }
            dev.beginOverlay({0, 0, 0, 1});
            overlay.begin(render::UiScaleMode::Fit);
            overlay.image(texture, dx, dy, dw, dh);
            overlay.end();
            dev.endOverlay();
            dev.endFrame();
        }
        dev.waitIdle();
        dev.destroyTexture(texture);
    }
    renderer.reset();
    platform::shutdown();
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    log::setLevel(std::getenv("BIKPLAY_DEBUG") ? log::Level::Debug : log::Level::Warn);
    Options o;
    if (!parseArgs(argc, argv, o)) {
        std::println(stderr,
                     "usage: bikplay <movie.bik> [--info | --yuv out.yuv [--frames N] | --pcm out.f32|.s16 "
                     "[--track N] | --pcm51 out.f32 | --png dir frame... | [--loop] [--paused] "
                     "[--tracks 0,1,2,3] [--backend auto|vulkan|opengl]]");
        return 2;
    }
    std::shared_ptr<const RandomAccessFile> file = OsFile::open(str::toPath(o.path));
    if (!file) {
        std::println(stderr, "error: cannot open {}", o.path);
        return 1;
    }
    std::string err;
    const auto bink = video::BinkFile::read(*file, &err);
    if (!bink) {
        std::println(stderr, "error: {}", err);
        return 1;
    }
    if (o.mode == "info")
        return info(*bink);
    if (o.mode == "pcm")
        return writePcm(*bink, *file, o);

    video::MovieOptions mo;
    mo.loop = o.loop;
    mo.paused = o.paused;
    mo.audioTrackIds = o.tracks;
    if (o.mode != "play" && o.mode != "pcm51")
        mo.audioTrackIds = std::vector<std::uint32_t>{};
    auto movie = video::Movie::open(file, mo, &err);
    if (!movie) {
        std::println(stderr, "error: {}", err);
        return 1;
    }
    if (o.mode == "yuv")
        return writeYuv(*movie, o);
    if (o.mode == "pcm51")
        return writePcm51(*movie, o);
    if (o.mode == "png")
        return writePngs(*movie, o);
    return play(*movie, o);
}
