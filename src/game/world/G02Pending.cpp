// Generated from G02Pending.h (by a script under local/work/G02): each stub
// logs once (MA_PENDING) and returns a neutral value.
#include "game/world/G02Pending.h"

#include "core/Pending.h"
#include "engine/sprite/Sprite2DMgr.h"

namespace ma::game::g02_pending {

void FileManager_SetContentCacheEnabled(bool /*on*/) {
    MA_PENDING(0x00024590, "FileManager::SetContentCacheEnabled");
}

void ContentCache_Clear() {
    MA_PENDING(0x00025d30, "ContentCache::Clear");
}

std::uint32_t MAWpnGrpRef_GroupTemplate(MoeEntity* /*ref*/) {
    MA_PENDING(0x00127c60, "MAWpnGrpRef +0x74");
    return {};
}

void MAWpnGrp_CopyFromRef(MoeEntity* /*group*/, MoeEntity* /*ref*/) {
    MA_PENDING(0x001132f0, "MAWpnGrp +0xa8/+0xac/+0xb0");
}

std::uint32_t MAWpnGrp_BarrelTemplate(MoeEntity* /*group*/) {
    MA_PENDING(0x001132f0, "MAWpnGrp +0xa0");
    return {};
}

} // namespace ma::game::g02_pending
