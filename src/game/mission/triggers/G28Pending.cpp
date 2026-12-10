// Unit G28's pending stubs (game/mission/triggers/G28Pending.h). Field reads
// cite the constructor of the class that owns the field; vtable calls say
// which slot.
#include "game/mission/triggers/G28Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG28 {

// --- G27 -----------------------------------------------------------------------------------------

std::uint8_t MissionState_variable(std::int32_t /*index*/) {
    MA_PENDING(0x000fc440, "MissionState (the mission variables 0x388670)");
    return 1;
}

std::int32_t MAGlobalStats_get(std::int32_t /*stat*/) {
    MA_PENDING(0x00103100, "MAGlobalStats::Get");
    return 0;
}

std::int32_t MANationStats_get(std::int32_t /*stat*/, std::int32_t /*nation*/) {
    MA_PENDING(0x00103200, "MANationStats::Get");
    return 0;
}

// --- G03 -----------------------------------------------------------------------------------------

bool GameOptions_isNetworkGame() {
    MA_PENDING(0x000e5620, "GameOptions::Get +0x84 (network game)");
    return false;
}

std::int32_t PlayerList_count() {
    MA_PENDING(0x000d2770, "PlayerList::GetPlayer (the size of the table 0x387cf4)");
    return 0;
}

engine::MoeEntity* PlayerList_getPlayer(std::int32_t /*index*/, engine::MoeEntityLibrary* /*library*/) {
    MA_PENDING(0x000d2770, "PlayerList::GetPlayer");
    return nullptr;
}

engine::MoeEntity* MAPlayer_getVehicle(engine::MoeEntity* /*player*/) {
    MA_PENDING(0x000d2880, "MAPlayer::GetVehicle");
    return nullptr;
}

// --- G05 -----------------------------------------------------------------------------------------

bool MAMech_flag8ec(const engine::MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x8ec");
    return false;
}

MechArmor* MAMech_armor(const engine::MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x1e4 (the location armour)");
    return nullptr;
}

// --- G07 -----------------------------------------------------------------------------------------

std::int32_t MechArmor_getCurHP(MechArmor* /*armor*/, std::int32_t /*location*/) {
    MA_PENDING(0x00104eb0, "MechArmor::GetCurHP");
    return 0;
}

std::int32_t MechArmor_getMaxHP(MechArmor* /*armor*/, std::int32_t /*location*/) {
    MA_PENDING(0x00104e70, "MechArmor::GetMaxHP");
    return 0;
}

// --- G29 -----------------------------------------------------------------------------------------

void MAAction_perform(engine::MoeEntity* /*action*/, MATrigger* /*trigger*/) {
    MA_PENDING(0x0016f220, "MAAction slot 21 (+0x54, Perform)");
}

// --- G01 / E06 -----------------------------------------------------------------------------------

RenderHelper* RenderHelper_get() {
    MA_PENDING(0x00011900, "RenderHelper::Get");
    return nullptr;
}

void RenderHelper_drawSphere(RenderHelper* /*helper*/, const Vec3& /*centre*/, float /*radius*/,
                             std::int32_t /*segments*/, std::uint32_t /*colour*/) {
    MA_PENDING(0x0004aea0, "RenderHelper draw sphere (unit E06)");
}

} // namespace ma::game::pendingG28
