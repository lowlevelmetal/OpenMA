// Unit G34's pending stubs (game/gui/G34Pending.h). Field reads cite the
// constructor of the class that owns the field.
#include "game/gui/G34Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG34 {

// --- G41 ----------------------------------------------------------------------------------------

std::uint32_t ActivePortMask() {
    MA_PENDING(0x001a9ff0, "the active port mask 0x34e19c");
    return 0;
}

} // namespace ma::game::pendingG34
