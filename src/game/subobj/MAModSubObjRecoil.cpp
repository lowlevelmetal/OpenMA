#include "game/subobj/MAModSubObjRecoil.h"

#include "core/StringUtil.h"
#include "core/X87.h"
#include "engine/core/GameTimer.h"

#include <array>

namespace ma::game {

namespace {

// The barrel type names of MA 0x00152090 and MA 0x00152370 (the strings
// 0x003018d8.. 0x00301820), by bit; bit 0 has none. "Gause Heavy" is spelled
// so in the original.
constexpr std::array<std::string_view, 16> kBarrelTypes = {
    "",
    "AutoCannon Light",
    "AutoCannon Med",
    "AutoCannon Heavy",
    "Laser Light",
    "Laser Med",
    "Laser Heavy",
    "Gauss Light",
    "Gauss Med",
    "Gause Heavy",
    "PPC Light",
    "PPC Med",
    "PPC Heavy",
    "Missile Short",
    "Missile Long",
    "Laser Pulse",
};

// The bit of a barrel type name, 0 for none (the names are compared in the
// table's order, as the original's chain of _stricmp calls does).
int barrelBit(std::string_view type) {
    for (std::size_t bit = 1; bit < kBarrelTypes.size(); ++bit) {
        if (str::iequals(type, kBarrelTypes[bit]))
            return static_cast<int>(bit);
    }
    return 0;
}

} // namespace

// MA 0x00151d60 MAModSubObjRecoil::SignCrossed
bool MAModSubObjRecoil::signCrossed(float a, float b, float c, float d, float e, float f) {
    if (X87(d) * X87(a) < 0.0)
        return true;
    if (X87(e) * X87(b) < 0.0)
        return true;
    return X87(f) * X87(c) < 0.0;
}

// OpenMA: the step inlined in MA 0x00152b10 MAModSubObjRotRecoil::SnapOut,
// MA 0x00152ca0 MAModSubObjRotRecoil::Tick and MA 0x00153e30 (the
// MAModSubObjPosSnap tick).
void MAModSubObjRecoil::easeToward(Vec3& current, const Vec3& target, float speed) {
    const X87 dx = X87(target.x) - X87(current.x);
    const X87 dy = X87(target.y) - X87(current.y);
    const float dz = static_cast<float>(X87(target.z) - X87(current.z));
    const float scaledX = static_cast<float>(dx * X87(speed));
    const X87 scaledY = dy * X87(speed);
    const X87 scaledZ = X87(dz) * X87(speed);
    const X87 dt = engine::gameTimer().frameDt(); // 0x364600
    const float stepX = static_cast<float>(X87(scaledX) * dt);
    const float stepY = static_cast<float>(scaledY * dt);
    const X87 stepZ = scaledZ * dt;
    current.x = static_cast<float>(X87(stepX) + X87(current.x));
    current.y = static_cast<float>(X87(stepY) + X87(current.y));
    current.z = static_cast<float>(stepZ + X87(current.z));
}

// MA 0x00152090 MAModSubObjRecoil::ParseBarrelType, MA 0x00151cd0 (the bit
// set or cleared)
bool MAModSubObjRecoil::setBarrelType(std::uint32_t& bits, std::string_view type, bool on) {
    const int bit = barrelBit(type);
    if (bit == 0)
        return false;
    if (on)
        bits |= 1u << bit;
    else
        bits &= ~(1u << bit);
    return true;
}

// MA 0x00152370 (unnamed; OpenMA: GetBarrelType)
bool MAModSubObjRecoil::barrelType(std::uint32_t bits, std::string_view type, std::uint32_t& on) {
    const int bit = barrelBit(type);
    if (bit == 0)
        return false;
    on = (bits >> bit) & 1u;
    return true;
}

} // namespace ma::game
