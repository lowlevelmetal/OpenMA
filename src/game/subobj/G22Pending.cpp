// Unit G22's pending stubs (game/subobj/G22Pending.h). Field reads cite the
// constructor of the class that owns the field; vtable calls say which slot.
#include "game/subobj/G22Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG22 {

// --- G05 ---------------------------------------------------------------------------

bool MAMech_resourceActive(engine::MoeEntity& mech, std::int32_t type) {
    (void)mech;
    (void)type;
    MA_PENDING(0x000ef020, "MAMech resource in use (+0x4c0 + type)");
    return false;
}

std::int32_t MAMech_heatPercent(const engine::MoeEntity& mech) {
    (void)mech;
    MA_PENDING(0x000f3cd0, "MAMech +0x59c (the heat percent)");
    return 0;
}

MechArmor* MAMech_armor(const engine::MoeEntity& mech) {
    (void)mech;
    MA_PENDING(0x000f3cd0, "MAMech +0x1e4 (the location armour)");
    return nullptr;
}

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

// --- G13 ---------------------------------------------------------------------------

moe::Variant Variant_fromTransform(const Transform& transform) {
    (void)transform;
    MA_PENDING(0x0011d640, "Variant::Variant(Transform)");
    return {};
}

Transform Variant_asTransform(const moe::Variant& value) {
    (void)value;
    MA_PENDING(0x0011eff0, "Variant::AsTransform");
    Transform t;
    t.setIdentityEuler();
    return t;
}

} // namespace ma::game::pendingG22
