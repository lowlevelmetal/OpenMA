// Unit G30's pending stubs (game/audio/G30Pending.h). Field reads cite the
// constructor of the class that owns the field; vtable calls say which slot.
#include "game/audio/G30Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG30 {


// --- G18 ---------------------------------------------------------------------------

void* MAEnvironment_Get() {
    MA_PENDING(0x000d4ee0, "MAEnvironment::Get");
    return nullptr;
}

float MAEnvironment_ShadowAlpha(void* /*environment*/) {
    MA_PENDING(0x000d6e60, "MAEnvironment +0x1ec (the blob shadows' alpha)");
    return 0.3f;
}

// --- G09 / G17 ---------------------------------------------------------------------

void* DecalMgr_Get() {
    MA_PENDING(0x000cc060, "DecalMgr::Get");
    return nullptr;
}

void* DecalMgr_StampConforming(void* /*decalMgr*/, const Ray& /*ray*/, engine::MoeEntity* /*terrain*/,
                               engine::mgMaterialBase* /*material*/, float /*size*/) {
    MA_PENDING(0x00182c10, "DecalMgr::StampConforming");
    return nullptr;
}

engine::MoeEntity* TerrainEntity() {
    MA_PENDING(0x000debc0, "MATerrain instance (0x387d34)");
    return nullptr;
}

void ShadowDecal_Place(void* /*decal*/, const Vec3& /*origin*/) {
    MA_PENDING(0x00196610, "ConformingTerrainDecal slot 2 (+0x08, placed again)");
}

} // namespace ma::game::pendingG30
