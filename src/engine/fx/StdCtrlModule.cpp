#include "engine/fx/StdCtrlModule.h"

#include "engine/core/Memory.h"
#include "engine/fx/Controller.h"

#include <cstring>
#include <new>
#include <string_view>

namespace ma::engine::mgfx {

namespace {

// The "mgFX\StdCtrl" heap, MA 0x005253ec.
mem::Heap* g_stdCtrlHeap = nullptr;

constexpr std::string_view kName = "Standard Controller Module"; // MA 0x31fae0

// MA 0x31fafc: the controller types (the names at 0x31fa68, 0x31fb30,
// 0x31fb14).
constexpr ModuleTypeInfo kControllerTypes[] = {
    {"Sine Wave Controller", 0},
    {"Linear Fade Controller", 1},
    {"Exponential Fade Controller", 2},
};

} // namespace

// MA 0x0020e140 mgFX::StdCtrlModule::operator_new
void* StdCtrlModule::operator new(std::size_t size) {
    // The original makes the heap without setting its pool flag.
    mem::createHeapOnce(g_stdCtrlHeap, 0x7fffffff, "mgFX\\StdCtrl");
    // OpenMA: the memory is the C++ allocator's; the heap is an accounting
    // category (engine/core/Memory.h).
    return ::operator new(size);
}

// MA 0x0020e180 (operator delete)
void StdCtrlModule::operator delete(void* p) noexcept {
    ::operator delete(p);
}

// MA 0x0020dee0 mgFX::StdCtrlModule::GetName
void StdCtrlModule::name(char* out) const {
    std::memcpy(out, kName.data(), kName.size());
    out[kName.size()] = '\0';
}

// MA 0x0020df00 mgFX::StdCtrlModule::GetNameLength
std::int32_t StdCtrlModule::nameLength() const {
    return static_cast<std::int32_t>(kName.size());
}

// MA 0x0020df40 mgFX::StdCtrlModule::GetControllerTypeInfo. OpenMA: an
// index past the table (the original reads the data after it) gives
// nothing.
void StdCtrlModule::controllerTypeInfo(std::uint16_t index, ModuleTypeInfo* out) const {
    if (index < std::size(kControllerTypes))
        *out = kControllerTypes[index];
}

// MA 0x0020df60 mgFX::StdCtrlModule::CreateController
void StdCtrlModule::createController(Sequencer* owner, std::int16_t type, Controller** out) {
    (void)owner;
    switch (type) {
    case 0:
        *out = new SineWaveController();
        break;
    case 1:
        *out = new LinearFadeController();
        break;
    case 2:
        *out = new ExpFadeController();
        break;
    default:
        *out = nullptr;
        break;
    }
}

} // namespace ma::engine::mgfx
