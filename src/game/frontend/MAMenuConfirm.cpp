#include "game/frontend/MAMenuConfirm.h"

#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "game/app/Launch.h"
#include "game/player/GameOptions.h"

#include <span>

namespace ma::game {

// --- MAMenuConfirmRestart ----------------------------------------------------------------------

// MA 0x00096d70 MAMenuConfirmRestart::ctor
MAMenuConfirmRestart::MAMenuConfirmRestart() {
    m_resetDeviceOnOpen = false; // +0x24
    m_watchControllers = true;   // +0x23
}

// MA 0x00096da0 MAMenuConfirmRestart::dtor, MA 0x00096eb0 MAMenuConfirmRestart::ScalarDeletingDtor
MAMenuConfirmRestart::~MAMenuConfirmRestart() {
    delete m_form;
    m_form = nullptr;
}

// MA 0x00096e30 MAMenuConfirmRestart::Create
std::unique_ptr<engine::RuntimeObj> MAMenuConfirmRestart::create() {
    return std::make_unique<MAMenuConfirmRestart>();
}

std::uint32_t MAMenuConfirmRestart::staticClassId() {
    static const std::uint32_t id = engine::classId("MAMenuConfirmRestart"); // 0x00383ea4
    return id;
}

// MA 0x00096d60 MAMenuConfirmRestart::GetRuntimeClass
const moe::ClassInfo& MAMenuConfirmRestart::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAMenuConfirmRestart");
    return info;
}

// MA 0x00096e00 MAMenuConfirmRestart::Open
void MAMenuConfirmRestart::open() {
    if (m_form == nullptr)
        m_form = loadForm("menus\\pause\\p_restart.ggf");
    MAGoGuiDispatch::open();
    focusFirstComponent();
}

// MA 0x00096ed0 MAMenuConfirmRestart::OnActivate (assembly read)
std::uint32_t MAMenuConfirmRestart::onActivate(engine::GoGuiComponent* component) {
    // OpenMA: no component counts as another tab (the original reads +0x68 unchecked).
    const std::uint32_t tab = component != nullptr ? component->tabId() : 0;
    if (tab == 1)
        GameOptions::get().setMissionEndRequest(3); // MA 0x00216f80, the +0x11c store
    else if (tab == 2)
        return tab;                     // EAX still holds the tab id: Reject
    GameOptions::get().setByte86(true); // +0x86, the restart
    const std::byte on{1};
    launch::store().set("mretry", std::span<const std::byte>(&on, 1));
    return MAGoGuiDispatch::onActivate(component); // MA 0x001a9f80
}

// --- MAMenuConfirmQuit -------------------------------------------------------------------------

// MA 0x00096f40 MAMenuConfirmQuit::ctor
MAMenuConfirmQuit::MAMenuConfirmQuit() {
    m_resetDeviceOnOpen = false; // +0x24
    m_watchControllers = true;   // +0x23
}

// MA 0x00096f70 MAMenuConfirmQuit::dtor, MA 0x00097080 MAMenuConfirmQuit::ScalarDeletingDtor
MAMenuConfirmQuit::~MAMenuConfirmQuit() {
    delete m_form;
    m_form = nullptr;
}

// MA 0x00097000 MAMenuConfirmQuit::Create
std::unique_ptr<engine::RuntimeObj> MAMenuConfirmQuit::create() {
    return std::make_unique<MAMenuConfirmQuit>();
}

std::uint32_t MAMenuConfirmQuit::staticClassId() {
    static const std::uint32_t id = engine::classId("MAMenuConfirmQuit"); // 0x00383eac
    return id;
}

// MA 0x00096f30 MAMenuConfirmQuit::GetRuntimeClass
const moe::ClassInfo& MAMenuConfirmQuit::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAMenuConfirmQuit");
    return info;
}

// MA 0x00096fd0 MAMenuConfirmQuit::Open
void MAMenuConfirmQuit::open() {
    if (m_form == nullptr)
        m_form = loadForm("menus\\pause\\p_quit.ggf");
    MAGoGuiDispatch::open();
    focusFirstComponent();
}

// --- MAMenuConfirmMechSelection ----------------------------------------------------------------

// MA 0x000a2ce0 MAMenuConfirmMechSelection::ctor
MAMenuConfirmMechSelection::MAMenuConfirmMechSelection() = default;

// MA 0x000a2d10 MAMenuConfirmMechSelection::dtor, MA 0x000a2e10
// MAMenuConfirmMechSelection::ScalarDeletingDtor
MAMenuConfirmMechSelection::~MAMenuConfirmMechSelection() {
    delete m_form;
    m_form = nullptr;
}

// MA 0x000a2da0 MAMenuConfirmMechSelection::Create
std::unique_ptr<engine::RuntimeObj> MAMenuConfirmMechSelection::create() {
    return std::make_unique<MAMenuConfirmMechSelection>();
}

std::uint32_t MAMenuConfirmMechSelection::staticClassId() {
    static const std::uint32_t id = engine::classId("MAMenuConfirmMechSelection"); // 0x003841c8
    return id;
}

// MA 0x000a2cd0 MAMenuConfirmMechSelection::GetRuntimeClass
const moe::ClassInfo& MAMenuConfirmMechSelection::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAMenuConfirmMechSelection");
    return info;
}

// MA 0x000a2d70 MAMenuConfirmMechSelection::Open
void MAMenuConfirmMechSelection::open() {
    if (m_form == nullptr)
        m_form = loadForm("Menus\\LoadoutConfirm\\LoadoutConfirm.ggf");
    MAGoGuiDispatch::open();
    focusFirstComponent();
}

} // namespace ma::game
