#pragma once

// MA 0x00042370 (in unit E04's range; its one caller is the material loader
// MA 0x00043050, unit E05): a material's "base_tiling" key, whose text names
// the texture addressing of each axis. The original writes the material's
// +0xac (U) and +0xb0 (V); OpenMA's takes them as arguments.

#include <cstdint>

namespace ma::fmt {
class IniFile;
}

namespace ma::engine {

// The addressing values (D3DTADDRESS_WRAP, MIRROR, CLAMP).
inline constexpr std::int32_t kTilingWrap = 1;
inline constexpr std::int32_t kTilingMirror = 2;
inline constexpr std::int32_t kTilingClamp = 3;

// False without the key. Each axis's words are looked for in the order
// WRAP, MIRROR, CLAMP (strstr, case-sensitive); the last found wins and an
// axis without one keeps its value.
bool parseBaseTiling(fmt::IniFile& ini, std::int32_t* addressU, std::int32_t* addressV);

} // namespace ma::engine
