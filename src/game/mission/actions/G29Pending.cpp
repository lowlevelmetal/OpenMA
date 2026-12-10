// Unit G29's pending stubs (game/mission/actions/G29Pending.h). Field reads
// and writes cite the constructor of the class that owns the field; vtable
// calls say which slot.
#include "game/mission/actions/G29Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG29 {

using engine::MoeEntity;

// --- G28 -----------------------------------------------------------------------------------

Vec3 MATriggerPoint_Position(MoeEntity* /*trigger*/) {
    MA_PENDING(0x00175150, "MATriggerPoint +0x90 (the position)");
    return Vec3{};
}

// --- G03 -----------------------------------------------------------------------------------

void GameOptions_SetGameCondition(std::int32_t /*condition*/) {
    MA_PENDING(0x000e5620, "GameOptions::Get (+0x11c the game condition)");
}

// --- G07 -----------------------------------------------------------------------------------

void* MAMover_Slot42(MoeEntity* /*mover*/) {
    MA_PENDING(0x00105ca0, "MAMover slot 42 (+0xa8)");
    return nullptr;
}

bool MAMoverSlot42_AiEnabled(void* /*object*/) {
    MA_PENDING(0x00105ca0, "MAMover slot 42 object +0x84 (AI enabled)");
    return false;
}

void MAMoverSlot42_SetAiEnabled(void* /*object*/, bool /*enabled*/) {
    MA_PENDING(0x00105ca0, "MAMover slot 42 object +0x84 (AI enabled), written");
}

float MAMover_Accuracy(MoeEntity* /*mover*/) {
    MA_PENDING(0x00105ca0, "MAMover +0x18c (the base accuracy)");
    return 0.0f;
}

void MAMover_SetEngageRadius(MoeEntity* /*mover*/, float /*radius*/) {
    MA_PENDING(0x00105ca0, "MAMover +0x1a0 (the engagement radius)");
}

void MAMover_Slot43(MoeEntity* /*mover*/, bool /*on*/, std::int32_t /*arg*/) {
    MA_PENDING(0x00107320, "MAMover slot 43 (+0xac)");
}

void MADestroyedMsg_Post(MoeEntity* /*receiver*/, MoeEntity* /*sender*/, bool /*flag18*/) {
    MA_PENDING(0x00186ed0, "MADestroyedMsg::MADestroyedMsg / Post");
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

// --- G30 -----------------------------------------------------------------------------------

std::uint32_t ChatterBox_PlayEvent(ChatterBox* /*chatter*/, const char* /*name*/, MoeEntity* /*owner*/,
                                   std::int32_t /*flag*/) {
    MA_PENDING(0x000d2060, "ChatterBox::PlayEvent");
    return 0;
}

} // namespace ma::game::pendingG29
