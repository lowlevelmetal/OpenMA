// Unit G35's pending stubs (game/gui/G35Pending.h). Field reads cite the
// constructor of the class that owns the field.
#include "game/gui/G35Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG35 {

// --- G37 ----------------------------------------------------------------------------------------

engine::GoGuiComponent* FindLinkedComponent(engine::DBNodeDB* /*form*/, std::uint32_t /*classId*/,
                                            std::uint32_t /*tabId*/) {
    MA_PENDING(0x000c32f0, "MAComponentLink search class 0x00384950");
    MA_PENDING(0x000c3380, "MAComponentLink find linked component");
    return nullptr;
}

// --- G05 ----------------------------------------------------------------------------------------

std::int32_t MAMech_MechType(engine::MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x4bc (the mech type)");
    return 0;
}

MechArmor* MAMech_Armor(engine::MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x1e4 (the armour)");
    return nullptr;
}

float MAMech_Float50c(engine::MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x50c (the jump jets' charge)");
    return 0.0f;
}

float MAMech_Float514(engine::MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x514 (the jump jets' capacity)");
    return 0.0f;
}

float MAMech_Float590(engine::MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x590 (heat)");
    return 0.0f;
}

float MAMech_Float598(engine::MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x598 (heat)");
    return 0.0f;
}

// --- G08 ----------------------------------------------------------------------------------------

std::int32_t DefensePercent(std::int32_t /*playerIndex*/) {
    MA_PENDING(0x00109b00, "the defense percentage table 0x00388b38");
    return 0;
}

// --- XAPI ---------------------------------------------------------------------------------------

std::vector<DriveEntry> Drive_FindFiles(const std::string& /*pattern*/) {
    MA_PENDING(0x0001b50a, "FindFirstFileA (a drive folder's listing)");
    return {};
}

} // namespace ma::game::pendingG35
