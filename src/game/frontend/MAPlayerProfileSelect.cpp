#include "game/frontend/MAPlayerProfileSelect.h"

#include "engine/bootstrap/Registry.h"
#include "engine/core/Debug.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/gogui/GoGuiRootComponent.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "game/app/Launch.h"
#include "game/audio/ChatterBox.h"
#include "game/frontend/FrontEnd.h"
#include "game/frontend/G33Pending.h"
#include "game/frontend/MACampaignManager.h"
#include "game/frontend/MAPlayerSetup.h"
#include "game/frontend/MenuInput.h"
#include "game/frontend/PlayerProfile.h"
#include "game/frontend/SaveGames.h"
#include "game/frontend/WideText.h"
#include "game/gui/MAComponentCycle.h"
#include "game/gui/MAComponentDebugText.h"
#include "game/mission/MARoot.h"
#include "game/world/World.h"

#include <cstdio>

namespace ma::game {

namespace pending = g33_pending;
using engine::GoGuiComponent;

namespace {

bool g_returnToCampaign = false; // 0x00383c88
bool g_hasProfiles = false;      // 0x00383c89
bool g_setupHasProfiles = false; // 0x00384100 (MAPlayerProfileSelect's)
std::u16string g_shownName;      // 0x00383c90, the profile last shown
std::u16string g_buffer383b88;   // 0x00383b88, emptied by Open (no reader found)
std::int32_t g_setupLast = -1;   // 0x0034b650, set -1 by MAPlayerProfileSelect::Open (no reader found)

void setVisibleFlag(GoGuiComponent* c, bool on) {
    if (c == nullptr)
        return;
    const std::uint32_t flags = c->componentFlags();
    c->setComponentFlags(on ? (flags | GoGuiComponent::kVisible) : (flags & ~GoGuiComponent::kVisible));
}

// Slot 22 (+0x58) of the texts: MAComponentDebugText::SetText(id).
void setText(GoGuiComponent* c, std::uint32_t id) {
    if (MAComponentDebugText* t = MAComponentDebugText::from(c))
        t->setText(id);
}

bool isCycle(const GoGuiComponent* c) {
    return c != nullptr && c->isKindOf(engine::classId("MAComponentCycle")); // 0x003845f8
}

// The message boxes' style: a black panel 200 high (MA 0x00084f00, then
// the height and the panel colour).
PopupStyle blackBoxStyle() {
    PopupStyle style;
    style.height = 200;
    style.panelColour = {0, 0, 0, 0xff};
    return style;
}

// The modal boxes' style: 320 x 240 (MA 0x00084f00 copied by MA 0x00091f40).
PopupStyle smallBoxStyle() {
    PopupStyle style;
    style.width = 0x140;
    style.height = 0xf0;
    return style;
}

// MA 0x00095550 / MA 0x00099050: U: asked for its free bytes; under 0xc000
// a message box (0x7e10, heading 0x7ce0, A and the dashboard's B) and false.
bool hasEnoughFreeSpaceFor(MAGoGuiDispatch* owner, const char* file, int line) {
    const std::optional<std::uint64_t> free = savegames::freeBytes(); // GetDiskFreeSpaceExA("U:\")
    if (!free || *free >= MAPlayerProfileCampaignSelect::kMinimumFreeBytes)
        return true;
    PopupStyle style = blackBoxStyle();
    const std::uint32_t answer =
        MAGoGuiDispatch::messageBox(owner, 0x7e10, 0x7ce0, kPopupOk | kPopupB4, &style, nullptr, 0, false, 0);
    if (answer == kPopupB4) {
        // XLaunchNewImage(NULL, {2, 0, 0x55, 10}): the dashboard's memory
        // page. OpenMA has no dashboard; the launch "fails".
        engine::verify("Error calling XLaunchNewImage for the dashboard!", file, line);
    }
    return false;
}

// The root's children, the first exact MAComponentCycle (0x003845f8).
GoGuiComponent* findBarrel(engine::GoGuiForm* form) {
    engine::DBNode* root = form != nullptr ? form->root() : nullptr;
    for (engine::DBNode* node = root != nullptr ? root->child() : nullptr; node != nullptr;
         node = node->sibling()) {
        GoGuiComponent* c = GoGuiComponent::fromNode(node);
        if (c != nullptr && c->classId() == engine::classId("MAComponentCycle")) // RuntimeObj::IsClass
            return c;
    }
    return nullptr;
}

// The saves' names in the barrel (XFindFirstSaveGame("U:\"), the rest with
// XFindNextSaveGame, XFindClose); whether there were any. OpenMA: the
// original adds them without checking for a barrel.
bool listSaves(GoGuiComponent* barrel) {
    if (barrel != nullptr)
        static_cast<MAComponentCycle*>(barrel)->clear(); // MA 0x000bc4a0
    bool any = false;
    for (const std::u16string& name : savegames::list()) {
        if (barrel != nullptr)
            static_cast<MAComponentCycle*>(barrel)->addItem(name, 0, 0, true); // MA 0x000bc360
        any = true;
    }
    if (barrel != nullptr)
        static_cast<MAComponentCycle*>(barrel)->selectFirst();
    return any;
}

// The components of a profile screen's form: tabs 10-12 texts, exact
// MAComponentImages with tabs 3-6 the difficulty pictures.
void classifyProfileForm(engine::GoGuiForm* form, ProfileInfoComponents& info) {
    for (engine::DBNode* node = form != nullptr ? form->firstNode() : nullptr; node != nullptr;
         node = node->nextNode()) {
        if (node->isKindOf(engine::GoGuiRootComponent::staticClassId())) // 0x003685c4
            continue;
        GoGuiComponent* c = GoGuiComponent::fromNode(node);
        if (c == nullptr)
            continue;
        const auto tab = static_cast<std::int32_t>(c->tabId());
        if (tab == 10)
            info.layoutText = c;
        else if (tab == 11)
            info.difficultyText = c;
        else if (tab == 12)
            info.missionText = c;
        if (c->classId() == engine::classId("MAComponentImage") && 2 < tab && tab < 7) // 0x00383a88
            info.difficulty[static_cast<std::size_t>(tab - 3)] = c;
    }
}

// MA 0x00095a10 MAPlayerProfileCampaignSelect::ShowProfileInfo and its copy
// MA 0x000992e0: the focused barrel's profile loaded into player 1's slot
// and summarised.
void showProfileInfoOf(GoGuiComponent* focus, const ProfileInfoComponents& info) {
    // A MoeEntityLibrary on the stack for the mission's header.
    if (!isCycle(focus))
        return;
    const std::u16string name = static_cast<MAComponentCycle*>(focus)->selectedText();
    if (!MACampaignManager::loadProfile(name, 0)) {
        // No profile: the first picture shown, the others hidden, the texts 0x42.
        for (std::size_t i = 0; i < info.difficulty.size(); ++i)
            setVisibleFlag(info.difficulty[i], i == 0);
        setText(info.layoutText, 0x42);
        setText(info.difficultyText, 0x42);
        setText(info.missionText, 0x42);
        return;
    }
    const PlayerProfile& profile = profiles::slot(0);
    const std::uint32_t difficulty = profile.difficulty(); // +0x134
    for (std::size_t i = 0; i < info.difficulty.size(); ++i)
        setVisibleFlag(info.difficulty[i], difficulty == i);
    const std::uint32_t layout = profile.thumbstickLayout(); // +0x120
    if (layout == 0)
        setText(info.layoutText, 0x65);
    else if (layout == 1)
        setText(info.layoutText, 0x66);
    if (difficulty <= 3)
        setText(info.difficultyText, 0x3ac + difficulty); // GREEN .. ELITE
    const std::string file = profile.file();              // +0x54
    if (file.empty() || file == "OpeningCinema.mgv") {
        setText(info.missionText, 0x7d94);
        return;
    }
    if (file == "ClosingCinema.mgv") {
        setText(info.missionText, 0x7d95);
        return;
    }
    // The mission's header: its first entity, the MARoot, holds the title.
    engine::MoeEntityLibrary library;
    engine::MoeEntityLibrary::setLoadFirstEntityOnly(true); // 0x0036876c
    char path[260];
    std::snprintf(path, sizeof path, "\\Missions\\%s", file.c_str());
    engine::MoeEntity* root = library.load(campaign::gameFiles(), path, false); // MA 0x0006e830
    if (root != nullptr) {
        library.setRoot(root);
        // MoeEntity::IsExactly(MARoot), its answer unused; the title +0x108
        // read regardless (OpenMA: only from an MARoot).
        if (const MARoot* r = MARoot::from(root)) {
            const std::uint32_t title = r->titleText();
            World::get();
            setText(info.missionText, title);
        }
        library.clear(false);
    }
    engine::MoeEntityLibrary::setLoadFirstEntityOnly(false);
}

} // namespace

// === MAPlayerProfileCampaignSelect =============================================================

bool MAPlayerProfileCampaignSelect::returnToCampaign() {
    return g_returnToCampaign;
}
void MAPlayerProfileCampaignSelect::setReturnToCampaign(bool on) {
    g_returnToCampaign = on;
}
bool MAPlayerProfileCampaignSelect::hasProfiles() {
    return g_hasProfiles;
}
void MAPlayerProfileCampaignSelect::resetProcessState() {
    g_returnToCampaign = false;
    g_hasProfiles = false;
    g_shownName.clear();
    g_buffer383b88.clear();
}

// MA 0x00095470 MAPlayerProfileCampaignSelect::ctor
MAPlayerProfileCampaignSelect::MAPlayerProfileCampaignSelect() : m_y(menu_input::bind(0, 0)) {
    m_showBackground = true; // +0x1c
}

// MA 0x000954f0 MAPlayerProfileCampaignSelect::dtor, MA 0x00095740
// MAPlayerProfileCampaignSelect::ScalarDeletingDtor
MAPlayerProfileCampaignSelect::~MAPlayerProfileCampaignSelect() {
    delete m_form;
    m_form = nullptr;
}

// MA 0x000956e0 MAPlayerProfileCampaignSelect::Create
std::unique_ptr<engine::RuntimeObj> MAPlayerProfileCampaignSelect::create() {
    return std::make_unique<MAPlayerProfileCampaignSelect>();
}

std::uint32_t MAPlayerProfileCampaignSelect::staticClassId() {
    static const std::uint32_t id = engine::classId("MAPlayerProfileCampaignSelect"); // 0x00383b80
    return id;
}

// MA 0x00095460 MAPlayerProfileCampaignSelect::GetRuntimeClass
const moe::ClassInfo& MAPlayerProfileCampaignSelect::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAPlayerProfileCampaignSelect");
    return info;
}

