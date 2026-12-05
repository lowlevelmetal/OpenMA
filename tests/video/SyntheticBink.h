#pragma once

// Builds small Bink 1 files for the tests: revision 'k' video whose planes
// are filled with one value each (the decoder's plane-fill path), and DCT
// audio tracks of silent blocks (zero coefficients).

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace ma::test {

// Writes bits first-bit-lowest, as Bink's little-endian bit reader reads.
class BitWriter {
public:
    void put(std::uint32_t value, int bits) {
        for (int i = 0; i < bits; ++i) {
            if ((m_bits & 7) == 0)
                m_bytes.push_back(0);
            if ((value >> i) & 1)
                m_bytes.back() = static_cast<std::uint8_t>(m_bytes.back() | (1u << (m_bits & 7)));
            ++m_bits;
        }
    }
    void align32() {
        while (m_bits & 31)
            put(0, 1);
    }
    std::size_t bits() const { return m_bits; }
    const std::vector<std::uint8_t>& bytes() const { return m_bytes; }

private:
    std::vector<std::uint8_t> m_bytes;
    std::size_t m_bits = 0;
};

inline void putU32(std::vector<std::byte>& out, std::uint32_t v) {
    for (int i = 0; i < 4; ++i)
        out.push_back(static_cast<std::byte>((v >> (8 * i)) & 0xFF));
}
inline void putU16(std::vector<std::byte>& out, std::uint16_t v) {
    out.push_back(static_cast<std::byte>(v & 0xFF));
    out.push_back(static_cast<std::byte>(v >> 8));
}
inline void putU32At(std::vector<std::byte>& out, std::size_t at, std::uint32_t v) {
    for (int i = 0; i < 4; ++i)
        out[at + static_cast<std::size_t>(i)] = static_cast<std::byte>((v >> (8 * i)) & 0xFF);
}

// A video packet of revision 'k' (no alpha): the 32 bits revisions 'i' and
// later skip, then each plane as one fill flag and value, padded to 32
// bits. Planes come Y, Cr, Cb (revisions 'h' and later swap the chroma).
inline std::vector<std::byte> fillVideoPacket(std::uint8_t y, std::uint8_t cb, std::uint8_t cr) {
    std::vector<std::byte> p;
    putU32(p, 0);
    for (std::uint8_t v : {y, cr, cb})
        putU32(p, 1u | (static_cast<std::uint32_t>(v) << 1));
    return p;
}

// A DCT audio packet of `blocks` silent blocks for a track of `channels`
// channels at 44.1 kHz or more (2048-point blocks of 25 bands, 1920 new
// samples each), announcing `announcedSamples` samples per channel.
inline std::vector<std::byte> silentAudioPacket(int channels, int blocks, std::uint32_t announcedSamples) {
    BitWriter w;
    w.put(announcedSamples * 2u * static_cast<std::uint32_t>(channels), 32);
    for (int b = 0; b < blocks; ++b) {
        w.put(0, 2);
        for (int ch = 0; ch < channels; ++ch) {
            w.put(0, 29); // coeffs[0]: exponent, mantissa, sign
            w.put(0, 29); // coeffs[1]
            for (int band = 0; band < 25; ++band)
                w.put(0, 8);
            for (int i = 2; i < 2048; i += 8) {
                w.put(0, 1); // a run of 8
                w.put(0, 4); // width 0: zeros
            }
        }
        w.align32();
    }
    std::vector<std::byte> p;
    for (std::uint8_t c : w.bytes())
        p.push_back(static_cast<std::byte>(c));
    return p;
}

struct SyntheticTrack {
    std::uint32_t id = 0;
    std::uint16_t rate = 48000;
    std::uint16_t flags = 0x5000; // DCT, 16-bit
    std::uint32_t maxDecoded = 0;
};

struct SyntheticFrame {
    bool keyframe = false;
    std::vector<std::vector<std::byte>> audio; // one per track (empty: no packet)
    std::vector<std::byte> video;
};

// A 'BIKk' file.
inline std::vector<std::byte> buildBink(std::uint32_t width, std::uint32_t height, std::uint32_t fpsNum,
                                        std::uint32_t fpsDen, std::span<const SyntheticTrack> tracks,
                                        std::span<const SyntheticFrame> frames) {
    std::vector<std::byte> f;
    putU32(f, 0x6B4B4942); // "BIKk"
    putU32(f, 0);          // file size - 8, below
    putU32(f, static_cast<std::uint32_t>(frames.size()));
    putU32(f, 0); // largest frame, below
    putU32(f, 0);
    putU32(f, width);
    putU32(f, height);
    putU32(f, fpsNum);
    putU32(f, fpsDen);
    putU32(f, 0); // video flags
    putU32(f, static_cast<std::uint32_t>(tracks.size()));
    putU32(f, 0); // revision 'k''s extra field
    for (const auto& t : tracks)
        putU32(f, t.maxDecoded);
    for (const auto& t : tracks) {
        putU16(f, t.rate);
        putU16(f, t.flags);
    }
    for (const auto& t : tracks)
        putU32(f, t.id);
    const std::size_t index = f.size();
    f.resize(f.size() + 4 * std::max<std::size_t>(frames.size(), 1));
    std::uint32_t largest = 0;
    for (std::size_t i = 0; i < frames.size(); ++i) {
        const std::size_t start = f.size();
        putU32At(f, index + 4 * i, static_cast<std::uint32_t>(start) | (frames[i].keyframe ? 1u : 0u));
        for (std::size_t t = 0; t < tracks.size(); ++t) {
            const auto& packet = t < frames[i].audio.size() ? frames[i].audio[t] : std::vector<std::byte>{};
            putU32(f, static_cast<std::uint32_t>(packet.size()));
            f.insert(f.end(), packet.begin(), packet.end());
        }
        f.insert(f.end(), frames[i].video.begin(), frames[i].video.end());
        largest = std::max(largest, static_cast<std::uint32_t>(f.size() - start));
    }
    putU32At(f, 4, static_cast<std::uint32_t>(f.size() - 8));
    putU32At(f, 12, largest);
    return f;
}

} // namespace ma::test
