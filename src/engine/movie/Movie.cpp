#include "engine/movie/Movie.h"

#include "core/Log.h"
#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/core/GameTimer.h"
#include "engine/core/Memory.h"
#include "engine/movie/MovieManager.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgTexture.h"
#include "engine/sound/MulDiv.h"
#include "engine/sound/SoundMgr.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "vfs/FileManager.h"
#include "vfs/StreamIO.h"
#include "video/Movie.h"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cstring>
#include <optional>
#include <utility>

namespace ma::engine {

namespace {

mem::Heap* g_moviesHeap = nullptr;  // 0x00517bf8
mem::Heap* g_spritesHeap = nullptr; // 0x00517bfc

// Bink's open flags the glue adds (bink.h): 0x800000 (always), 0x100000 for
// the formats with alpha, BINKPRELOADALL 0x2000, BINKNOSKIP 0x80000,
// BINKFRAMERATE 0x1000, BINKSNDTRACK 0x4000.
constexpr std::uint32_t kOpenAlways = 0x800000;
constexpr std::uint32_t kOpenAlpha = 0x100000;
constexpr std::uint32_t kOpenPreload = 0x2000;
constexpr std::uint32_t kOpenNoSkip = 0x80000;
constexpr std::uint32_t kOpenFrameRate = 0x1000;
constexpr std::uint32_t kOpenSoundTrack = 0x4000;

std::uint32_t unsignedOf(std::int32_t v) {
    return static_cast<std::uint32_t>(v);
}

// Bink's clock (BinkMovie::setClockOverride): the process's steady clock in
// seconds, unless the override gives a reading.
BinkMovie::ClockOverride g_clockOverride;

double realSeconds() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

// BinkCopyToBuffer's conversion into the texture (inferred from the copy
// formats' names: OpenMA writes the picture in the texture's own layout).
void copyPicture(const video::Movie& movie, std::int32_t copyFormat, void* bits, std::int32_t pitch) {
    const int w = movie.width();
    const int h = movie.height();
    auto* out = static_cast<std::uint8_t*>(bits);
    if (copyFormat == 13) {
        // YUY2: Y0 U Y1 V per pair of pixels.
        const video::YuvFrame& f = movie.picture();
        for (int row = 0; row < h; ++row) {
            std::uint8_t* line = out + static_cast<std::ptrdiff_t>(row) * pitch;
            const int crow = f.chromaHeight > 0 ? row * f.chromaHeight / std::max(h, 1) : 0;
            for (int col = 0; col + 1 < w; col += 2) {
                const int ccol = f.chromaWidth > 0 ? col * f.chromaWidth / std::max(w, 1) : 0;
                const std::size_t c =
                    static_cast<std::size_t>(crow) * static_cast<std::size_t>(f.chromaWidth) +
                    static_cast<std::size_t>(ccol);
                line[col * 2 + 0] = f.y[static_cast<std::size_t>(row * w + col)];
                line[col * 2 + 1] = c < f.u.size() ? f.u[c] : 128;
                line[col * 2 + 2] = f.y[static_cast<std::size_t>(row * w + col + 1)];
                line[col * 2 + 3] = c < f.v.size() ? f.v[c] : 128;
            }
        }
        return;
    }
    std::vector<std::uint8_t> rgba;
    movie.pictureRgba(rgba);
    for (int row = 0; row < h; ++row) {
        std::uint8_t* line = out + static_cast<std::ptrdiff_t>(row) * pitch;
        for (int col = 0; col < w; ++col) {
            const std::uint8_t* p = &rgba[static_cast<std::size_t>(row * w + col) * 4];
            const unsigned r = p[0], g = p[1], b = p[2], a = p[3];
            std::uint16_t v16 = 0;
            switch (copyFormat) {
            case 3: // X8R8G8B8
            case 5: // A8R8G8B8
                line[col * 4 + 0] = static_cast<std::uint8_t>(b);
                line[col * 4 + 1] = static_cast<std::uint8_t>(g);
                line[col * 4 + 2] = static_cast<std::uint8_t>(r);
                line[col * 4 + 3] = copyFormat == 5 ? static_cast<std::uint8_t>(a) : 0xff;
                continue;
            case 10: // R5G6B5
                v16 = static_cast<std::uint16_t>((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3));
                break;
            case 11: // R6G5B5
                v16 = static_cast<std::uint16_t>((r >> 2) << 10 | (g >> 3) << 5 | (b >> 3));
                break;
            case 8: // R5G5B5A1 (A1R5G5B5 in D3D's order)
                v16 = static_cast<std::uint16_t>((a >= 128 ? 0x8000u : 0u) | (r >> 3) << 10 | (g >> 3) << 5 |
                                                 (b >> 3));
                break;
            case 7: // A4R4G4B4
                v16 = static_cast<std::uint16_t>((a >> 4) << 12 | (r >> 4) << 8 | (g >> 4) << 4 | (b >> 4));
                break;
            default:
                break;
            }
            std::memcpy(line + col * 2, &v16, 2);
        }
    }
}

std::shared_ptr<const RandomAccessFile> openRead(vfs::FileManager* files, std::string_view path,
                                                 std::uint32_t flags) {
    vfs::StreamIO stream;
    if (!stream.open(files, path, flags))
        return nullptr;
    return stream.file();
}

} // namespace

// --- BinkMovie ------------------------------------------------------------------------------

// MA 0x00206a30 BinkMovie::BinkMovie
BinkMovie::BinkMovie(MovieManager* manager) : m_manager(manager) {
    mem::createHeapOnce(g_moviesHeap, 0x7fffffff, "Movie\\Movies");
    m_trackVolumes.fill(0xffff);
}

// MA 0x00207850 BinkMovie::~BinkMovie (and MA 0x00207a50, the deleting one)
BinkMovie::~BinkMovie() {
    if (m_manager != nullptr)
        m_manager->unregister(this);
    close();
}

// MA 0x002078b0 BinkMovie::Load
bool BinkMovie::load(const fmt::MovieDesc& desc) {
    if (m_bink != nullptr)
        return false;
    vfs::FileManager* files = m_manager != nullptr ? m_manager->fileManager() : nullptr;
    const bool pal = m_manager != nullptr && m_manager->refreshRate() == 0x32;
    const std::string language = m_manager != nullptr ? m_manager->languageName() : std::string("English");
    // MA 0x00207160 MovieDesc::BuildSourcePath (fmt).
    const std::string path = desc.sourcePath(pal, language);
    if (files == nullptr || !files->exists(path))
        return false;
    m_looping = desc.loop;
    m_playing = desc.play;
    // A heap StreamIO opened read and unbuffered (0x41); OpenMA keeps the
    // file it reads.
    m_file = openRead(files, path, vfs::StreamIO::kRead | vfs::StreamIO::kUnbuffered);
    if (m_file == nullptr)
        return false;
    return open(m_file, desc.imageFormat, desc.audio, desc.preload, desc.noSkipFrames, desc.framePeriod);
}

std::uint32_t BinkMovie::copyFormatFor(std::uint32_t imageFormat, std::uint32_t* openFlags) {
    switch (imageFormat) {
    case 6:
        *openFlags |= kOpenAlpha;
        return 5;
    case 7:
        return 3;
    case 8:
        return 0xb;
    case 9:
        return 10;
    case 10:
        return 8;
    case 11:
        *openFlags |= kOpenAlpha;
        return 7;
    case 0x12:
        return 0xd;
    default:
        return 0;
    }
}

// MA 0x00207630 BinkMovie::Open
bool BinkMovie::open(std::shared_ptr<const RandomAccessFile> file, std::uint32_t imageFormat,
                     fmt::MovieAudio audio, bool preload, bool noSkipFrames, float framePeriod) {
    m_file = std::move(file);
    std::uint32_t flags = setupAudioTracks(audio, true) | kOpenAlways;
    const std::uint32_t copyFormat = copyFormatFor(imageFormat, &flags);
    bool ok = copyFormat != 0 && m_file != nullptr;
    video::MovieOptions options;
    if (ok) {
        m_copyFormat = static_cast<std::int32_t>(copyFormat);
        if (preload)
            flags |= kOpenPreload;
        if (noSkipFrames)
            flags |= kOpenNoSkip;
        if (static_cast<X87>(framePeriod) > 0.0) {
            flags |= kOpenFrameRate;
            // BinkSetFrameRate(ftol(1000.0 / period), 1000)
            options.frameRateNum = ftolU32(1000.0 / static_cast<X87>(framePeriod));
            options.frameRateDen = 1000;
        }
        options.audioTrackIds = m_trackIds;
        options.loop = m_looping;
        options.paused = !m_playing; // BinkPause(1) unless playing
        options.preload = (flags & kOpenPreload) != 0;
        std::string error;
        m_bink = video::Movie::open(m_file, options, &error);
        if (m_bink == nullptr)
            log::warn("movie: {}", error);
        ok = m_bink != nullptr;
    }
    mgD3DRenderer* renderer = nullptr;
    if (ok) {
        mgD3DRenderer::getChecked(&renderer);
        ok = renderer != nullptr &&
             renderer->createTexture(m_bink->width(), m_bink->height(), 1,
                                     static_cast<std::int32_t>(imageFormat), &m_texture);
    }
    if (ok) {
        DisplaySettings settings;
        renderer->getDisplaySettings(&settings);
        const std::int32_t rate = mulDiv(static_cast<std::int32_t>(m_bink->fpsNumerator()), 100,
                                         static_cast<std::int32_t>(m_bink->fpsDenominator()));
        // DisplaySettings +0x13 (the renderer's `vsync`) and 29.97 frames a
        // second: decode on every update.
        if (settings.vsync && rate == 0xbb5)
            m_decodeEveryUpdate = true;
        setupAudioTracks(audio, false);
        fitRect(settings.width, settings.height);
        return true;
    }
    m_bink.reset();
    m_file.reset();
    if (m_texture != nullptr)
        m_texture->release();
    m_texture = nullptr;
    return false;
}

// MA 0x00206eb0 BinkMovie::SetupAudioTracks
std::uint32_t BinkMovie::setupAudioTracks(fmt::MovieAudio audio, bool first) {
    using video::Speaker;
    if (first) {
        switch (audio) {
        case fmt::MovieAudio::None:
            m_trackCount = 0;
            m_trackIds.clear();
            return 0;
        case fmt::MovieAudio::Surround51:
            m_trackCount = 4;
            break;
        case fmt::MovieAudio::Surround41:
            m_trackCount = 3;
            break;
        case fmt::MovieAudio::Quad:
            m_trackCount = 2;
            break;
        default:
            m_trackCount = 1;
            break;
        }
        m_trackIds.clear();
        for (std::int32_t i = 0; i < m_trackCount; ++i)
            m_trackIds.push_back(static_cast<std::uint32_t>(i));
        return kOpenSoundTrack;
    }
    SoundMgr* sound = m_manager != nullptr ? m_manager->soundMgr() : nullptr;
    const bool digital = sound != nullptr && sound->digitalOutput();
    const std::shared_ptr<video::MovieAudio> out = m_bink != nullptr ? m_bink->audio() : nullptr;
    const auto bins = [&](int track, std::initializer_list<Speaker> speakers) {
        if (out != nullptr)
            out->setMixBins(track, std::span<const Speaker>(speakers.begin(), speakers.size()));
    };
    switch (audio) {
    case fmt::MovieAudio::None:
        break;
    case fmt::MovieAudio::Surround51:
        bins(0, {Speaker::FrontLeft, Speaker::FrontRight});
        bins(1, {Speaker::Center});
        bins(2, {Speaker::LowFrequency});
        bins(3, {Speaker::BackLeft, Speaker::BackRight});
        if (!digital) {
            m_trackVolumes[1] = 0xc000;
            m_trackVolumes[2] = 0;
            m_trackVolumes[3] = 0xc000;
        }
        break;
    case fmt::MovieAudio::Surround41:
        bins(0, {Speaker::FrontLeft, Speaker::FrontRight});
        bins(1, {Speaker::LowFrequency});
        bins(2, {Speaker::BackLeft, Speaker::BackRight});
        if (!digital) {
            m_trackVolumes[1] = 0;
            m_trackVolumes[2] = 0xc000;
        }
        break;
    case fmt::MovieAudio::Quad:
        bins(0, {Speaker::FrontLeft, Speaker::FrontRight});
        bins(1, {Speaker::BackLeft, Speaker::BackRight});
        if (!digital)
            m_trackVolumes[1] = 0xc000;
        break;
    case fmt::MovieAudio::Mono:
        bins(0, {Speaker::Center});
        break;
    default:
        bins(0, {Speaker::FrontLeft, Speaker::FrontRight});
        break;
    }
    if (m_trackCount != 0)
        setVolume(0xffff);
    return 0;
}

// MA 0x00206e40 BinkMovie::Close
bool BinkMovie::close() {
    if (m_bink != nullptr) {
        if (m_playing && !m_paused)
            m_bink->setPaused(true);
        m_bink.reset();
    }
    if (m_texture != nullptr) {
        m_texture->release();
        m_texture = nullptr;
    }
    m_file.reset();
    m_looping = false;
    m_playing = false;
    m_paused = false;
    m_h = 0;
    m_w = 0;
    m_y = 0;
    m_x = 0;
    m_lastUpdateSeconds.reset(); // OpenMA: the next movie's clock starts afresh
    return true;
}

// MA 0x002068f0 BinkMovie::FitRect
void BinkMovie::fitRect(std::int32_t screenWidth, std::int32_t screenHeight) {
    m_w = m_bink->width();
    m_h = m_bink->height();
    if (m_w > screenWidth || m_h > screenHeight) {
        const X87 aspect =
            static_cast<X87>(unsignedOf(m_bink->width())) / static_cast<X87>(unsignedOf(m_bink->height()));
        for (;;) {
            if (m_w > screenWidth) {
                m_w = screenWidth;
                m_h = ftol32(static_cast<X87>(screenWidth) / aspect);
            } else if (m_h <= screenHeight) {
                break;
            }
            if (m_h > screenHeight) {
                m_h = screenHeight;
                m_w = ftol32(static_cast<X87>(screenHeight) * aspect);
            }
        }
    }
    m_x = (screenWidth - m_w) / 2;
    m_y = (screenHeight - m_h) / 2;
}

// MA 0x00207830 BinkMovie::Unload
bool BinkMovie::unload() {
    if (m_manager != nullptr)
        m_manager->unregister(this);
    close();
    return true;
}

// MA 0x00206b10 BinkMovie::Play
bool BinkMovie::play(bool loop) {
    if (m_bink == nullptr)
        return false;
    gotoFrame(1);
    m_bink->setPaused(false);
    m_paused = false;
    m_playing = true;
    m_looping = loop;
    m_bink->setLooping(loop);
    m_lastUpdateSeconds.reset();
    return true;
}

// MA 0x00206b50
bool BinkMovie::pause() {
    if (m_bink == nullptr || !m_playing)
        return false;
    if (!m_paused) {
        m_paused = true;
        m_bink->setPaused(true);
    }
    return true;
}

// MA 0x00206b80
bool BinkMovie::resume() {
    if (m_bink == nullptr || !m_playing)
        return false;
    if (m_paused) {
        m_bink->setPaused(false);
        m_paused = false;
    }
    return true;
}

// MA 0x00206bb0
bool BinkMovie::stop() {
    if (m_bink == nullptr)
        return false;
    m_bink->setPaused(true);
    m_paused = false;
    m_playing = false;
    return true;
}

// MA 0x00206bd0 BinkMovie::GotoFrame
bool BinkMovie::gotoFrame(std::int32_t frame) {
    if (m_bink == nullptr || frame <= 0 || frame >= m_bink->frameCount())
        return false;
    // BinkGoto(frame, 0); the read error word decides (the player's answer).
    return m_bink->gotoFrame(frame - 1);
}

// MA 0x00206830 (Bink's FrameNum, from 1)
std::int32_t BinkMovie::currentFrame() const {
    return m_bink != nullptr ? m_bink->currentFrame() + 1 : 0;
}

// MA 0x00206840
bool BinkMovie::isPaused() const {
    return m_bink != nullptr && m_playing && m_paused;
}

// MA 0x00206860
bool BinkMovie::isLooping() const {
    return m_bink != nullptr && m_looping;
}

// MA 0x00206870
bool BinkMovie::isPlaying() const {
    return m_bink != nullptr && m_playing;
}

// MA 0x00206c10 BinkMovie::SetRect
bool BinkMovie::setRect(std::int32_t x, std::int32_t y, std::int32_t w, std::int32_t h) {
    if (m_bink == nullptr)
        return false;
    m_x = x;
    m_y = y;
    m_w = w;
    m_h = h;
    return true;
}

// MA 0x00206af0 BinkMovie::SetColor
void BinkMovie::setColor(const std::array<std::uint8_t, 4>& color) {
    m_color = color;
}

// MA 0x00206880, 0x00206890, 0x002068a0
std::int32_t BinkMovie::width() const {
    return m_bink != nullptr ? m_bink->width() : 0;
}
std::int32_t BinkMovie::height() const {
    return m_bink != nullptr ? m_bink->height() : 0;
}
std::int32_t BinkMovie::frameCount() const {
    return m_bink != nullptr ? m_bink->frameCount() : 0;
}

// MA 0x002068b0 BinkMovie::GetDuration
double BinkMovie::duration() const {
    if (m_bink == nullptr)
        return 0.0;
    // (frames * rate divisor) / rate, both read as unsigned.
    const std::uint32_t num = unsignedOf(m_bink->frameCount()) * m_bink->fpsDenominator();
    return static_cast<X87>(num) / static_cast<X87>(m_bink->fpsNumerator());
}

// MA 0x00206c40 BinkMovie::SetVolume
bool BinkMovie::setVolume(std::int32_t volume) {
    if (m_bink == nullptr || volume < 0 || volume >= 0x10000)
        return false;
    SoundMgr* sound = m_manager != nullptr ? m_manager->soundMgr() : nullptr;
    const std::int32_t master = sound != nullptr ? sound->masterVolume(1) : 0;
    const std::int32_t scaled = mulDiv(volume, master, 0xffff);
    const std::shared_ptr<video::MovieAudio> out = m_bink->audio();
    for (std::int32_t i = 0; i < m_trackCount; ++i) {
        const std::int32_t track = mulDiv(m_trackVolumes[static_cast<std::size_t>(i)], scaled, 0xffff);
        if (out != nullptr)
            out->setVolume(i, track >> 1);
    }
    return true;
}

// OpenMA (see the header).
void BinkMovie::setClockOverride(ClockOverride clock) {
    g_clockOverride = std::move(clock);
}

void BinkMovie::setPlayerForTest(std::unique_ptr<video::Movie> player) {
    m_bink = std::move(player);
    m_lastUpdateSeconds.reset();
}

// OpenMA: RADTimerRead's place (MA 0x002cde80), in seconds.
double BinkMovie::clockSeconds(bool* overridden) {
    std::optional<double> reading;
    if (g_clockOverride)
        reading = g_clockOverride();
    if (overridden != nullptr)
        *overridden = reading.has_value();
    return reading.has_value() ? *reading : realSeconds();
}

// MA 0x00206d90 BinkMovie::Update
bool BinkMovie::update() {
    if (m_bink == nullptr)
        return false;
    // Bink's clock: the time since the last update (OpenMA's player keeps
    // the movie's own clock; BinkWait, BinkDoFrame and BinkNextFrame are its
    // advance, which decodes every frame that has become due). Nothing when
    // the clock read changed (setClockOverride), and never back.
    bool overridden = false;
    const double now = clockSeconds(&overridden);
    double elapsed = 0.0;
    if (m_lastUpdateSeconds.has_value() && overridden == m_lastUpdateOverridden)
        elapsed = std::max(0.0, now - *m_lastUpdateSeconds);
    m_lastUpdateSeconds = now;
    m_lastUpdateOverridden = overridden;
    bool decoded = false;
    if (m_decodeEveryUpdate) {
        if (!m_bink->paused())
            decoded = m_bink->decodeNext();
    } else {
        decoded = m_bink->advance(elapsed);
    }
    if (decoded && m_texture != nullptr) {
        void* bits = nullptr;
        std::int32_t pitch = 0;
        if (m_texture->lockRect(&bits, &pitch, 0)) {
            copyPicture(*m_bink, m_copyFormat, bits, pitch);
            m_texture->unlockRect(0);
        }
    }
    if (!m_looping && m_bink->ended()) {
        m_bink->setPaused(true);
        m_playing = false;
    }
    return true;
}

// MA 0x00206cd0 BinkMovie::Draw
bool BinkMovie::draw() {
    if (m_bink == nullptr)
        return false;
    if (m_playing) {
        Sprite2DMgr* batch = Sprite2DMgr::get();
        const std::int32_t rect[4] = {m_x, m_y, m_w, m_h};
        // The texels: (float) of the unsigned width and height.
        const float u1 = static_cast<float>(static_cast<X87>(unsignedOf(m_bink->width())));
        const float v1 = static_cast<float>(static_cast<X87>(unsignedOf(m_bink->height())));
        if (batch != nullptr)
            batch->drawTexturedRect(m_texture, 0.0f, 0.0f, u1, v1, rect,
                                    std::bit_cast<std::uint32_t>(m_color), m_blend);
    }
    return true;
}

// --- SpriteMovie ----------------------------------------------------------------------------

// MA 0x00207d30 SpriteMovie::SpriteMovie
SpriteMovie::SpriteMovie(MovieManager* manager) : m_manager(manager) {
    mem::createHeapOnce(g_spritesHeap, 0x7fffffff, "Movie\\Sprites");
}

// MA 0x002081f0 (and MA 0x00208330, the deleting destructor)
SpriteMovie::~SpriteMovie() {
    if (m_manager != nullptr)
        m_manager->unregister(this);
    freeFrames();
}

namespace {
double g_testGameTime = -1.0;
}

double SpriteMovie::gameTime() {
    return g_testGameTime >= 0.0 ? g_testGameTime : gameTimer().gameTime();
}

void SpriteMovie::setGameTimeForTest(double seconds) {
    g_testGameTime = seconds;
}

// MA 0x00208250 SpriteMovie::Load
bool SpriteMovie::load(const fmt::MovieDesc& desc) {
    if (!m_frames.empty())
        return false;
    if (!loadFrames(desc.frames))
        return false;
    // 1/15 s (0x3d888889), then framerate and rate (fmt's period).
    m_period = desc.framePeriod;
    if (desc.width && desc.height) {
        m_width = *desc.width;
        m_height = *desc.height;
    }
    m_looping = desc.loop;
    m_playing = desc.play;
    m_noSkipFrames = desc.noSkipFrames;
    if (m_playing)
        play(m_looping);
    gotoFrame(0);
    return true;
}

// MA 0x00208080 SpriteMovie::LoadFrames
bool SpriteMovie::loadFrames(const std::vector<fmt::SpriteFrame>& frames) {
    if (frames.empty())
        return false;
    m_frames.assign(frames.size(), Frame{});
    mgD3DRenderer* renderer = nullptr;
    mgD3DRenderer::getChecked(&renderer);
    for (std::size_t i = 0; i < frames.size(); ++i) {
        Frame& frame = m_frames[i];
        if (frames[i].fields >= 3) {
            frame.dx = frames[i].dx;
            frame.dy = frames[i].dy;
        }
        if (renderer == nullptr || !renderer->findTexture(frames[i].file.c_str(), &frame.texture)) {
            for (Frame& f : m_frames) {
                if (f.texture != nullptr)
                    f.texture->release();
            }
            m_frames.clear();
            return false;
        }
        if (m_width == 0 && i == 0 && frame.texture != nullptr)
            frame.texture->getSize(&m_width, &m_height);
    }
    return true;
}

// MA 0x00207bd0
bool SpriteMovie::freeFrames() {
    if (!m_frames.empty()) {
        for (Frame& f : m_frames) {
            if (f.texture != nullptr)
                f.texture->release();
        }
        m_frames.clear();
        m_current = 0;
        m_next = 0.0;
        m_period = 0.0f;
    }
    m_noSkipFrames = false;
    m_looping = false;
    m_playing = false;
    m_paused = false;
    m_h = 0;
    m_w = 0;
    m_y = 0;
    m_x = 0;
    return true;
}

// MA 0x00207e20
bool SpriteMovie::unload() {
    if (m_manager != nullptr)
        m_manager->unregister(this);
    freeFrames();
    return true;
}

// MA 0x00207e40
bool SpriteMovie::play(bool loop) {
    if (m_frames.empty())
        return false;
    m_paused = false;
    m_playing = true;
    m_looping = loop;
    // FLD the period, FADD the game time's double: the sum is not rounded
    // to float.
    m_next = static_cast<X87>(m_period) + gameTime();
    return true;
}

// MA 0x00207a70
bool SpriteMovie::pause() {
    if (m_frames.empty() || !m_playing)
        return false;
    if (!m_paused)
        m_paused = true;
    return true;
}

// MA 0x00207a90
bool SpriteMovie::resume() {
    if (m_frames.empty() || !m_playing)
        return false;
    if (m_paused)
        m_paused = false;
    return true;
}

// MA 0x00207ab0
bool SpriteMovie::stop() {
    if (m_frames.empty())
        return false;
    m_paused = false;
    m_playing = false;
    return true;
}

// MA 0x00207e70
bool SpriteMovie::gotoFrame(std::int32_t frame) {
    if (!m_frames.empty() && frame >= 0 && frame < static_cast<std::int32_t>(m_frames.size()))
        m_current = frame;
    return false;
}

// MA 0x00207ad0
std::int32_t SpriteMovie::currentFrame() const {
    return m_frames.empty() ? 0 : m_current;
}

// MA 0x00207ae0
bool SpriteMovie::isPaused() const {
    return !m_frames.empty() && m_playing && m_paused;
}

// MA 0x00207b00
bool SpriteMovie::isLooping() const {
    return !m_frames.empty() && m_looping;
}

// MA 0x00207b10
bool SpriteMovie::isPlaying() const {
    return !m_frames.empty() && m_playing;
}

// MA 0x00207b20
bool SpriteMovie::setRect(std::int32_t x, std::int32_t y, std::int32_t w, std::int32_t h) {
    if (m_frames.empty())
        return false;
    m_x = x;
    m_y = y;
    m_w = w;
    m_h = h;
    return true;
}

// MA 0x00207b50
bool SpriteMovie::setSourceRect(std::int32_t u, std::int32_t v, std::int32_t maxW, std::int32_t maxH) {
    m_srcU = u;
    m_srcV = v;
    m_srcMaxW = maxW;
    m_srcMaxH = maxH;
    return true;
}

// MA 0x00207e00
void SpriteMovie::setColor(const std::array<std::uint8_t, 4>& color) {
    m_color = color;
}

// MA 0x00207b80, 0x00207b90, 0x00207ba0
std::int32_t SpriteMovie::width() const {
    return m_frames.empty() ? 0 : m_width;
}
std::int32_t SpriteMovie::height() const {
    return m_frames.empty() ? 0 : m_height;
}
std::int32_t SpriteMovie::frameCount() const {
    return static_cast<std::int32_t>(m_frames.size());
}

// MA 0x00207bb0
double SpriteMovie::duration() const {
    if (m_frames.empty())
        return 0.0;
    return static_cast<X87>(static_cast<std::int32_t>(m_frames.size())) * m_period;
}

// MA 0x00207fb0 SpriteMovie::Update
bool SpriteMovie::update() {
    if (m_frames.empty())
        return false;
    const X87 now = gameTime();
    if (!m_playing || m_paused)
        return true;
    if (now < m_next || std::isnan(now) || std::isnan(m_next)) // FCOM: C0 (below, or unordered)
        return true;
    const X87 elapsed = now - m_next;
    ++m_current;
    const X87 base = static_cast<X87>(m_period) + now;
    m_next = base - math::fmod(static_cast<float>(elapsed), m_period);
    if (!m_noSkipFrames)
        m_current += ftol32(elapsed / static_cast<X87>(m_period));
    const auto count = static_cast<std::int32_t>(m_frames.size());
    if (m_current >= count) {
        if (m_looping) {
            m_current %= count;
            return true;
        }
        m_current = 0;
        m_playing = false;
    }
    return true;
}

// MA 0x00207e90 SpriteMovie::Draw
bool SpriteMovie::draw() {
    if (m_frames.empty())
        return false;
    if (!m_playing)
        return true;
    const Frame& frame = m_frames[static_cast<std::size_t>(m_current)];
    Sprite2DMgr* batch = Sprite2DMgr::get();
    std::int32_t rect[4] = {m_x + frame.dx, m_y + frame.dy, m_w, m_h};
    std::int32_t tw = 0;
    std::int32_t th = 0;
    if (frame.texture != nullptr)
        frame.texture->getSize(&tw, &th);
    if (m_srcMaxW != 0) {
        if (tw >= m_srcMaxW)
            tw = m_srcMaxW;
        rect[2] = tw;
    }
    if (m_srcMaxH != 0) {
        if (th >= m_srcMaxH)
            th = m_srcMaxH;
        rect[3] = th;
    }
    float u1 = 0.0f;
    float v1 = 0.0f;
    if (frame.texture != nullptr && frame.texture->isLinear()) {
        u1 = static_cast<float>(tw);
        v1 = static_cast<float>(th);
    } else {
        // FILD +0x30, FIDIV width (the movie's size over the texture's).
        u1 = static_cast<float>(static_cast<X87>(m_width) / static_cast<X87>(tw));
        v1 = static_cast<float>(static_cast<X87>(m_height) / static_cast<X87>(th));
    }
    if (batch != nullptr)
        batch->drawTexturedRect(frame.texture, static_cast<float>(m_srcU), static_cast<float>(m_srcV), u1, v1,
                                rect, std::bit_cast<std::uint32_t>(m_color), m_blend);
    return true;
}

} // namespace ma::engine