// MA 0x00095550 (named maybe_MAPlayerProfileCampaignSelect::HasProfiles) (assembly read)
bool MAPlayerProfileCampaignSelect::hasEnoughFreeSpace() {
    return hasEnoughFreeSpaceFor(this, "c:\\mrmake\\buildMA\\src\\MAGoGui\\MAPlayerProfileCampaignSelect.cpp",
                                 0x1e9);
}

// MA 0x00095640 (named maybe_MAPlayerProfileCampaignSelect::CanCreateProfile) (assembly read)
bool MAPlayerProfileCampaignSelect::canCreateProfile(MAGoGuiDispatch* owner) {
    // XCreateSaveGame("U:\", L"SlotAvailTest", OPEN_ALWAYS, 1, ...)
    if (savegames::create(u"SlotAvailTest", true)) {
        savegames::remove(u"SlotAvailTest"); // XDeleteSaveGame
        return true;
    }
    PopupStyle style = blackBoxStyle();
    messageBox(owner, 0x7e46, 0, kPopupOk, &style, nullptr, 0, false, 0);
    return false;
}

// MA 0x00095760 (named maybe_MAPlayerProfileCampaignSelect::FillProfileList) (assembly read)
void MAPlayerProfileCampaignSelect::fillProfileList() {
    if (m_barrel == nullptr)
        m_barrel = findBarrel(m_form);
    g_hasProfiles = false;
    g_hasProfiles = listSaves(m_barrel);
    if (!g_hasProfiles) {
        PopupStyle style = smallBoxStyle();
        frontend::runModalMessageBox(this, World::get().getText(0x7e2e), std::nullopt, kPopupOk, &style,
                                     nullptr, 0, false, 0);
        g_hasProfiles = false;
    }
}

