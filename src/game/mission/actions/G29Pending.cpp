// Unit G29's pending stubs (game/mission/actions/G29Pending.h). Field reads
// and writes cite the constructor of the class that owns the field; vtable
// calls say which slot.
#include "game/mission/actions/G29Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG29 {

using engine::MoeEntity;


// --- G20 -----------------------------------------------------------------------------------

void MASpawner_SetEnabled(MoeEntity* /*spawner*/, bool /*enabled*/) {
    MA_PENDING(0x00119280, "MASpawner::SetEnabled");
}

} // namespace ma::game::pendingG29
