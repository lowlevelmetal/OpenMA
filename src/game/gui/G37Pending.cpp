// Unit G37's pending stubs (game/gui/G37Pending.h). Field reads cite the
// constructor of the class that owns the field.
#include "game/gui/G37Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG37 {

// --- G40 / G41 ----------------------------------------------------------------------------------

std::int32_t CD1Net_GameType() {
    MA_PENDING(0x001b0600, "CD1Net +0x350 (the game type)");
    return 0;
}

} // namespace ma::game::pendingG37
