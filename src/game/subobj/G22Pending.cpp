// Unit G22's pending stubs (game/subobj/G22Pending.h). Field reads cite the
// constructor of the class that owns the field; vtable calls say which slot.
#include "game/subobj/G22Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG22 {

// --- G18 ---------------------------------------------------------------------------

bool MAEnvironment_precipEnabled() {
    MA_PENDING(0x000d4e60, "MAEnvironment::SetPrecipEnabled (g_precipEnabled 0x387d0d)");
    return false;
}

float MAEnvironment_precipIntensity() {
    MA_PENDING(0x000d4e30, "MAEnvironment::SetPrecipIntensity (g_precipIntensity 0x387d10)");
    return 0.0f;
}

bool MAEnvironment_rainEffect() {
    MA_PENDING(0x000da690, "MAEnvironment::LoadProperties (g_rainEffect 0x387d0c)");
    return false;
}

MAEnvironment* MAEnvironment_Get() {
    MA_PENDING(0x000d4ee0, "MAEnvironment::Get");
    return nullptr;
}

std::array<float, 4> MAEnvironment_GetDirectionalColor(MAEnvironment* environment) {
    (void)environment;
    MA_PENDING(0x000d4e00, "MAEnvironment::GetDirectionalColor");
    return {};
}

} // namespace ma::game::pendingG22
