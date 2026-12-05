#include "audio/Volume.h"

#include "core/Libm.h"

#include <algorithm>
#include <cmath>

namespace ma::audio {
namespace {

// MA 0x33db38: initialised data in the executable; its 16384 entries are
// exactly this formula (checked against the retail executable by
// test_parity_audio). log2 is OpenMA's own, the same on every platform; no
// entry lies close enough to an integer for its last bits to matter.
std::array<std::int16_t, kVolumeTableSize> buildVolumeTable() {
    std::array<std::int16_t, kVolumeTableSize> table{};
    for (std::size_t i = 0; i < kVolumeTableSize; ++i) {
        double mb = static_cast<double>(kMinMillibels);
        if (i != 0)
            mb = std::max(mb, std::trunc(1000.0 * libm::log2(static_cast<double>(i) / 16384.0)));
        table[i] = static_cast<std::int16_t>(mb);
    }
    return table;
}

std::array<float, kMaxAttenuationCode + 1> buildGainTable() {
    std::array<float, kMaxAttenuationCode + 1> table{};
    for (std::uint32_t code = 0; code < kMaxAttenuationCode; ++code)
        table[code] = static_cast<float>(libm::pow(10.0, -static_cast<double>(code) / (64.0 * 20.0)));
    table[kMaxAttenuationCode] = 0.0f;
    return table;
}

} // namespace

const std::array<std::int16_t, kVolumeTableSize>& volumeTable() {
    static const std::array<std::int16_t, kVolumeTableSize> table = buildVolumeTable();
    return table;
}

// MA 0x33570 VolumeToMillibels
std::int32_t volumeToMillibels(std::int32_t volume) {
    const auto& table = volumeTable();
    if (volume > 0xffff)
        return table[kVolumeTableSize - 1];
    if (volume < 0)
        return table[0];
    return table[static_cast<std::size_t>(volume) >> 2];
}

// DSOUND 0x296fc9: attenuation = -(sum of terms), then * 64 / 100, clamped.
std::uint32_t attenuationCode(std::int64_t levelMillibels) {
    const auto attenuation = static_cast<std::uint32_t>(-levelMillibels);
    return std::min((attenuation << 6) / 100u, kMaxAttenuationCode);
}

float attenuationGain(std::uint32_t code) {
    static const std::array<float, kMaxAttenuationCode + 1> table = buildGainTable();
    return table[std::min(code, kMaxAttenuationCode)];
}

} // namespace ma::audio
