#include "game/frontend/G33Pending.h"

#include "core/Pending.h"

namespace ma::game::g33_pending {

// --- G35: MAComponentCycle ---------------------------------------------------------------------

std::int32_t Cycle_GetSelectedIndex(GoGuiComponent* /*cycle*/) {
    MA_PENDING(0x000b90f0, "MAComponentCycle::GetSelectedIndex");
    return 0;
}

void Cycle_Clear(GoGuiComponent* /*cycle*/) {
    MA_PENDING(0x000bc4a0, "MAComponentCycle::Clear");
}

void Cycle_AddItem(GoGuiComponent* /*cycle*/, std::u16string_view /*text*/, std::int32_t /*value*/,
                   std::int32_t /*data*/, bool /*flag*/) {
    MA_PENDING(0x000bc360, "MAComponentCycle::AddItem");
}

void Cycle_SetSelected(GoGuiComponent* /*cycle*/, std::int32_t /*index*/, bool /*flag*/) {
    MA_PENDING(0x000b8440, "MAComponentCycle::SetSelected");
}

void Cycle_Helper_b8340(GoGuiComponent* /*cycle*/) {
    MA_PENDING(0x000b8340, "MAComponentCycle::Helper_b8340");
}

std::u16string Cycle_GetSelectedText(GoGuiComponent* /*cycle*/) {
    MA_PENDING(0x000b86a0, "MAComponentCycle::GetSelectedText");
    return {};
}

std::string Cycle_SelectedName(GoGuiComponent* /*cycle*/) {
    MA_PENDING(0x000b8630, "MAComponentCycle::Helper_b8630");
    return {};
}

// --- G05: MAMech -------------------------------------------------------------------------------

std::int32_t MAMech_MechType(engine::MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x4bc (the mech type)");
    return 0;
}

} // namespace ma::game::g33_pending
