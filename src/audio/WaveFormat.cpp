#include "audio/WaveFormat.h"

#include "core/File.h"

#include <cstring>
#include <format>

namespace ma::audio {
namespace {

void storeLE16(std::byte* p, std::uint16_t v) {
    p[0] = static_cast<std::byte>(v & 0xFF);
    p[1] = static_cast<std::byte>(v >> 8);
}

void storeLE32(std::byte* p, std::uint32_t v) {
    for (int i = 0; i < 4; ++i)
        p[i] = static_cast<std::byte>((v >> (8 * i)) & 0xFF);
}

bool fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
    return false;
}

} // namespace

WaveFormat WaveFormat::read(const std::byte* p) {
    WaveFormat f;
    f.formatTag = loadLE<std::uint16_t>(p + 0);
    f.channels = loadLE<std::uint16_t>(p + 2);
    f.samplesPerSec = loadLE<std::uint32_t>(p + 4);
    f.avgBytesPerSec = loadLE<std::uint32_t>(p + 8);
    f.blockAlign = loadLE<std::uint16_t>(p + 12);
    f.bitsPerSample = loadLE<std::uint16_t>(p + 14);
    f.cbSize = loadLE<std::uint16_t>(p + 16);
    return f;
}

void WaveFormat::write(std::byte* p) const {
    storeLE16(p + 0, formatTag);
    storeLE16(p + 2, channels);
    storeLE32(p + 4, samplesPerSec);
    storeLE32(p + 8, avgBytesPerSec);
    storeLE16(p + 12, blockAlign);
    storeLE16(p + 14, bitsPerSample);
    storeLE16(p + 16, cbSize);
}

std::uint64_t WaveFormat::framesIn(std::uint64_t bytes) const {
    if (blockAlign == 0)
        return 0;
    if (isXboxAdpcm())
        return bytes / blockAlign * kAdpcmSamplesPerBlock;
    return bytes / blockAlign;
}

WaveFormat WaveFormat::pcm(std::uint16_t channels, std::uint32_t rate, std::uint16_t bits) {
    WaveFormat f;
    f.formatTag = kFormatPcm;
    f.channels = channels;
    f.samplesPerSec = rate;
    f.bitsPerSample = bits;
    f.blockAlign = static_cast<std::uint16_t>(channels * bits / 8);
    f.avgBytesPerSec = rate * f.blockAlign;
    f.cbSize = 0;
    return f;
}

WaveFormat WaveFormat::xboxAdpcm(std::uint16_t channels, std::uint32_t rate) {
    WaveFormat f;
    f.formatTag = kFormatXboxAdpcm;
    f.channels = channels;
    f.samplesPerSec = rate;
    f.bitsPerSample = 4;
    f.blockAlign = static_cast<std::uint16_t>(kAdpcmBlockBytesPerChannel * channels);
    // DSOUND 0x294b08: (rate / 64) * 36, whatever the channel count. The
    // banks' own headers hold rate * alignment / 64, which their tool wrote.
    f.avgBytesPerSec = (rate >> 6) * kAdpcmBlockBytesPerChannel;
    f.cbSize = 2;
    return f;
}

bool isPlayableFormat(const WaveFormat& fmt, std::string* error) {
    if (fmt.channels < 1 || fmt.channels > 8)
        return fail(error, std::format("unsupported channel count {}", fmt.channels));
    if (fmt.samplesPerSec < 1 || fmt.samplesPerSec > 192000)
        return fail(error, std::format("unsupported sample rate {}", fmt.samplesPerSec));
    if (fmt.isPcm()) {
        if (fmt.bitsPerSample != 8 && fmt.bitsPerSample != 16)
            return fail(error, std::format("unsupported PCM sample size {} bits", fmt.bitsPerSample));
        if (fmt.blockAlign != fmt.channels * fmt.bitsPerSample / 8)
            return fail(error, std::format("PCM block alignment {} does not match {} channels of {} bits",
                                           fmt.blockAlign, fmt.channels, fmt.bitsPerSample));
        return true;
    }
    if (fmt.isXboxAdpcm()) {
        if (fmt.bitsPerSample != 4)
            return fail(error, std::format("Xbox ADPCM with {} bits per sample", fmt.bitsPerSample));
        if (fmt.blockAlign != kAdpcmBlockBytesPerChannel * fmt.channels)
            return fail(error, std::format("Xbox ADPCM block alignment {} for {} channels", fmt.blockAlign,
                                           fmt.channels));
        return true;
    }
    return fail(error, std::format("unsupported format tag {:#06x}", fmt.formatTag));
}

std::string describe(const WaveFormat& fmt) {
    if (fmt.isXboxAdpcm())
        return std::format("ADPCM {}ch {} Hz", fmt.channels, fmt.samplesPerSec);
    if (fmt.isPcm())
        return std::format("PCM{} {}ch {} Hz", fmt.bitsPerSample, fmt.channels, fmt.samplesPerSec);
    return std::format("tag {:#06x} {}ch {} Hz", fmt.formatTag, fmt.channels, fmt.samplesPerSec);
}

} // namespace ma::audio
