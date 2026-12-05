#pragma once

// Volume units.
//
// The game's sound code keeps every volume as a linear integer 0..0xffff and
// turns it into DirectSound millibels through a 16384-entry table (MA
// 0x33db38), so every halving of the value is -10 dB:
//   table[i] = max(-10000, trunc(1000 * log2(i / 16384)))
// DirectSound adds the millibel terms of a voice (volume, headroom, mix-bin
// volume, 3D attenuation) and the hardware applies the sum in 1/64 dB steps.

#include <array>
#include <cstdint>

namespace ma::audio {

inline constexpr std::int32_t kMinMillibels = -10000; // DSBVOLUME_MIN
inline constexpr std::int32_t kMaxMillibels = 0;      // DSBVOLUME_MAX
inline constexpr std::size_t kVolumeTableSize = 16384;

// MA 0x33db38: the table, indexed by volume >> 2.
const std::array<std::int16_t, kVolumeTableSize>& volumeTable();

// MA 0x33570 VolumeToMillibels: a game volume (0..0xffff) in millibels.
// Below 0 gives the first entry (-10000), above 0xffff the last (0).
std::int32_t volumeToMillibels(std::int32_t volume);

// The hardware's attenuation code for one mix bin of a voice: the sum of the
// voice's millibel terms in 1/64 dB steps, (-level * 64) / 100 in unsigned
// 32-bit arithmetic, at most 0xfff. Follows the XDK DSOUND library's voice
// volume conversion (MA 0x296fc9), including its quirk that a positive sum
// wraps around to the maximum attenuation.
std::uint32_t attenuationCode(std::int64_t levelMillibels);
inline constexpr std::uint32_t kMaxAttenuationCode = 0xfff;

// The linear gain of an attenuation code: 10^(-code / 64 / 20); the maximum
// code is silence (inferred: the MCPX documentation is not public; 0xfff is
// the code DirectSound writes for DSBVOLUME_MIN).
float attenuationGain(std::uint32_t code);

// The linear gain of a millibel level, through the hardware's code.
inline float millibelsToGain(std::int64_t levelMillibels) {
    return attenuationGain(attenuationCode(levelMillibels));
}

} // namespace ma::audio
