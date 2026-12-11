#include "game/hud/G14Pending.h"

#include "core/Pending.h"

namespace ma::game::g14_pending {

using engine::MoeEntity;

// --- vfs ---------------------------------------------------------------------------------------------------

void StreamIO_EnableOpenLog(bool /*on*/) {
    MA_PENDING(0x000242f0, "StreamIO::EnableOpenLog (vfs)");
}

} // namespace ma::game::g14_pending
