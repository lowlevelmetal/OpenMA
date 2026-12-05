#pragma once

// Calls of unit E15 into original functions that are not ported yet
// (local/re/port/PLAN.md 4.7). Each stub logs once (MA_PENDING) and returns a
// neutral value; the unit that ports the target replaces the stub's callers.

namespace ma::engine::e15_pending {

// MA 0x00026840 FileManager::Destroy (the vfs foundation, which has no
// file-manager singleton): deletes the singleton; answers whether there was
// one.
bool FileManager_Destroy();

} // namespace ma::engine::e15_pending
