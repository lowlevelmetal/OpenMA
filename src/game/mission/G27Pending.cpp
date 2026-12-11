#include "game/mission/G27Pending.h"

#include "core/Crc32.h"
#include "core/Pending.h"
#include "game/world/World.h"
#include "vfs/FileManager.h"

namespace ma::game::g27_pending {

using engine::MoeEntity;

// --- G05 ------------------------------------------------------------------------------

void MAMech_SetResourceZoneFlag(MoeEntity* /*mech*/, std::int32_t /*type*/, bool /*inside*/) {
    MA_PENDING(0x000ef030, "MAMech::SetResourceZoneFlag");
}

float MAMech_Heat(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f43b0, "MAMech +0x598 (heat)");
    return 0.0f;
}

float MAMech_MaxHeat(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f43b0, "MAMech +0x590 (maximum heat)");
    return 0.0f;
}

void MAMech_SetHeat(MoeEntity* /*mech*/, float /*heat*/) {
    MA_PENDING(0x000ef050, "MAMech::SetHeat");
}

float MAMech_JumpJetCharge(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f43b0, "MAMech +0x50c (jump jet charge)");
    return 0.0f;
}

float MAMech_JumpJetMax(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f43b0, "MAMech +0x514 (jump jet maximum)");
    return 0.0f;
}

void MAMech_SetJumpJetCharge(MoeEntity* /*mech*/, float /*charge*/) {
    MA_PENDING(0x000f43b0, "MAMech +0x50c (jump jet charge, set)");
}

MechArmor* MAMech_Armor(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x1e4 (the armour)");
    return nullptr;
}

} // namespace ma::game::g27_pending
