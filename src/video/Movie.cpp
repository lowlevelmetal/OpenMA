#include "video/Movie.h"

#include "core/Log.h"

#include <algorithm>
#include <format>

namespace ma::video {

std::unique_ptr<Movie> Movie::open(std::shared_ptr<const RandomAccessFile> file, const MovieOptions& options,
                                   std::string* error) {
    if (!file) {
        if (error)
            *error = "no file";
        return nullptr;
    }
    if (options.preload) {
        auto data = file->readAll();
        if (data.size() != file->size()) {
            if (error)
                *error = "cannot read the movie";
            return nullptr;
        }
        file = std::make_shared<MemoryFile>(std::move(data));
    }
    auto bink = BinkFile::read(*file, error);
    if (!bink)
        return nullptr;

    std::unique_ptr<Movie> movie(new Movie());
    movie->m_file = std::move(file);
    movie->m_bink = std::make_shared<const BinkFile>(std::move(*bink));
    const BinkFile& b = *movie->m_bink;
    if (!movie->m_video.init(b.fourcc(), b.videoFlags(), b.width(), b.height(), error))
        return nullptr;
    if (options.frameRateNum && options.frameRateDen) {
        movie->m_fpsNum = options.frameRateNum;
        movie->m_fpsDen = options.frameRateDen;
    } else {
        movie->m_fpsNum = b.fpsNumerator();
        movie->m_fpsDen = b.fpsDenominator();
    }
    movie->m_loop = options.loop;
    movie->m_paused = options.paused;

    std::vector<std::uint32_t> ids;
    if (options.audioTrackIds)
        ids = *options.audioTrackIds;
    else
        for (const BinkAudioTrack& t : b.audioTracks())
            ids.push_back(t.id);
    if (!ids.empty()) {
        movie->m_audio = MovieAudio::open(movie->m_file, movie->m_bink, ids, movie->m_fpsNum, movie->m_fpsDen,
                                          &movie->m_audioError);
        if (movie->m_audio) {
            movie->m_audio->setLooping(movie->m_loop);
            movie->m_audio->setPaused(movie->m_paused);
        } else {
            log::warn("video: playing without sound: {}", movie->m_audioError);
        }
    }
    return movie;
}

Movie::~Movie() = default;

double Movie::frameTime(std::int64_t frame) const {
    return static_cast<double>(frame) * static_cast<double>(m_fpsDen) / static_cast<double>(m_fpsNum);
}

bool Movie::frameDue() const {
    return !ended() && frameCount() > 0 && frameTime(m_timeline) <= m_clock;
}

bool Movie::catchUp(std::string* error) {
    // A looping movie more than two passes behind its clock (the clock
    // jumped, or a damaged frame rate) skips the whole passes in between:
    // decoding them would end on the same frame with the same picture.
    const std::int64_t count = frameCount();
    if (m_loop && count > 0 && frameDue()) {
        const double behind = m_clock * static_cast<double>(m_fpsNum) / static_cast<double>(m_fpsDen) -
                              static_cast<double>(m_timeline);
        if (behind > 2.0 * static_cast<double>(count) && behind < 9e15)
            m_timeline += (static_cast<std::int64_t>(behind / static_cast<double>(count)) - 1) * count;
    }
    bool changed = false;
    while (frameDue()) {
        std::string err;
        if (!decodeNext(&err))
            break;
        changed = true;
        if (!err.empty() && error && error->empty())
            *error = std::move(err);
    }
    return changed;
}

bool Movie::advance(double seconds, std::string* error) {
    if (!m_paused)
        m_clock += seconds;
    return catchUp(error);
}

bool Movie::syncTo(double seconds, std::string* error) {
    m_clock = seconds;
    return catchUp(error);
}

void Movie::setPaused(bool paused) {
    m_paused = paused;
    if (m_audio)
        m_audio->setPaused(paused);
}

void Movie::setLooping(bool loop) {
    m_loop = loop;
    if (m_audio)
        m_audio->setLooping(loop);
}

bool Movie::decodeFrame(int index, std::string* error) {
    m_decoderAt = index;
    m_pictureStale = true;
    const auto frame = static_cast<std::uint32_t>(index);
    std::string err;
    if (!m_bink->readFrame(*m_file, frame, m_frameData, &err) ||
        !m_bink->splitFrame(m_frameData, m_packets, &err) || !m_video.decode(m_packets.video, &err)) {
        if (error)
            *error = std::format("frame {}: {}", index, err);
        return false;
    }
    return true;
}

bool Movie::decodeNext(std::string* error) {
    if (m_next >= frameCount()) {
        if (!m_loop || frameCount() == 0)
            return false;
        m_next = 0;
    }
    const int index = m_next;
    decodeFrame(index, error);
    m_current = index;
    ++m_next;
    ++m_timeline;
    return true;
}

bool Movie::gotoFrame(int frame, std::string* error) {
    if (frame < 0 || frame >= frameCount()) {
        if (error)
            *error = std::format("frame {} out of range (0..{})", frame, frameCount() - 1);
        return false;
    }
    const int key = static_cast<int>(m_bink->keyframeAtOrBefore(static_cast<std::uint32_t>(frame)));
    // Decoding on from the frame the decoder holds is valid whatever
    // keyframes lie between; it is shorter when that frame is past the
    // keyframe.
    int from = key;
    if (m_decoderAt >= key && m_decoderAt <= frame)
        from = m_decoderAt + 1;
    bool ok = true;
    for (int i = from; i <= frame; ++i) {
        std::string err;
        if (!decodeFrame(i, &err) && ok) {
            ok = false;
            if (error)
                *error = std::move(err);
        }
    }
    m_current = frame;
    m_next = frame + 1;
    m_timeline = frame + 1;
    m_clock = frameTime(frame);
    if (m_audio)
        m_audio->seek(static_cast<std::uint32_t>(frame));
    return ok;
}

const YuvFrame& Movie::picture() const {
    if (m_pictureStale) {
        m_video.picture(m_picture);
        m_pictureStale = false;
    }
    return m_picture;
}

} // namespace ma::video
