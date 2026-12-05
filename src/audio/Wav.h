#pragma once

// RIFF/WAVE files written by OpenMA's tools (matool bank extract). The game
// itself only reads loose WAV files as a fallback for paths missing from the
// banks (MA 0x33270..0x33530 WaveFile), which the SoundMgr port brings.

#include "audio/WaveFormat.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace ma::audio {

// The RIFF header and fmt chunk of a WAV holding `dataBytes` bytes of data in
// `format`, up to the "data" chunk header; the data follows it. PCM with more
// than two channels is written as WAVE_FORMAT_EXTENSIBLE with the Xbox's
// channel order (front left, front right, centre, LFE, back left, back
// right); Xbox ADPCM keeps its tag with cbSize 2 and 64 samples per block.
// When dataBytes is odd the caller writes a pad byte after the data.
std::vector<std::byte> wavHeader(const WaveFormat& format, std::uint32_t dataBytes);

// A whole WAV file of 16-bit PCM frames.
std::vector<std::byte> makeWav(int channels, int sampleRate, std::span<const std::int16_t> samples);

} // namespace ma::audio
