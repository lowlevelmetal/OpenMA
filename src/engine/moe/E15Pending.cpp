#include "engine/moe/E15Pending.h"

#include "core/Pending.h"

namespace ma::engine::e15_pending {

bool FileManager_Destroy() {
    MA_PENDING(0x00026840, "FileManager::Destroy");
    return false;
}

} // namespace ma::engine::e15_pending
