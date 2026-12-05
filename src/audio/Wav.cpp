#include "audio/Wav.h"

#include <cstring>

namespace ma::audio {
namespace {

void put16(std::vector<std::byte>& out, std::uint16_t v) {
    out.push_back(static_cast<std::byte>(v & 0xFF));
    out.push_back(static_cast<std::byte>(v >> 8));
}

void put32(std::vector<std::byte>& out, std::uint32_t v) {
    for (int i = 0; i < 4; ++i)
        out.push_back(static_cast<std::byte>((v >> (8 * i)) & 0xFF));
}

void putTag(std::vector<std::byte>& out, const char (&tag)[5]) {
    for (int i = 0; i < 4; ++i)
        out.push_back(static_cast<std::byte>(tag[i]));
}

std::uint32_t channelMask(int channels) {
    switch (channels) {
    case 3:
        return 0x7; // FL FR FC
    case 4:
        return 0x33; // FL FR BL BR
    case 5:
        return 0x37; // FL FR FC BL BR
    case 6:
        return 0x3F; // FL FR FC LFE BL BR
    default:
        return 0; // unspecified
    }
}

} // namespace

std::vector<std::byte> wavHeader(const WaveFormat& format, std::uint32_t dataBytes) {
    std::vector<std::byte> fmt(WaveFormat::kSize);
    WaveFormat f = format;
    if (f.isXboxAdpcm()) {
        f.cbSize = 2;
        f.write(fmt.data());
        put16(fmt, static_cast<std::uint16_t>(kAdpcmSamplesPerBlock));
    } else if (f.channels > 2) {
        f.formatTag = kFormatExtensible;
        f.cbSize = 22;
        f.write(fmt.data());
        put16(fmt, format.bitsPerSample); // wValidBitsPerSample
        put32(fmt, channelMask(format.channels));
        // KSDATAFORMAT_SUBTYPE_PCM 00000001-0000-0010-8000-00aa00389b71
        static constexpr unsigned char kPcmGuid[16] = {0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00,
                                                       0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71};
        for (unsigned char b : kPcmGuid)
            fmt.push_back(static_cast<std::byte>(b));
    } else {
        f.write(fmt.data());
        fmt.resize(16); // PCMWAVEFORMAT: no cbSize
    }

    std::vector<std::byte> out;
    putTag(out, "RIFF");
    put32(out, static_cast<std::uint32_t>(4 + 8 + fmt.size() + 8 + dataBytes + (dataBytes & 1)));
    putTag(out, "WAVE");
    putTag(out, "fmt ");
    put32(out, static_cast<std::uint32_t>(fmt.size()));
    out.insert(out.end(), fmt.begin(), fmt.end());
    putTag(out, "data");
    put32(out, dataBytes);
    return out;
}

std::vector<std::byte> makeWav(int channels, int sampleRate, std::span<const std::int16_t> samples) {
    const auto format =
        WaveFormat::pcm(static_cast<std::uint16_t>(channels), static_cast<std::uint32_t>(sampleRate), 16);
    const auto dataBytes = static_cast<std::uint32_t>(samples.size() * 2);
    std::vector<std::byte> out = wavHeader(format, dataBytes);
    out.reserve(out.size() + dataBytes);
    for (const std::int16_t s : samples)
        put16(out, static_cast<std::uint16_t>(s));
    return out;
}

} // namespace ma::audio
