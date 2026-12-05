#include "audio/PcmBuffer.h"

#include "audio/XboxAdpcm.h"
#include "core/File.h"

namespace ma::audio {

bool decodeAppend(const WaveFormat& format, std::span<const std::byte> data, std::vector<std::int16_t>& out,
                  std::string* error) {
    if (!isPlayableFormat(format, error))
        return false;
    const std::size_t ch = format.channels;
    const std::size_t old = out.size();
    if (format.isXboxAdpcm()) {
        const std::size_t blocks = adpcm::blockCount(data.size(), format.channels);
        out.resize(old + blocks * adpcm::kSamplesPerBlock * ch);
        adpcm::decode(data, format.channels, std::span<std::int16_t>(out).subspan(old));
        return true;
    }
    const std::size_t frames = data.size() / format.blockAlign;
    out.resize(old + frames * ch);
    std::int16_t* dst = out.data() + old;
    if (format.bitsPerSample == 16) {
        for (std::size_t i = 0; i < frames * ch; ++i)
            dst[i] = loadLE<std::int16_t>(data.data() + 2 * i);
    } else {
        // 8-bit PCM is unsigned with 128 as silence.
        for (std::size_t i = 0; i < frames * ch; ++i)
            dst[i] = static_cast<std::int16_t>((static_cast<int>(data[i]) - 128) * 256);
    }
    return true;
}

std::optional<PcmBuffer> PcmBuffer::decode(const WaveFormat& format, std::span<const std::byte> data,
                                           std::string* error) {
    PcmBuffer pcm;
    if (!decodeAppend(format, data, pcm.samples, error))
        return std::nullopt;
    pcm.channels = format.channels;
    pcm.sampleRate = static_cast<int>(format.samplesPerSec);
    return pcm;
}

} // namespace ma::audio