// MA 0x00095a10 MAPlayerProfileCampaignSelect::ShowProfileInfo
void MAPlayerProfileCampaignSelect::showProfileInfo() {
    showProfileInfoOf(m_focus, m_info);
}

// MA 0x00095dc0 MAPlayerProfileCampaignSelect::Update
std::uint32_t MAPlayerProfileCampaignSelect::update() {
    if (g_returnToCampaign) {
        g_returnToCampaign = false;
        return MACampaignManager::staticClassId(); // 0x003839e8
    }
    if (m_focus != nullptr && isCycle(m_focus)) {
        const std::u16string name = static_cast<MAComponentCycle*>(m_focus)->selectedText();
        if (!name.empty() && name != g_shownName) {
            showProfileInfo();
            g_shownName = name;
        }
    }
    if (menu_input::pressed(m_y))
        ChatterBox::get()->playEvent("FE_Activate", nullptr, false);
    if (menu_input::released(m_y) && hasEnoughFreeSpace() && canCreateProfile(this))
        return MAKeyboardNameEntry::staticClassId(); // 0x00383ff0
    return MAGoGuiDispatch::update();
}

// MA 0x00095ec0 MAPlayerProfileCampaignSelect::Open (assembly read)
void MAPlayerProfileCampaignSelect::open() {
    if (g_returnToCampaign) {
        if (m_form != nullptr)
            m_form->setVisible(false); // MA 0x00068c00
        return;
    }
    if (m_form != nullptr)
        m_form->setVisible(true);
    m_y = menu_input::bind(input::kChY, 0); // Bind(0xb, 0)
    g_buffer383b88.clear();                 // wcscpy(0x00383b88, L"")
    if (m_form != nullptr) {
        MAGoGuiDispatch::open();
        fillProfileList();
        focusFirstComponent();
        showProfileInfo();
        return;
    }
    m_form = loadForm("menus\\PlayerProfile\\PlayerProfileSelect.ggf");
    // OpenMA: a form that does not load leaves the screen empty (the
    // original walks it regardless).
    classifyProfileForm(m_form, m_info);
    MAGoGuiDispatch::open();
    focusFirstComponent();
    fillProfileList();
    showProfileInfo();
}

