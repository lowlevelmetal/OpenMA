#include "game/frontend/MAMenuPause.h"

#include "engine/bootstrap/Registry.h"
#include "engine/core/DBNode.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/gogui/GoGuiRootComponent.h"
#include "game/audio/ChatterBox.h"
#include "game/frontend/FrontEnd.h"
#include "game/frontend/G33Pending.h"
#include "game/frontend/MASingleHUDScreen.h"
#include "game/frontend/MenuInput.h"
#include "game/frontend/OpenMAMenus.h"
#include "game/gui/MAComponentDebugText.h"
#include "game/gui/MAComponentImage.h"
#include "game/mission/MissionState.h"
#include "game/net/CD1Net.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/world/World.h"

namespace ma::game {

namespace pending = g33_pending;
using engine::GoGuiComponent;

namespace {

std::uint32_t g_lastFocusTab = 0; // 0x003841b4

void setFlag(GoGuiComponent* c, std::uint32_t flag, bool on) {
    if (c == nullptr)
        return;
    const std::uint32_t flags = c->componentFlags();
    c->setComponentFlags(on ? (flags | flag) : (flags & ~flag));
}

// Slot 22 (+0x58) of the texts: MAComponentDebugText::SetText(id).
void setText(GoGuiComponent* c, std::uint32_t id) {
    if (MAComponentDebugText* t = MAComponentDebugText::from(c))
        t->setText(id);
}

void setTextA(GoGuiComponent* c, std::string_view text) {
    if (MAComponentDebugText* t = MAComponentDebugText::from(c))
        t->setTextA(text); // MA 0x0008d640
}

void setTextW(GoGuiComponent* c, std::u16string_view text) {
    if (MAComponentDebugText* t = MAComponentDebugText::from(c))
        t->setTextW(text); // MA 0x0008ced0
}

// The disabled state's colour of the friends button and the voice line.
constexpr ColourBytes kDisabledColour = {0x14, 0x14, 0x14, 0xff};

std::int32_t pausingPort() {
    return MASingleHUDScreen::pausingPort(); // 0x003841a4
}

bool onXboxLive() {
    return GameOptions::get().isMultiplayer() && CD1Net::get().mode() == 1; // +0x84, CD1Net +0x358
}

} // namespace

// === MAMenuPause ================================================================================

// MA 0x000a17c0 MAMenuPause::ctor
MAMenuPause::MAMenuPause() {
    m_resetDeviceOnOpen = false; // +0x24
    m_watchControllers = true;   // +0x23
}

// MA 0x000a1810 MAMenuPause::dtor, MA 0x000a1980 MAMenuPause::ScalarDeletingDtor
MAMenuPause::~MAMenuPause() {
    delete m_form;
    m_form = nullptr;
    delete m_objectives;
    m_objectives = nullptr;
}

// MA 0x000a18f0 MAMenuPause::Create
std::unique_ptr<engine::RuntimeObj> MAMenuPause::create() {
    return std::make_unique<MAMenuPause>();
}

std::uint32_t MAMenuPause::staticClassId() {
    static const std::uint32_t id = engine::classId("MAMenuPause"); // 0x003841a0
    return id;
}

// MA 0x000a17b0 MAMenuPause::GetRuntimeClass
const moe::ClassInfo& MAMenuPause::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAMenuPause");
    return info;
}

// MA 0x000a19a0 (unnamed)
bool MAMenuPause::findFriendsButton(engine::DBNode* node, std::uintptr_t self) {
    if (!node->isKindOf(engine::GoGuiComponent::staticClassId())) // 0x003684f8
        return true;
    GoGuiComponent* c = GoGuiComponent::fromNode(node);
    if (c == nullptr || c->activateCommand() != engine::classId("MAMenuOnlineFriends")) // +0x90, 0x00384158
        return true;
    reinterpret_cast<MAMenuPause*>(self)->m_friends = c;
    return false;
}

// MA 0x000a1a50 (named maybe_MAMenuPause::ToggleVoice)
void MAMenuPause::showVoice() {
    if (!GameOptions::get().isMultiplayer() || m_voiceName == nullptr || m_voiceState == nullptr)
        return;
    for (MAPlayer* player : PlayerList::players()) { // MA 0x000d2770 with no library
        if (player == nullptr || !player->isLocal() ||
            player->port() != pausingPort()) // +0xc2, MA 0x000d2390
            continue;
        const bool off = pending::CD1Net_Fn1a9cd0(pausingPort());
        setTextW(m_voiceName, player->name());              // MA 0x000d25d0
        std::u16string line = World::get().getText(0x7dc6); // World::GetText
        line += u": ";
        line += World::get().getText(off ? 0xc3 : 0xc4);
        m_voiceState->setState(pending::CD1Net_Fn1aba60(pausingPort()) ? 5 : 1); // GoGuiComponent::SetState
        frontend::setTextColour(m_voiceState, kDisabledColour, 5);               // MA 0x00084e60
        setTextW(m_voiceState, line);
        return;
    }
    setTextW(m_voiceName, u"");
    setTextW(m_voiceState, u"");
}

