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

// --- G05 -----------------------------------------------------------------------------------

float MAMech_Heat(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x598 (the heat)");
    return 0.0f;
}

float MAMech_MaxHeat(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x590 (the heat capacity)");
    return 0.0f;
}

void MAMech_SetHeat(MoeEntity* /*mech*/, float /*heat*/) {
    MA_PENDING(0x000ef050, "MAMech::SetHeat");
}

void MAMech_Slot47(MoeEntity* /*mech*/, bool /*on*/) {
    MA_PENDING(0x000f3cd0, "MAMech slot 47 (+0xbc)");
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
