// Unit G13's pending stubs (game/ai/G13Pending.h). Field accesses cite the
// constructor of the class that owns the field.
#include "game/ai/G13Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG13 {

// --- G18 ---------------------------------------------------------------------------

std::uint32_t MAEnvironment_getPrecipEffectId(engine::MoeEntity* /*environment*/) {
    MA_PENDING(0x000d4cb0, "MAEnvironment::GetPrecipEffectID");
    return 0;
}

bool MAEnvironment_rainEffect() {
    MA_PENDING(0x000da690, "g_rainEffect 0x387d0c (MAEnvironment::LoadProperties)");
    return false;
}

// --- G11 ---------------------------------------------------------------------------

void MAAIBrain_setAIGroup(MAAIBrain* /*brain*/, engine::MoeEntity* /*group*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x174 (the AI group)");
}

} // namespace ma::game::pendingG13