// MA 0x000a1bc0 MAMenuPause::Open
void MAMenuPause::open() {
    setMenuDevice(pausingPort() + 1); // 0x003838f8
    if (m_form == nullptr) {
        pending::StreamIO_EnableOpenLog(false);
        if (!GameOptions::get().isMultiplayer()) {
            m_form = loadForm("Menus\\pause\\pause.ggf");
        } else if (CD1Net::get().mode() != 1) {
            m_form = loadForm("Menus\\pause\\pause_localxbox.ggf");
        } else {
            m_form = loadForm("Menus\\pause\\pause_xboxlive.ggf");
            // GoGuiForm::FindComponentByRefId (MA 0x00068c70), the form read
            // unchecked (OpenMA: none without a form).
            m_voiceName = m_form != nullptr ? m_form->findComponentByRefId(200) : nullptr;
            m_voiceState = m_form != nullptr ? m_form->findComponentByRefId(0xc9) : nullptr;
            m_liveIcon = m_form != nullptr ? m_form->findComponentByRefId(0x4e) : nullptr;
            m_liveIconOn = true;
        }
        // OpenMA: its own option screens (VIDEO, KEYBOARD & MOUSE, ADVANCED) after VOLUME.
        openma_menus::addPauseEntries(m_form);
        MAGoGuiDispatch::open();
        pending::StreamIO_EnableOpenLog(true);
    }
    if (m_objectives == nullptr) {
        m_objectives = loadForm("Menus\\Objectives\\Objectives.ggf");
        if (m_objectives != nullptr) {
            engine::DBNode* root = m_objectives->root();
            engine::DBNode::initializeTree(root); // MA 0x00022c10
            // The root's first exact MAComponentDebugText shows the current
            // objective's text in a mission, typed at once.
            for (engine::DBNode* node = root != nullptr ? root->child() : nullptr; node != nullptr;
                 node = node->sibling()) {
                GoGuiComponent* c = GoGuiComponent::fromNode(node);
                if (c == nullptr || c->classId() != engine::classId("MAComponentDebugText")) // 0x00383a80
                    continue;
                const MissionState& state = MissionState::get();
                const MissionObjective& objective = state.objective(state.currentObjective()); // 0x00387ec8
                if (!GameOptions::get().isMultiplayer() && objective.enabled && !objective.complete) {
                    setText(c, objective.descId); // +0x14
                    if (MAComponentDebugText* t = MAComponentDebugText::from(c))
                        t->setTypingDone(true); // +0xc0
                    setFlag(c, GoGuiComponent::kVisible, true);
                } else {
                    setFlag(c, GoGuiComponent::kVisible, false);
                }
                break;
            }
        }
    }
    m_friends = nullptr;
    if (m_form != nullptr && m_form->root() != nullptr)
        engine::DBNode::traversePreOrder(m_form->root(), reinterpret_cast<std::uintptr_t>(this),
                                         &findFriendsButton,
                                         nullptr); // MA 0x000229c0
    if (m_friends != nullptr) {
        std::int32_t state = 5;
        if (onXboxLive()) {
            setFlag(m_friends, GoGuiComponent::kEnabled, true);
            if (!pending::CD1Net_Fn1aba60(pausingPort()))
                state = 1;
        } else {
            setFlag(m_friends, GoGuiComponent::kEnabled, false);
        }
        m_friends->setState(state);
        // The disabled state's colour (+0xf2) and alpha (+0x10c, 1.0f).
        if (MAComponentDebugText* t = MAComponentDebugText::from(m_friends))
            t->setStateColour(5, kDisabledColour, 1.0f);
    }
    m_inputLocked = false; // +0x20
    focusFirstComponent();
    showVoice();
}

// MA 0x000a1890 MAMenuPause::Close
void MAMenuPause::close() {
    MAGoGuiDispatch::close();
    removeForm(m_form);
    delete m_form;
    m_form = nullptr;
    removeForm(m_objectives);
    delete m_objectives;
    m_objectives = nullptr;
    removeAllForms();
    m_inputLocked = true; // +0x20
    // OpenMA: the form's components go with it (the original keeps the
    // stale pointers until the next form's are found).
    m_friends = nullptr;
    m_voiceName = nullptr;
    m_voiceState = nullptr;
    m_liveIcon = nullptr;
}

