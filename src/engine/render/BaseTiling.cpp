#include "engine/render/BaseTiling.h"

#include "fmt/IniFile.h"

#include <string_view>

namespace ma::engine {

// MA 0x00042370 (the original also calls strstr for the other word of each
// pair after a hit and drops the result)
bool parseBaseTiling(fmt::IniFile& ini, std::int32_t* addressU, std::int32_t* addressV) {
    const auto value = ini.findKey("base_tiling");
    if (!value)
        return false;
    const std::string_view text = *value;
    if (text.find("U_WRAP") != std::string_view::npos)
        *addressU = kTilingWrap;
    if (text.find("U_MIRROR") != std::string_view::npos)
        *addressU = kTilingMirror;
    if (text.find("U_CLAMP") != std::string_view::npos)
        *addressU = kTilingClamp;
    if (text.find("V_WRAP") != std::string_view::npos)
        *addressV = kTilingWrap;
    if (text.find("V_MIRROR") != std::string_view::npos)
        *addressV = kTilingMirror;
    if (text.find("V_CLAMP") != std::string_view::npos)
        *addressV = kTilingClamp;
    return true;
}

} // namespace ma::engine
