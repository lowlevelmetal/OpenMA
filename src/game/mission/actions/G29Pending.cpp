// Unit G29's pending stubs (game/mission/actions/G29Pending.h). Field reads
// and writes cite the constructor of the class that owns the field; vtable
// calls say which slot.
#include "game/mission/actions/G29Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG29 {

using engine::MoeEntity;

// --- G11 -----------------------------------------------------------------------------------

bool MAAIBrain_AiEnabled(MAAIBrain* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x84 (AI enabled)");
    return false;
}

void MAAIBrain_SetAiEnabled(MAAIBrain* /*brain*/, bool /*enabled*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x84 (AI enabled), written");
}

// --- G10 -----------------------------------------------------------------------------------

void MAFlyer_SetDropShipOrders(MoeEntity* /*flyer*/, bool /*takeOff*/, bool /*land*/, bool /*crash*/) {
    MA_PENDING(0x001115f0, "MAFlyer +0x445..+0x447 (the drop ship's orders)");
}

// --- G15 -----------------------------------------------------------------------------------

void MACamera_StartSequenceDelayed(MoeEntity* /*camera*/, float /*delay*/, std::int32_t /*slot*/,
                                   const std::vector<std::uint32_t>* /*list*/, std::int32_t /*index*/) {
    MA_PENDING(0x0013fff0, "MACamera::StartSequenceDelayed (slot 27)");
}

// --- G20 -----------------------------------------------------------------------------------

void MASpawner_SetEnabled(MoeEntity* /*spawner*/, bool /*enabled*/) {
    MA_PENDING(0x00119280, "MASpawner::SetEnabled");
}

} // namespace ma::game::pendingG29
