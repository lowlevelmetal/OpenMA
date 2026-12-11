// Unit G24's pending stubs (game/subobj/G24Pending.h). Field accesses cite
// the constructor of the class that owns the field.
#include "game/subobj/G24Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG24 {

// --- G23 ---------------------------------------------------------------------------

engine::VertexShaderRef* ModifierShaderA_create() {
    MA_PENDING(0x00194750, "ModifierShaderA::Create");
    return nullptr;
}

void ModifierShaderA_setScale(engine::VertexShaderRef* shader, float scale) {
    (void)shader;
    (void)scale;
    MA_PENDING(0x001946d0, "ModifierShaderA +0x30 (the scaling factor)");
}

void ModifierShaderA_setSpecularPower(engine::VertexShaderRef* shader, float power) {
    (void)shader;
    (void)power;
    MA_PENDING(0x00194750, "ModifierShaderA +0x34 (the specular power; MA 0x001946e0, an ICF setter)");
}

void ModifierShaderA_setColor(engine::VertexShaderRef* shader, std::uint32_t argb) {
    (void)shader;
    (void)argb;
    MA_PENDING(0x00194750, "ModifierShaderA +0x2c (the colour; MA 0x00213080, an ICF setter)");
}

void ModifierShaderA_setConeAxis(engine::VertexShaderRef* shader, const Vec3& axis) {
    (void)shader;
    (void)axis;
    MA_PENDING(0x001946f0, "ModifierShaderA +0x10 (the cone axis)");
}

void ModifierShaderA_setConeEnabled(engine::VertexShaderRef* shader, bool enabled) {
    (void)shader;
    (void)enabled;
    MA_PENDING(0x00194750, "ModifierShaderA +0x38 (the cone is used)");
}

void ModifierShaderA_setPositiveFalloff(engine::VertexShaderRef* shader, float power, float factor) {
    (void)shader;
    (void)power;
    (void)factor;
    MA_PENDING(0x00194710, "ModifierShaderA +0x1c/+0x20 (the positive falloff)");
}

void ModifierShaderA_setNegativeFalloff(engine::VertexShaderRef* shader, float power, float factor) {
    (void)shader;
    (void)power;
    (void)factor;
    MA_PENDING(0x00194730, "ModifierShaderA +0x24/+0x28 (the negative falloff)");
}

// --- G05 ---------------------------------------------------------------------------

float MAMech_currentHeat(const engine::MoeEntity& mech) {
    (void)mech;
    MA_PENDING(0x000f3cd0, "MAMech +0x598 (the current heat)");
    return 0.0f;
}

float MAMech_effectiveMaxHeat(const engine::MoeEntity& mech) {
    (void)mech;
    MA_PENDING(0x000f3cd0, "MAMech +0x590 (the effective maximum heat)");
    return 20.0f;
}

// --- G18 ---------------------------------------------------------------------------

MAEnvironment* MAEnvironment_Get() {
    MA_PENDING(0x000d4ee0, "MAEnvironment::Get");
    return nullptr;
}

std::array<float, 4> MAEnvironment_GetDirectionalColor(MAEnvironment* environment) {
    (void)environment;
    MA_PENDING(0x000d4e00, "MAEnvironment::GetDirectionalColor");
    return {};
}

} // namespace ma::game::pendingG24
