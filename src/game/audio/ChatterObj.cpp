#include "game/audio/ChatterObj.h"

#include "engine/bootstrap/Registry.h"
#include "engine/core/Memory.h"

namespace ma::game {

namespace {

engine::mem::Heap* g_chatterObjHeap = nullptr; // 0x00388bb8

} // namespace

engine::mem::Heap* chatterObjHeap() {
    engine::mem::createHeapOnce(g_chatterObjHeap, 0x7fffffff, "ChatterBox\\ChatterObj",
                                engine::mem::kHeapUsePools);
    return g_chatterObjHeap;
}

// MA 0x00116830 ChatterObj::Create
std::unique_ptr<engine::RuntimeObj> ChatterObj::create() {
    chatterObjHeap();
    return std::make_unique<ChatterObj>();
}

std::uint32_t ChatterObj::staticClassId() {
    static const std::uint32_t id = engine::classId("ChatterObj");
    return id;
}

// MA 0x001167b0 ChatterObj::GetRuntimeClass
const moe::ClassInfo& ChatterObj::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("ChatterObj");
    return info;
}

} // namespace ma::game
