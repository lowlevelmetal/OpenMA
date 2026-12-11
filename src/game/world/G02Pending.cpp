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

} // namespace ma::game::g02_pending
