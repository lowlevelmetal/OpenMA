#include "engine/render/mgTexture.h"

namespace ma::engine {

// MA 0x0003e7e0. The power-of-two test is (v & (v - 1)) == 0, which 0
// passes; the halving is an arithmetic shift of the values as ints.
std::int32_t levelsDownTo4x4(std::uint32_t width, std::uint32_t height) {
    if ((width & (width - 1)) != 0 || (height & (height - 1)) != 0)
        return 1;
    std::int32_t w = static_cast<std::int32_t>(width);
    std::int32_t h = static_cast<std::int32_t>(height);
    std::int32_t levels = 0;
    if (w > 3) {
        while (h > 3) {
            w >>= 1;
            ++levels;
            h >>= 1;
            if (w < 4)
                return levels;
        }
    }
    return levels;
}

} // namespace ma::engine
