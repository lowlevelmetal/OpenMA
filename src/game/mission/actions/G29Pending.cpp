// Unit G29's pending stubs (game/mission/actions/G29Pending.h). Field reads
// and writes cite the constructor of the class that owns the field; vtable
// calls say which slot.
#include "game/mission/actions/G29Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG29 {

using engine::MoeEntity;

// --- G28 -----------------------------------------------------------------------------------

MoeEntity* MATrigger_GetTriggeringEntity(MoeEntity* /*trigger*/) {
    MA_PENDING(0x00175980, "MATrigger::GetTriggeringEntity");
    return nullptr;
}

void MATrigger_SetEnabled(MoeEntity* /*trigger*/, bool /*enabled*/) {
    MA_PENDING(0x001759a0, "MATrigger::SetEnabled");
}

Vec3 MATriggerPoint_Position(MoeEntity* /*trigger*/) {
    MA_PENDING(0x00175150, "MATriggerPoint +0x90 (the position)");
    return Vec3{};
}

// --- G03 -----------------------------------------------------------------------------------

MoeEntity* PlayerList_GetPlayer(int /*index*/, engine::MoeEntityLibrary* /*library*/) {
    MA_PENDING(0x000d2770, "PlayerList::GetPlayer");
    return nullptr;
}

MoeEntity* MAPlayer_GetVehicle(MoeEntity* /*player*/) {
    MA_PENDING(0x000d2880, "MAPlayer::GetVehicle");
    return nullptr;
}

void MAPlayer_AddStat(MoeEntity* /*player*/, std::int32_t /*stat*/, std::int32_t /*amount*/) {
    MA_PENDING(0x000e5850, "MAPlayer::AddStat");
}

void GameOptions_SetGameCondition(std::int32_t /*condition*/) {
    MA_PENDING(0x000e5620, "GameOptions::Get (+0x11c the game condition)");
}

Game* GameOptions_Game() {
    MA_PENDING(0x000e5620, "GameOptions::Get (+0x124 the game)");
    return nullptr;
}

// --- G27 -----------------------------------------------------------------------------------

std::int32_t MAGlobalStats_Get(std::int32_t /*stat*/) {
    MA_PENDING(0x00103100, "MAGlobalStats::Get");
    return 0;
}

void MAGlobalStats_Set(std::int32_t /*stat*/, std::int32_t /*value*/) {
    MA_PENDING(0x00103150, "MAGlobalStats::Set");
}

void MissionState_SetVariable(std::int32_t /*index*/, bool /*state*/) {
    MA_PENDING(0x000fc440, "MissionState mission variables (0x388670)");
}

// --- G07 -----------------------------------------------------------------------------------

void MAGameState_Track(MAGameState& /*state*/, std::uint32_t /*uid*/) {
    MA_PENDING(0x00107430, "MAGameState tracked-entity vector append");
}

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

void MAMover_SetAccuracy(MoeEntity* /*mover*/, float /*accuracy*/) {
    MA_PENDING(0x00105bd0, "MAMover::SetAccuracy");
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

ChatterBox* ChatterBox_Get() {
    MA_PENDING(0x000d2220, "ChatterBox::Get");
    return nullptr;
}

std::uint32_t ChatterBox_PlayEvent(ChatterBox* /*chatter*/, const char* /*name*/, MoeEntity* /*owner*/,
                                   std::int32_t /*flag*/) {
    MA_PENDING(0x000d2060, "ChatterBox::PlayEvent");
    return 0;
}

void ChatterBox_StopEvent(ChatterBox* /*chatter*/, std::uint32_t /*handle*/) {
    MA_PENDING(0x000d1290, "ChatterBox::StopEvent");
}

bool ChatterBox_HasEvent(ChatterBox* /*chatter*/, const char* /*name*/) {
    MA_PENDING(0x000d1670, "ChatterBox::HasEvent");
    return false;
}

void MusicController_SetEnabled(MusicController* /*music*/, bool /*enabled*/) {
    MA_PENDING(0x00181570, "MusicController::SetEnabled");
}

// --- E10 -----------------------------------------------------------------------------------

void SwitchNode_Select(engine::SceneNode* /*node*/, std::int32_t /*index*/) {
    MA_PENDING(0x00058150, "SwitchNode::Select");
}

} // namespace ma::game::pendingG29