// MA 0x00095890 MAPlayerProfileCampaignSelect::OnActivate (assembly read)
std::uint32_t MAPlayerProfileCampaignSelect::onActivate(GoGuiComponent* component) {
    PopupStyle style = smallBoxStyle();
    World::get();
    if (savegames::list().empty()) { // XFindFirstSaveGame("U:\") found none
        if (!hasEnoughFreeSpace()) {
            MACampaignManager::newProfile(); // a profile that is not saved
            return MACampaignManager::staticClassId();
        }
        frontend::runModalMessageBox(this, World::get().getText(0x7e2e), std::nullopt, kPopupOk, &style,
                                     nullptr, 0, false, 0);
        return MAGoGuiDispatch::onActivate(component); // MA 0x001a9f80
    }
    // XFindClose; the mission select and the replay forgotten.
    campaign::setMissionSelect(true);
    launch::store().remove("mission_sel");
    launch::store().remove("mi");
    if (component != nullptr && isCycle(component)) {
        const std::u16string name = static_cast<MAComponentCycle*>(component)->selectedText();
        if (!name.empty()) {
            if (MACampaignManager::loadProfile(name, 0)) {
                MACampaignManager::setProfileName(name, 0);
                return MACampaignManager::staticClassId();
            }
            // swprintf(text, TextManager::GetString(0x7e0e), name)
            const wide::Arg args[] = {std::u16string_view(name)};
            const std::u16string text = wide::format(World::get().getText(0x7e0e), args, 0x200);
            frontend::runModalMessageBox(this, text, std::nullopt, kPopupOk, &style, nullptr, 0, false, 0);
        }
    }
    return MAGoGuiDispatch::onActivate(component);
}

