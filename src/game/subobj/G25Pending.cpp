// Unit G25's pending stubs (game/subobj/G25Pending.h).
#include "game/subobj/G25Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG25 {

// --- G23 ---------------------------------------------------------------------------------

engine::VertexShaderRef* TreeRustleShader_Create() {
    MA_PENDING(0x00194c80, "TreeRustleShader::Create");
    return nullptr;
}

void TreeRustleShader_setOrigin(engine::VertexShaderRef* /*shader*/, const Vec3& /*position*/) {
    MA_PENDING(0x00194e90, "TreeRustleShader origin (+0x44)");
}

void TreeRustleShader_setStiffness(engine::VertexShaderRef* /*shader*/, float /*stiffness*/) {
    MA_PENDING(0x00194e30, "TreeRustleShader stiffness (+0x14)");
}

void TreeRustleShader_setFrequency(engine::VertexShaderRef* /*shader*/, float /*frequency*/) {
    MA_PENDING(0x00194e50, "TreeRustleShader frequency (+0x24)");
}

void TreeRustleShader_setScale(engine::VertexShaderRef* /*shader*/, float /*x*/, float /*y*/, float /*z*/) {
    MA_PENDING(0x00194e70, "TreeRustleShader scale (+0x34)");
}

void TreeRustleShader_setRampDistance(engine::VertexShaderRef* /*shader*/, float /*distance*/) {
    MA_PENDING(0x00194ef0, "TreeRustleShader ramp distance (+0x50)");
}

void TreeRustleShader_setMinBrightness(engine::VertexShaderRef* /*shader*/, float /*brightness*/) {
    MA_PENDING(0x00194ed0, "TreeRustleShader minimum brightness (+0x70)");
}

void TreeRustleShader_setMaxBrightness(engine::VertexShaderRef* /*shader*/, float /*brightness*/) {
    MA_PENDING(0x00194eb0, "TreeRustleShader maximum brightness (+0x60)");
}

// --- G17 ---------------------------------------------------------------------------------

X87 MATerrain_GetHeight(const Vec3& /*position*/) {
    MA_PENDING(0x000de590, "MATerrain::GetHeight");
    return 0.0;
}

// --- G18 ---------------------------------------------------------------------------------

bool MAEnvironment_precipEnabled() {
    MA_PENDING(0x000d4e60, "MAEnvironment::SetPrecipEnabled (g_precipEnabled 0x387d0d)");
    return false;
}

float MAEnvironment_precipIntensity() {
    MA_PENDING(0x000d4e30, "MAEnvironment::SetPrecipIntensity (g_precipIntensity 0x387d10)");
    return 0.0f;
}

} // namespace ma::game::pendingG25
