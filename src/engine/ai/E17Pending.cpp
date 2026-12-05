// Unit E17's pending stubs (E17Pending.h).
#include "engine/ai/E17Pending.h"

#include "core/Pending.h"

namespace ma::engine::pendingE17 {

bool Mem_FindHeap(std::string_view, void**) {
    MA_PENDING(0x0001dd10, "Mem::FindHeap");
    return false;
}

void Mem_CreateHeap(std::uint32_t, std::string_view, void**) {
    MA_PENDING(0x0001e220, "Mem::CreateHeap");
}

std::uint32_t Mem_DestroyHeap(void*) {
    MA_PENDING(0x0001e1c0, "Mem::DestroyHeap");
    return 0;
}

void* LQTSDS_operatorNew(std::size_t) {
    MA_PENDING(0x00203620, "LQTSDS::operator new");
    return nullptr;
}

LQTSDS* LQTSDS_LQTSDS(void*, const Vec3&, float, int) {
    MA_PENDING(0x00203820, "LQTSDS::LQTSDS");
    return nullptr;
}

void LQTSDS_delete(LQTSDS*) {
    MA_PENDING(0x00203900, "LQTSDS::`scalar deleting destructor'");
}

LQTHandle* LQTSDS_Insert(LQTSDS*, void*, const Vec3&, float, int) {
    MA_PENDING(0x00203920, "LQTSDS::Insert");
    return nullptr;
}

void LQTSDS_Remove(LQTSDS*, LQTHandle*) {
    MA_PENDING(0x00203590, "LQTSDS::Remove");
}

void LQTSDS_QuerySphere(LQTSDS*, const Vec3&, float, std::vector<void*>&) {
    MA_PENDING(0x00203720, "LQTSDS::QuerySphere");
}

std::int32_t LQTSDS_GetMemoryUsage(const LQTSDS*) {
    MA_PENDING(0x00203610, "LQTSDS::GetMemoryUsage");
    return 0;
}

MoePathNode* MoePathGraph_FindQuadrantById(const MoePathGraph&, std::int32_t) {
    MA_PENDING(0x00219dd0, "MoePathGraph::FindQuadrantById");
    return nullptr;
}

std::int32_t MoePathGraph_ComputeMaxId(MoePathGraph&) {
    MA_PENDING(0x00219e10, "MoePathGraph::ComputeMaxId");
    return 0;
}

bool IniFile_Load(fmt::IniFile&, std::string_view) {
    MA_PENDING(0x001ff510, "IniFile::Load");
    return false;
}

bool IniFile_AddSection(fmt::IniFile&, std::string_view) {
    MA_PENDING(0x001ff340, "IniFile::AddSection");
    return false;
}

bool IniFile_AddLine(fmt::IniFile&, const char*, const char*, std::string_view) {
    MA_PENDING(0x001ff420, "IniFile::AddLine");
    return false;
}

bool IniFile_Save(fmt::IniFile&, std::string_view) {
    MA_PENDING(0x001febe0, "IniFile::Save");
    return false;
}

} // namespace ma::engine::pendingE17