// === MAPlayerProfileSelect =====================================================================

std::int32_t MAPlayerProfileSelect::field34b650() {
    return g_setupLast;
}
void MAPlayerProfileSelect::resetProcessState() {
    g_setupHasProfiles = false;
    g_setupLast = -1;
}

// MA 0x00098e30 MAPlayerProfileSelect::ctor
MAPlayerProfileSelect::MAPlayerProfileSelect() : m_y(menu_input::bind(0, 0)), m_x(menu_input::bind(0, 0)) {
    m_showBackground = true; // +0x1c
}

// MA 0x00098ec0 MAPlayerProfileSelect::dtor, MA 0x000991a0 MAPlayerProfileSelect::ScalarDeletingDtor
MAPlayerProfileSelect::~MAPlayerProfileSelect() {
    delete m_form;
    m_form = nullptr;
}

// MA 0x00099140 MAPlayerProfileSelect::Create
std::unique_ptr<engine::RuntimeObj> MAPlayerProfileSelect::create() {
    return std::make_unique<MAPlayerProfileSelect>();
}

std::uint32_t MAPlayerProfileSelect::staticClassId() {
    static const std::uint32_t id = engine::classId("MAPlayerProfileSelect"); // 0x003840fc
    return id;
}

// MA 0x00098d90 MAPlayerProfileSelect::GetRuntimeClass
const moe::ClassInfo& MAPlayerProfileSelect::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAPlayerProfileSelect");
    return info;
}

// MA 0x00099050 (named maybe_MAPlayerProfileSelect::Helper_99050)
bool MAPlayerProfileSelect::hasEnoughFreeSpace() {
    return hasEnoughFreeSpaceFor(this, "c:\\mrmake\\buildMA\\src\\MAGoGui\\MAPlayerProfileSelect.cpp", 0x22d);
}

// MA 0x00098da0 (named maybe_MAPlayerProfileSelect::Helper_98da0)
bool MAPlayerProfileSelect::refillProfileList() {
    g_setupHasProfiles = false;
    g_setupHasProfiles = listSaves(m_barrel);
    return g_setupHasProfiles;
}

// MA 0x000991c0 (named maybe_MAPlayerProfileSelect::Helper_991c0)
void MAPlayerProfileSelect::fillProfileList() {
    PopupStyle style = smallBoxStyle();
    World::get();
    if (m_barrel == nullptr)
        m_barrel = findBarrel(m_form);
    g_setupHasProfiles = false;
    g_setupHasProfiles = listSaves(m_barrel);
    if (!g_setupHasProfiles)
        frontend::runModalMessageBox(this, World::get().getText(0x7e2e), std::nullopt, kPopupOk, &style,
                                     nullptr, 0, false, 0);
}

// MA 0x000992e0 (named maybe_MAPlayerProfileSelect::Helper_992e0)
void MAPlayerProfileSelect::showProfileInfo() {
    showProfileInfoOf(m_focus, m_info);
}

