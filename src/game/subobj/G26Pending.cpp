// Unit G26's pending stubs (see G26Pending.h).
#include "game/subobj/G26Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG26 {

X87 MATerrain_getHeight(const Vec3& /*position*/) {
    MA_PENDING(0x000de590, "MATerrain::GetHeight");
    return 0.0;
}

Vec3 MABuildingDestroyed_getImpactDir(engine::MoeEntity& /*building*/) {
    MA_PENDING(0x00126f40, "MABuildingDestroyed::GetImpactDir");
    return Vec3{};
}

} // namespace ma::game::pendingG26
