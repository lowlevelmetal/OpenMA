#include "engine/moe/E15Pending.h"

#include "core/Pending.h"

namespace ma::engine::e15_pending {

void FrameHashTable_Get() {
    MA_PENDING(0x00021f40, "FrameHashTable::Get");
}

void FrameHashTable_Destroy() {
    MA_PENDING(0x00021e20, "FrameHashTable destruction (FUN_00021e20)");
}

bool FileManager_Destroy() {
    MA_PENDING(0x00026840, "FileManager::Destroy");
    return false;
}

} // namespace ma::engine::e15_pending
