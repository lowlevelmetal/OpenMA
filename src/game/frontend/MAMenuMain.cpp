#include "game/frontend/MAMenuMain.h"

#include "core/Log.h"
#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/gogui/GoGuiRootComponent.h"
#include "engine/sound/SoundStream.h"
#include "game/app/App.h"
#include "game/frontend/FrontEnd.h"
#include "game/frontend/G32Pending.h"
#include "game/frontend/MACampaignManager.h"
#include "game/frontend/MAGoGuiDispatch.h"
#include "game/frontend/SaveGames.h"
#include "game/player/GameOptions.h"

namespace ma::game {

namespace pending = g32_pending;

namespace {

bool g_showsTab5 = false; // 0x00383878

} // namespace

bool MAMenuMain::showsTab5() {
    return g_showsTab5;
}

void MAMenuMain::setShowsTab5(bool on) {
    g_showsTab5 = on;
}

// MA 0x00084b70 MAMenuMain::ctor
MAMenuMain::MAMenuMain() {
    m_showBackground = true; // +0x1c
}

// MA 0x00084a50 MAMenuMain::dtor, MA 0x00084b90 MAMenuMain::ScalarDeletingDtor
MAMenuMain::~MAMenuMain() {
    delete m_form; // its slot 0 with 1
    m_form = nullptr;
}

// MA 0x00084d60 MAMenuMain::Create
std::unique_ptr<engine::RuntimeObj> MAMenuMain::create() {
    return std::make_unique<MAMenuMain>();
}

std::uint32_t MAMenuMain::staticClassId() {
    static const std::uint32_t id = engine::classId("MAMenuMain");
    return id;
}

// MA 0x00084a40 MAMenuMain::GetRuntimeClass
const moe::ClassInfo& MAMenuMain::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAMenuMain");
    return info;
}

// MA 0x00084bb0 MAMenuMain::Open (assembly read)
void MAMenuMain::open() {
    m_backSound = false;
    if (engine::SoundStream* music = app_state::frontEndMusic()) // 0x0035242c
        music->play(true);                                       // slot 6 (+0x18) with 1
    campaign::setMissionSelect(true);                            // 0x00383a75
    GameOptions::get().setMultiplayer(false);                    // +0x84
    GameOptions::get().setByte85(true);                          // +0x85
    if (m_form != nullptr) {
        MAGoGuiDispatch::open();
        focusFirstComponent();
        return;
    }
    m_form = loadForm("menus\\main\\main.ggf");
    MAGoGuiDispatch::open();
    m_attractEnabled = true;
    if (!g_showsTab5 && m_form != nullptr) {
        // The database's list of nodes (+0x30, next +0x40), the root left out.
        for (engine::DBNode* node = m_form->firstNode(); node != nullptr; node = node->nextNode()) {
            if (node->isKindOf(engine::GoGuiRootComponent::staticClassId()))
                continue;
            engine::GoGuiComponent* c = engine::GoGuiComponent::fromNode(node);
            if (c != nullptr && c->tabId() == 5)
                c->setComponentFlags(c->componentFlags() & ~engine::GoGuiComponent::kVisible);
        }
    }
    focusFirstComponent();
}

// MA 0x00084c60 MAMenuMain::OnActivate (assembly read)
std::uint32_t MAMenuMain::onActivate(engine::GoGuiComponent* component) {
    std::uint32_t command = MAGoGuiDispatch::onActivate(component); // MA 0x001a9f80
    if (component != nullptr) {
        if (component->activateCommand() == engine::classId("MAMenuMultiGames")) // 0x003841c0
            command = engine::classId("MAMenuNetSelect");                        // 0x0038386c
        else if (component->tabId() == 1)
            command = engine::classId("MAPlayerProfileCampaignSelect"); // 0x00383b80
        else if (component->tabId() == 3)
            command = engine::classId("MAPlayerProfileSelect"); // 0x003840fc
    }
    if (!hasEnoughFreeSpace()) {
        PopupStyle style;
        style.height = 0xc8;
        style.panelColour = {0, 0, 0, 0xff};
        const std::uint32_t answer =
            messageBox(this, 0x7e10, 0x7ce0, kPopupOk | kPopupB4, &style, nullptr, 0, false, 0);
        if (answer == kPopupB4) {
            pending::App_LaunchDashboardMemory(); // XLaunchNewImage(NULL, {2, 0, 0x55, 10})
            // MA 0x0001efb0 Verify: the launch does not return.
            log::error("frontend: Error calling XLaunchNewImage for the dashboard! "
                       "(c:\\mrmake\\buildMA\\src\\MAGoGui\\MAMenuMain.cpp:171)");
        }
    }
    return command;
}

// MA 0x00084ae0 MAMenuMain::HasEnoughFreeSpace
bool MAMenuMain::hasEnoughFreeSpace() {
    if (!savegames::list().empty()) // XFindFirstSaveGame("U:\\"), XFindClose (OpenMA's save store)
        return true;
    if (const std::optional<std::uint64_t> saves = savegames::freeBytes();
        saves && *saves < kMinimumFreeBytes)
        return false; // GetDiskFreeSpaceExA("U:\\")
    std::uint64_t free = 0;
    if (pending::Drive_FreeBytes("T:\\", &free) && free < kMinimumFreeBytes)
        return false;
    return true;
}

} // namespace ma::game
