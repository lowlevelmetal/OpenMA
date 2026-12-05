#pragma once

// Calls of unit E15 into original functions that are not ported yet
// (local/re/port/PLAN.md 4.7). Each stub logs once (MA_PENDING) and returns a
// neutral value; the unit that ports the target replaces the stub's callers.

namespace ma::engine::e15_pending {

// MA 0x00021f40 FrameHashTable::Get (unit E01): the profiling table, created
// on first use. Its callers here (MoeProfiler::MarkPass, InitEntityCB) only
// make sure it exists.
void FrameHashTable_Get();
// MA 0x00021e20 (unnamed; OpenMA: FrameHashTable::Destroy): deletes the
// singleton 0x36476c that FrameHashTable::Get creates. Listed under the vfs
// foundation, which has not ported it.
void FrameHashTable_Destroy();
// MA 0x00026840 FileManager::Destroy (the vfs foundation, which has no
// file-manager singleton): deletes the singleton; answers whether there was
// one.
bool FileManager_Destroy();

} // namespace ma::engine::e15_pending
