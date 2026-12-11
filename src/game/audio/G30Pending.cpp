// Unit G30's pending stubs (game/audio/G30Pending.h). Field reads cite the
// constructor of the class that owns the field; vtable calls say which slot.
#include "game/audio/G30Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG30 {

// --- G11 ---------------------------------------------------------------------------

bool AIBrain_IsAlerted(MAAIBrain* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x84 (alerted)");
    return false;
}

// --- G18 ---------------------------------------------------------------------------

void* MAEnvironment_Get() {
    MA_PENDING(0x000d4ee0, "MAEnvironment::Get");
    return nullptr;
}

float MAEnvironment_ShadowAlpha(void* /*environment*/) {
    MA_PENDING(0x000d6e60, "MAEnvironment +0x1ec (the blob shadows' alpha)");
    return 0.3f;
}

// --- G17 ---------------------------------------------------------------------------------

engine::MoeEntity* TerrainEntity() {
    MA_PENDING(0x000debc0, "MATerrain instance (0x387d34)");
    return nullptr;
}

} // namespace ma::game::pendingG30
