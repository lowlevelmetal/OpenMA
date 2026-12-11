// Unit G28's pending stubs (game/mission/triggers/G28Pending.h). Field reads
// cite the constructor of the class that owns the field; vtable calls say
// which slot.
#include "game/mission/triggers/G28Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG28 {

// --- G05 -----------------------------------------------------------------------------------------

bool MAMech_flag8ec(const engine::MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x8ec");
    return false;
}

MechArmor* MAMech_armor(const engine::MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x1e4 (the location armour)");
    return nullptr;
}

} // namespace ma::game::pendingG28