// MA 0x000a19e0 MAMenuPause::OnActivate
std::uint32_t MAMenuPause::onActivate(GoGuiComponent* component) {
    // OpenMA: no component counts as another button (the original reads it unchecked).
    if (component == nullptr || component->activateCommand() != engine::classId("MAMenuOnlineFriends"))
        return engine::kCommandNone;
    const std::int32_t port = m_activePort - 1; // +0x38
    if ((CD1Net::playMask() & (1u << (static_cast<std::uint32_t>(port) & 0x1f))) == 0 ||
        pending::CD1Net_Fn1aba60(port))
        return kActivateHandled;
    pending::OnlineFriends_Request(port); // 0x00384138 = 1, 0x00384139 = 1, 0x00384160 = port
    return engine::kCommandNone;
}

// MA 0x000a1df0 MAMenuPause::Update
std::uint32_t MAMenuPause::update() {
    if (!GameOptions::get().isMultiplayer())
        return MAGoGuiDispatch::update();
    if (m_liveIcon != nullptr) {
        const bool a = pending::CD1Net_LiveIconA(); // +0x701
        const bool b = pending::CD1Net_LiveIconB(); // +0x702
        const bool show = a || b;
        if (show && a != m_liveIconOn) {
            m_liveIconOn = a;
            if (MAComponentImage* image = MAComponentImage::from(m_liveIcon))
                image->setTexture(a ? "\\Sprites\\Controls\\LiveIcons\\xlive05.tif"
                                    : "\\Sprites\\Controls\\LiveIcons\\xlive02.tif"); // MA 0x0008f380
        }
        setFlag(m_liveIcon, GoGuiComponent::kVisible, show);
    }
    if (m_voiceState != nullptr && !pending::CD1Net_Fn1aba60(pausingPort())) {
        const input::ChannelState* black = menu_input::bind(input::kChBlack, pausingPort() + 1); // 0xc
        if (menu_input::pressed(black)) {
            ChatterBox::get()->playEvent("FE_Activate", nullptr, false);
        } else if (menu_input::released(black)) { // MA 0x00083180 Input::WasReleased
            const bool off = pending::CD1Net_Fn1a9cd0(pausingPort());
            pending::CD1Net_Fn1aedd0(pausingPort(), !off);
            showVoice();
        }
    }
    return MAGoGuiDispatch::update();
}

// === MAMenuObjectives ===========================================================================

std::uint32_t MAMenuObjectives::lastFocusTab() {
    return g_lastFocusTab;
}
void MAMenuObjectives::resetProcessState() {
    g_lastFocusTab = 0;
}

// MA 0x000a1ff0 MAMenuObjectives::ctor
MAMenuObjectives::MAMenuObjectives() : m_white(menu_input::bind(input::kChWhite, 0)) {
    m_watchControllers = true; // +0x23
}

// MA 0x000a20b0 MAMenuObjectives::dtor, MA 0x000a2910 MAMenuObjectives::ScalarDeletingDtor
MAMenuObjectives::~MAMenuObjectives() {
    delete m_form;
    m_form = nullptr;
}

// MA 0x000a28b0 MAMenuObjectives::Create
std::unique_ptr<engine::RuntimeObj> MAMenuObjectives::create() {
    return std::make_unique<MAMenuObjectives>();
}

std::uint32_t MAMenuObjectives::staticClassId() {
    static const std::uint32_t id = engine::classId("MAMenuObjectives"); // 0x003841ac
    return id;
}

// MA 0x000a1f80 MAMenuObjectives::GetRuntimeClass
const moe::ClassInfo& MAMenuObjectives::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAMenuObjectives");
    return info;
}

// MA 0x000a1f90 (named maybe_MAMenuObjectives::Helper_a1f90)
void MAMenuObjectives::stopVoice() {
    if (m_voice != 0) {
        ChatterBox::get()->stopEvent(m_voice); // MA 0x000d2220, MA 0x000d1290
        m_voice = 0;
    }
}

// MA 0x000a1fc0 MAMenuObjectives::Close
void MAMenuObjectives::close() {
    stopVoice();
    MAGoGuiDispatch::close();
}