// MA 0x00099940 MAPlayerProfileSelect::Open
void MAPlayerProfileSelect::open() {
    m_y = menu_input::bind(input::kChY, 0); // Bind(0xb, 0)
    m_x = menu_input::bind(input::kChX, 0); // Bind(10, 0)
    g_setupLast = -1;                       // 0x0034b650
    if (m_form == nullptr) {
        m_form = loadForm("menus\\PlayerProfileSetup\\PlayerProfileSetup.ggf");
        classifyProfileForm(m_form, m_info); // OpenMA: a missing form is not walked
    }
    MAGoGuiDispatch::open();
    focusFirstComponent();
    fillProfileList();
    showProfileInfo();
}

// MA 0x00098f20 MAPlayerProfileSelect::OnActivate
std::uint32_t MAPlayerProfileSelect::onActivate(GoGuiComponent* component) {
    PopupStyle style = smallBoxStyle();
    World::get();
    if (savegames::list().empty()) { // XFindFirstSaveGame("U:\")
        frontend::runModalMessageBox(this, World::get().getText(0x7e2e), std::nullopt, kPopupOk, &style,
                                     nullptr, 0, false, 0);
        return MAGoGuiDispatch::onActivate(component);
    }
    if (component != nullptr && isCycle(component)) {
        const std::u16string name = static_cast<MAComponentCycle*>(component)->selectedText();
        if (!name.empty()) {
            if (MACampaignManager::loadProfile(name, 0))
                return MAPlayerSetupEdit::staticClassId(); // 0x00383fe0
            const wide::Arg args[] = {std::u16string_view(name)};
            const std::u16string text = wide::format(World::get().getText(0x7e0e), args, 0x200);
            frontend::runModalMessageBox(this, text, std::nullopt, kPopupOk, &style, nullptr, 0, false, 0);
        }
    }
    return MAGoGuiDispatch::onActivate(component);
}

// MA 0x00099690 MAPlayerProfileSelect::Update (assembly read)
std::uint32_t MAPlayerProfileSelect::update() {
    PopupStyle style = smallBoxStyle();
    World::get();
    if (m_focus != nullptr && isCycle(m_focus)) {
        const std::u16string name = static_cast<MAComponentCycle*>(m_focus)->selectedText();
        if (name != profiles::name(0).view()) {
            showProfileInfo();
            profiles::name(0).assign(name); // wcscpy(0x00384078, name)
        }
    }
    if (menu_input::pressed(m_y) || menu_input::pressed(m_x))
        ChatterBox::get()->playEvent("FE_Activate", nullptr, false);
    if (menu_input::released(m_y) && hasEnoughFreeSpace() &&
        MAPlayerProfileCampaignSelect::canCreateProfile(this))
        return MAKeyboardNameEntry::staticClassId(); // 0x00383ff0
    if (!menu_input::released(m_x))
        return MAGoGuiDispatch::update();
    if (!savegames::list().empty()) {
        // "<0x7e0c>\n<the selected name>", A and B to answer.
        const std::u16string selected = static_cast<MAComponentCycle*>(m_barrel)->selectedText();
        std::u16string question = World::get().getText(0x7e0c);
        question += u"\n";
        question += selected;
        const std::uint32_t answer = frontend::runModalMessageBox(
            this, question, std::nullopt, kPopupA2 | kPopupB2, &style, nullptr, 0, false, 0);
        if (answer != 1)
            return engine::kCommandNone;
        // The save of that name deleted (XDeleteSaveGame), its box shown
        // whatever the deletion answered.
        bool deleted = false;
        for (const std::u16string& save : savegames::list()) {
            if (save == selected) {
                savegames::remove(save);
                frontend::runModalMessageBox(this, World::get().getText(0x7e0d), std::nullopt, kPopupOk,
                                             &style, nullptr, 0, false, 0);
                deleted = true;
                break;
            }
        }
        if (!deleted || refillProfileList())
            return engine::kCommandNone;
    }
    frontend::runModalMessageBox(this, World::get().getText(0x7e2e), std::nullopt, kPopupOk, &style, nullptr,
                                 0, false, 0);
    return engine::kCommandNone;
}

} // namespace ma::game
