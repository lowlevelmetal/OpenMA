#include "engine/moe/AppBase.h"

#include "engine/moe/E15Pending.h"

namespace ma::engine {
namespace {

AppBase* g_app = nullptr; // 0x00368618

} // namespace

// MA 0x0006bb90 AppBase::AppBase
AppBase::AppBase() {
    g_app = this;
}

// MA 0x0006bba0 (unnamed; the destructor). OpenMA: the pointer is cleared
// when it names this object, so that it never dangles.
AppBase::~AppBase() {
    if (g_app == this)
        g_app = nullptr;
}

// MA 0x00011690
bool AppBase::init() {
    return true;
}

// MA 0x0006bbb0 AppBase::Shutdown
bool AppBase::shutdown() {
    e15_pending::FileManager_Destroy();
    return true;
}

AppBase* AppBase::instance() {
    return g_app;
}

} // namespace ma::engine