// MA 0x000a2110 MAMenuObjectives::Open (assembly read)
void MAMenuObjectives::open() {
    pending::StreamIO_EnableOpenLog(false);
    if (m_form == nullptr)
        m_form = loadForm("menus\\Objectives\\Objectives.ggf");
    MAGoGuiDispatch::open();
    pending::StreamIO_EnableOpenLog(true);
    focusFirstComponent();
    const MissionState& state = MissionState::get();
    for (engine::DBNode* node = m_form != nullptr ? m_form->firstNode() : nullptr; node != nullptr;
         node = node->nextNode()) {
        if (node->isKindOf(engine::GoGuiRootComponent::staticClassId())) // 0x003685c4
            continue;
        GoGuiComponent* c = GoGuiComponent::fromNode(node);
        if (c == nullptr)
            continue;
        const std::uint32_t tab = c->tabId();
        if (tab == 3) {
            m_notice = c;
        } else if (tab >= 10 && tab <= 15) {
            // An objective's title; disabled and hidden when it is not used.
            const auto i = static_cast<int>(tab - 10);
            m_titles[static_cast<std::size_t>(i)] = c;
            const MissionObjective& objective = state.objective(i); // 0x00388690 + 0x68 * i
            if (!objective.enabled) {
                setFlag(c, GoGuiComponent::kEnabled, false);
                setFlag(c, GoGuiComponent::kVisible, false);
            } else {
                setText(c, objective.textId); // +0x10, slot 22
                if (objective.complete) {     // +0x58
                    setTextA(c, "COMPLETED");
                    if (i == 0) {
                        // The first title also shows the notice (OpenMA: when
                        // it came before; the original reads it unchecked).
                        setFlag(m_notice, GoGuiComponent::kVisible, true);
                        setTextA(m_notice, "COMPLETED");
                    }
                }
            }
        } else if (tab >= 0x14 && tab <= 0x19) {
            m_texts[tab - 0x14] = c;
        } else if (tab == 0x1e) {
            m_description = c;
            const MissionObjective& objective = state.objective(m_selected);
            if (objective.enabled)
                setText(c, objective.descId); // +0x14
        } else if (tab >= 0x28 && tab <= 0x2d) {
            const std::size_t i = tab - 0x28;
            m_pictures[i] = c;
            const MissionObjective& objective = state.objective(static_cast<int>(i));
            if (!objective.image.empty()) { // +0x18
                if (MAComponentImage* image = MAComponentImage::from(c))
                    image->setTexture(objective.image); // MA 0x0008f380
            }
        }
    }
}

// MA 0x000a2450 MAMenuObjectives::UpdateForm
std::uint32_t MAMenuObjectives::updateForm(engine::GoGuiForm* form) {
    if (m_focus != nullptr) {
        const std::uint32_t tab = m_focus->tabId();
        const bool changed = tab != g_lastFocusTab;
        if (changed)
            g_lastFocusTab = tab;
        if (tab >= 10 && tab <= 15) {
            const auto i = static_cast<int>(tab - 10);
            const MissionObjective& objective = MissionState::get().objective(i);
            if (objective.enabled) {
                // The objective's voice, once, as the focus comes to it.
                if (!objective.soundEvent.empty() && !form->flag3c() && changed) { // the form's +0x3c
                    stopVoice();
                    m_voice =
                        ChatterBox::get()->playEvent(objective.soundEvent, nullptr, false); // MA 0x000d2060
                }
                m_selected = i;
                for (int k = 0; k < kShown; ++k) {
                    setFlag(m_texts[static_cast<std::size_t>(k)], GoGuiComponent::kVisible, false);
                    setFlag(m_pictures[static_cast<std::size_t>(k)], GoGuiComponent::kVisible, false);
                }
                setFlag(m_texts[static_cast<std::size_t>(i)], GoGuiComponent::kVisible, true);
                GoGuiComponent* picture = m_pictures[static_cast<std::size_t>(i)];
                if (picture == nullptr) {
                    setFlag(m_notice, GoGuiComponent::kVisible, true); // read unchecked in the original
                    setTextA(m_notice, "NO IMAGE AVAILABLE");
                } else {
                    setFlag(picture, GoGuiComponent::kVisible, true);
                    setFlag(m_notice, GoGuiComponent::kVisible, false);
                }
                setText(m_description,
                        MissionState::get().objective(m_selected).descId); // unchecked in the original
            }
        }
    }
    return MAGoGuiDispatch::updateForm(form);
}

// MA 0x000a2870 MAMenuObjectives::Update
std::uint32_t MAMenuObjectives::update() {
    const std::uint32_t command = MAGoGuiDispatch::update();
    if (menu_input::pressed(m_white)) {
        m_whitePressed = true;
        return command;
    }
    if (menu_input::released(m_white) && m_whitePressed) {
        m_whitePressed = false;
        return engine::kCommandReject;
    }
    return command;
}

} // namespace ma::game
