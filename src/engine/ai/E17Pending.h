#pragma once

// Unit E17's calls into functions it does not own and that are not ported yet
// (local/re/port/PLAN.md 4.7): one stub per target, named after it, each
// logging "pending: <address> <name>" once (core/Pending.h) and returning a
// neutral value its caller copes with. The unit that ports a target replaces
// the calls found by searching for "MA_PENDING(0x<address>" and deletes the
// stub.
//
// What the neutral values leave working: without the spatial database (E18)
// a path graph has none (as when the original's allocation fails), so
// FindNearestNode finds nothing, but loading, linking and A* work; without
// the named heaps (E01) everything is allocated by C++; without the INI
// writer and IniFile::Load(path) (fmt) MoePathGraph::save and load(path)
// fail, and MoePathGraph::loadBytes is the way in.

#include "core/Vector.h"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace ma::fmt {
class IniFile;
}

namespace ma::engine {

class LQTSDS;    // E18: the loose quad-tree spatial database (MA vtable 0x0031aaa0)
class LQTHandle; // E18: an object's entry in it
class MoePathNode;
class MoePathGraph;

namespace pendingE17 {

// --- E01, mgCore's memory heaps (the handle is E01's heap object) -----------
// MA 0x0001dd10 Mem::FindHeap(name, out): the heap a "\"-separated name
// gives. Neutral: not found.
bool Mem_FindHeap(std::string_view name, void** out);
// MA 0x0001e220 Mem::CreateHeap(maxSize, name, out). Neutral: no heap.
void Mem_CreateHeap(std::uint32_t maxSize, std::string_view name, void** out);
// MA 0x0001e1c0 Mem::DestroyHeap(heap). Neutral: nothing destroyed (0).
std::uint32_t Mem_DestroyHeap(void* heap);

// --- E18, the spatial database ----------------------------------------------
// MA 0x00203620 LQTSDS::operator new(size). Neutral: no memory, so no
// database (MoePathGraph then has none, which it handles).
void* LQTSDS_operatorNew(std::size_t size);
// MA 0x00203820 LQTSDS::LQTSDS(centre, size, depth) on `memory`.
LQTSDS* LQTSDS_LQTSDS(void* memory, const Vec3& centre, float size, int depth);
// The database's virtual slots MoePathGraph calls (vtable 0x0031aaa0):
// slot 0, MA 0x00203900 the scalar deleting destructor (delete).
void LQTSDS_delete(LQTSDS* sds);
// slot 1, MA 0x00203920 LQTSDS::Insert(object, position, radius, flags).
LQTHandle* LQTSDS_Insert(LQTSDS* sds, void* object, const Vec3& position, float radius, int flags);
// slot 2, MA 0x00203590 LQTSDS::Remove(handle).
void LQTSDS_Remove(LQTSDS* sds, LQTHandle* handle);
// slot 5, MA 0x00203720 LQTSDS::QuerySphere(centre, radius, out): appends
// the objects near the sphere.
void LQTSDS_QuerySphere(LQTSDS* sds, const Vec3& centre, float radius, std::vector<void*>& out);
// slot 9, MA 0x00203610 LQTSDS::GetMemoryUsage.
std::int32_t LQTSDS_GetMemoryUsage(const LQTSDS* sds);

// --- MoePathGraph's own, assigned to E16 by the plan (see the parity record)
// MA 0x00219dd0: the quadrant whose id is `id` (a linear search of +0x10).
// Neutral: none.
MoePathNode* MoePathGraph_FindQuadrantById(const MoePathGraph& graph, std::int32_t id);
// MA 0x00219e10: +0x38 = the largest id of the nodes (+4) and quadrants
// (+0x10), starting from 0; returns it. Neutral: +0x38 unchanged, 0.
std::int32_t MoePathGraph_ComputeMaxId(MoePathGraph& graph);

// --- fmt: the parts of mgCore's IniFile it has not ported ------------------
// MA 0x001ff510 IniFile::Load(path): reads the file through the file layer
// and parses it. Neutral: not loaded.
bool IniFile_Load(fmt::IniFile& ini, std::string_view path);
// MA 0x001ff340 IniFile::AddSection(name). Neutral: refused.
bool IniFile_AddSection(fmt::IniFile& ini, std::string_view name);
// MA 0x001ff420 IniFile::AddLine(key, comment, format, ...) with the value
// already formatted. Neutral: refused.
bool IniFile_AddLine(fmt::IniFile& ini, const char* key, const char* comment, std::string_view value);
// MA 0x001febe0 IniFile::Save(path). Neutral: not saved.
bool IniFile_Save(fmt::IniFile& ini, std::string_view path);

} // namespace pendingE17
} // namespace ma::engine
