#include "game/frontend/MAMenuOptions.h"

#include "core/Log.h"
#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "game/frontend/G33Pending.h"
#include "game/frontend/OpenMAMenus.h"
#include "game/gui/MAComponentCycle.h"

namespace ma::game {

// MA 0x00099aa0 MACampaignMenuMain::OnActivate
std::uint32_t barrelOrButtonCommand(engine::GoGuiComponent* component) {
    if (component != nullptr && component->isKindOf(engine::classId("MAComponentCycle"))) { // 0x003845f8
        const std::int32_t value =
            static_cast<std::int32_t>(static_cast<MAComponentCycle*>(component)->selectedId());
        if (value != 0)
            return static_cast<std::uint32_t>(value);
    }
    return engine::kCommandNone; // MA 0x001a9f80, the button's own command
}

// --- MAMenuOptions -----------------------------------------------------------------------------

// MA 0x000a3b30 MAMenuOptions::ctor
MAMenuOptions::MAMenuOptions() {
    m_showBackground = true; // +0x1c
}

// MA 0x000a3a80 MAMenuOptions::dtor, MA 0x000a3b50 MAMenuOptions::ScalarDeletingDtor
MAMenuOptions::~MAMenuOptions() {
    delete m_form;
    m_form = nullptr;
}

// MA 0x000a3b90 MAMenuOptions::Create
std::unique_ptr<engine::RuntimeObj> MAMenuOptions::create() {
    return std::make_unique<MAMenuOptions>();
}

std::uint32_t MAMenuOptions::staticClassId() {
    static const std::uint32_t id = engine::classId("MAMenuOptions"); // 0x003841e8
    return id;
}

// MA 0x000a3a70 MAMenuOptions::GetRuntimeClass
const moe::ClassInfo& MAMenuOptions::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAMenuOptions");
    return info;
}

// MA 0x000a3af0 MAMenuOptions::Open
void MAMenuOptions::open() {
    if (m_form == nullptr) {
        m_form = loadForm("menus\\Options\\Options.ggf");
        // OpenMA: its own option screens (VIDEO, KEYBOARD & MOUSE, ADVANCED) after the original's buttons.
        openma_menus::addOptionsEntries(m_form);
    }
    MAGoGuiDispatch::open();
    focusFirstComponent();
}

// MA 0x000a3b70 MAMenuOptions::OnAccept
void MAMenuOptions::onAccept(engine::GoGuiComponent* component) {
    if (component != nullptr && component->tabId() == 3) // OpenMA: the original reads it unchecked
        log::info("frontend: the demo disc launcher (d:\\XDemos\\Default.xbe) is not available");
}

// --- MACampaignMenuMain ------------------------------------------------------------------------

// MA 0x00099ae0 MACampaignMenuMain::ctor
MACampaignMenuMain::MACampaignMenuMain() {
    m_showBackground = true; // +0x1c
}

// MA 0x00099a30 MACampaignMenuMain::dtor, MA 0x00099b00 MACampaignMenuMain::ScalarDeletingDtor
MACampaignMenuMain::~MACampaignMenuMain() {
    delete m_form;
    m_form = nullptr;
}

// MA 0x00099b20 MACampaignMenuMain::Create
std::unique_ptr<engine::RuntimeObj> MACampaignMenuMain::create() {
    return std::make_unique<MACampaignMenuMain>();
}

std::uint32_t MACampaignMenuMain::staticClassId() {
    static const std::uint32_t id = engine::classId("MACampaignMenuMain"); // 0x00384104
    return id;
}

// MA 0x00099a20 MACampaignMenuMain::GetRuntimeClass
const moe::ClassInfo& MACampaignMenuMain::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MACampaignMenuMain");
    return info;
}

// MA 0x00099b90 MACampaignMenuMain::Open
void MACampaignMenuMain::open() {
    if (m_form == nullptr)
        m_form = loadForm("menus\\campaign\\campaign.ggf");
    MAGoGuiDispatch::open();
    focusFirstComponent();
}

} // namespace ma::game
