#include "game/frontend/MAGoGuiDispatch.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/gogui/GoGuiManager.h"
#include "game/frontend/G32Pending.h"
#include "game/frontend/MenuInput.h"
#include "game/world/World.h"
#include "input/Channels.h"
#include "game/audio/ChatterBox.h"
#include "game/frontend/FrontEnd.h"
#include "game/gui/ControllerMonitor.h"
#include "game/player/MAPlayer.h"

namespace ma::game {

namespace pending = g32_pending;
using engine::GoGuiComponent;
using engine::GoGuiForm;

namespace {

int g_menuDevice = 0;                             // 0x003838f8
std::uint32_t g_lastInputTime = 0;                // 0x003838f4
bool g_monitorWatchesPorts = false;               // 0x0038495d
ControllerMonitor* g_controllerMonitor = nullptr; // 0x00383900

// The input channels the handles read (input::Channel).
constexpr int kStart = input::kChStart;
constexpr int kBack = input::kChBack;
constexpr int kA = input::kChA;
constexpr int kB = input::kChB;

std::uint32_t gameTimeMs() {
    return engine::gameTimer().gameTimeMs();
}

std::optional<std::u16string> textOf(std::uint32_t id) {
    if (id == 0)
        return std::nullopt;
    return World::get().getText(id); // World::Get, TextManager::GetString (MA 0x0021c700)
}

} // namespace

int MAGoGuiDispatch::menuDevice() {
    return g_menuDevice;
}
void MAGoGuiDispatch::setMenuDevice(int device) {
    g_menuDevice = device;
}
std::uint32_t MAGoGuiDispatch::lastInputTime() {
    return g_lastInputTime;
}
void MAGoGuiDispatch::setLastInputTime(std::uint32_t ms) {
    g_lastInputTime = ms;
}
bool MAGoGuiDispatch::monitorWatchesPorts() {
    return g_monitorWatchesPorts;
}
void MAGoGuiDispatch::setMonitorWatchesPorts(bool on) {
    g_monitorWatchesPorts = on;
}

// MA 0x000863c0 MAGoGuiDispatch::ctor
MAGoGuiDispatch::MAGoGuiDispatch()
    : m_start(menu_input::bind(0, 0)), m_back(menu_input::bind(0, 0)), m_a(menu_input::bind(0, 0)),
      m_b(menu_input::bind(0, 0)) {}

// MA 0x00086470 MAGoGuiDispatch::dtor, MA 0x000868b0 MAGoGuiDispatch::ScalarDeletingDtor
MAGoGuiDispatch::~MAGoGuiDispatch() {
    // OpenMA: the controller-removed form, which Close dismisses, is not left
    // behind when the screen goes while it is up (the original keeps it).
    delete m_controllerRemovedForm;
}

// MA 0x00086850 MAGoGuiDispatch::Create
std::unique_ptr<engine::RuntimeObj> MAGoGuiDispatch::create() {
    return std::make_unique<MAGoGuiDispatch>();
}

std::uint32_t MAGoGuiDispatch::staticClassId() {
    static const std::uint32_t id = engine::classId("MAGoGuiDispatch");
    return id;
}

// MA 0x00086210 MAGoGuiDispatch::GetRuntimeClass
const moe::ClassInfo& MAGoGuiDispatch::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAGoGuiDispatch");
    return info;
}

// MA 0x00086270 MAGoGuiDispatch::Process
std::uint32_t MAGoGuiDispatch::process() {
    checkControllers();                     // slot 19
    const std::uint32_t command = update(); // slot 5
    if (m_controllerRemoved) {
        if (m_controllerRemovedForm != nullptr)
            updateForm(m_controllerRemovedForm); // slot 15
        if (command != engine::kCommandGame)
            return engine::kCommandNone;
    }
    return command;
}

// MA 0x000862b0 MAGoGuiDispatch::CheckControllers
void MAGoGuiDispatch::checkControllers() {
    if (m_controllerRemoved || !m_watchControllers)
        return;
    int i = 0;
    if (PlayerList::countLocal() <= 0)
        return;
    while (pending::PlayerList_LocalPadConnected(i)) { // MA 0x000d3460
        ++i;
        if (PlayerList::countLocal() <= i)
            return;
    }
    g_monitorWatchesPorts = false;
    m_controllerRemoved = true;
}

// MA 0x00086300 (named maybe_MAGoGuiDispatch::RenderControllerRemoved)
void MAGoGuiDispatch::renderControllerRemoved() {
    if (m_controllerRemoved && m_controllerRemovedForm != nullptr)
        renderForm(m_controllerRemovedForm); // slot 16
}

// MA 0x00086330 (named MAGoGuiDispatch::RenderFEBackground)
void MAGoGuiDispatch::updateBackgroundForm() {
    if (m_showBackground && backgroundForm() != nullptr)
        updateForm(backgroundForm()); // slot 15
}

// MA 0x00086350 MAGoGuiDispatch::GetControllerMonitor
ControllerMonitor* MAGoGuiDispatch::controllerMonitor() {
    if (g_controllerMonitor == nullptr)
        g_controllerMonitor = pending::ControllerMonitor_Create(); // new(0x1c), MA 0x000c3a90
    return g_controllerMonitor;
}

// MA 0x00086480 MAGoGuiDispatch::Render
void MAGoGuiDispatch::render() {
    GoGuiDispatch::render();
    if (m_controllerRemoved && m_controllerRemovedForm != nullptr)
        renderForm(m_controllerRemovedForm); // slot 16
}

// MA 0x000864a0 MAGoGuiDispatch::DismissControllerRemoved
void MAGoGuiDispatch::dismissControllerRemoved() {
    ControllerMonitor* monitor = controllerMonitor();
    if (monitor == nullptr)
        return;
    m_controllerRemoved = false;
    pending::ControllerMonitor_ClearForm(monitor); // MA 0x000119d0
    if (m_controllerRemovedForm != nullptr) {
        removeForm(m_controllerRemovedForm);
        delete m_controllerRemovedForm; // its slot 0 with 1
        m_controllerRemovedForm = nullptr;
    }
}

// MA 0x000864e0 MAGoGuiDispatch::Close
void MAGoGuiDispatch::close() {
    if (m_controllerRemoved) {
        if (ControllerMonitor* monitor = controllerMonitor()) {
            m_controllerRemoved = false;
            pending::ControllerMonitor_ClearForm(monitor); // MA 0x000119d0
            if (m_controllerRemovedForm != nullptr) {
                removeForm(m_controllerRemovedForm);
                delete m_controllerRemovedForm;
                m_controllerRemovedForm = nullptr;
            }
        }
    }
    // The list's end is read each time round.
    for (std::size_t i = 0; i < m_forms.size(); ++i)
        engine::DBNode::releaseTree(m_forms[i]->root()); // MA 0x00022c40
}

// MA 0x00086550 MAGoGuiDispatch::UpdateForm
std::uint32_t MAGoGuiDispatch::updateForm(GoGuiForm* form) {
    if (!form->isEnabled())
        return engine::kCommandNone;
    return form->update(); // the form's slot 9
}

// MA 0x00086570 MAGoGuiDispatch::RenderForm
void MAGoGuiDispatch::renderForm(GoGuiForm* form) {
    if (!form->isVisible())
        return;
    preRenderForm(form);  // slot 22
    form->render();       // the form's slot 10
    postRenderForm(form); // slot 23
}

// MA 0x000865a0 MAGoGui::HandleNavigation (assembly read)
void MAGoGuiDispatch::handleNavigation() {
    if (m_pressed != nullptr)
        return;
    // x87: the frame time (the double 0x00364600) stored as a float first.
    const float dt = static_cast<float>(engine::gameTimer().frameDt());
    Vec3 direction{0.0f, 0.0f, 0.0f};
    const input::ChannelTable* table = menu_input::channels();
    const int device = g_menuDevice;
    const auto step = [&](input::MenuRepeat& repeat, bool (input::ChannelTable::*pressedFn)(int) const,
                          bool (input::ChannelTable::*heldFn)(int) const) {
        // Input::Menu*Pressed first; *Held only when it neither fired nor
        // reached the repeat time.
        const bool isPressed = table != nullptr && (table->*pressedFn)(device);
        const bool isHeld = !isPressed && !(input::MenuRepeat::kInterval <= repeat.held) &&
                            table != nullptr && (table->*heldFn)(device);
        return repeat.step(isPressed, isHeld, dt);
    };
    if (step(m_repeatUp, &input::ChannelTable::menuUpPressed, &input::ChannelTable::menuUpHeld))
        direction.y = -1.0f;
    if (step(m_repeatDown, &input::ChannelTable::menuDownPressed, &input::ChannelTable::menuDownHeld))
        direction.y = 1.0f;
    if (step(m_repeatLeft, &input::ChannelTable::menuLeftPressed, &input::ChannelTable::menuLeftHeld))
        direction.x = -1.0f;
    if (step(m_repeatRight, &input::ChannelTable::menuRightPressed, &input::ChannelTable::menuRightHeld))
        direction.x = 1.0f;
    // x87: ((z*z + x*x) + y*y) stored as the float argument of
    // Math::SqrtClamped (MA 0x001f5c80), compared with 0.0f (0x002e83ac);
    // equal skips, anything else (NaN too) goes on.
    const X87 sum =
        (static_cast<X87>(direction.z) * direction.z + static_cast<X87>(direction.x) * direction.x) +
        static_cast<X87>(direction.y) * direction.y;
    const X87 length = math::sqrtClamped(static_cast<float>(sum));
    if (length == 0.0)
        return;
    g_lastInputTime = gameTimeMs();
    onNavigate(&direction, 0); // slot 10
    GoGuiComponent* focus = m_focus;
    if (focus == nullptr) {
        focusFirstComponent();
        return;
    }
    GoGuiComponent* next = findComponentInDirection(focus, direction);
    if (next == nullptr)
        return;
    setFocus(next, 1);
    if (next != focus)
        ChatterBox::get()->playEvent(("FE_MoveHighlight"), nullptr, false);
}

// MA 0x000867a0 MAGoGuiDispatch::LoadForm
GoGuiForm* MAGoGuiDispatch::loadForm(std::string_view path) {
    auto* form = new GoGuiForm();
    engine::SerializeObj* first = form->loadFile(World::defaultFileManager(), path); // MA 0x00022750
    if (first == nullptr) {
        delete form; // its slot 0 with 1
        return nullptr;
    }
    form->setRoot(static_cast<engine::DBNode*>(first)); // +0x2c
    addForm(form);                                      // MA 0x00069330
    g_lastInputTime = gameTimeMs();
    return form;
}

// MA 0x000868d0 MAGoGuiDispatch::HandleControllerRemoved
void MAGoGuiDispatch::handleControllerRemoved() {
    ControllerMonitor* monitor = controllerMonitor();
    if (monitor == nullptr)
        return;
    if (!pending::ControllerMonitor_HasForm(monitor) || m_controllerRemovedForm == nullptr) {
        if (m_controllerRemovedForm == nullptr) {
            pending::ControllerMonitor_ClearForm(monitor); // MA 0x000119d0
            m_controllerRemovedForm = loadForm("menus\\pause\\p_ControllerRemoved.ggf");
        }
        pending::ControllerMonitor_SetForm(monitor, m_controllerRemovedForm); // MA 0x000c3d20
        if (m_controllerRemovedForm != nullptr) {
            engine::DBNode::initializeTree(m_controllerRemovedForm->root()); // MA 0x00022c10
            removeForm(m_controllerRemovedForm); // drawn and updated apart from the list
        }
    }
    if (pending::ControllerMonitor_HasForm(monitor) && pending::ControllerMonitor_PadsBack(monitor))
        dismissControllerRemoved();
}

// MA 0x00086960 MAGoGuiDispatch::Open
void MAGoGuiDispatch::open() {
    if (m_resetDeviceOnOpen)
        g_menuDevice = 0;
    bindMenuButtons(); // slot 26
    g_lastInputTime = gameTimeMs();
    if (m_showBackground && backgroundForm() == nullptr) {
        GoGuiForm* form = loadForm("menus\\FEBackground\\FEBackground.ggf");
        setBackgroundForm(form);
        if (form != nullptr) {
            removeForm(form); // updated and drawn first by GoGuiDispatch, not as a listed form
            engine::DBNode::initializeTree(form->root());
        }
    }
    for (std::size_t i = 0; i < m_forms.size(); ++i)
        engine::DBNode::initializeTree(m_forms[i]->root()); // MA 0x00022c10
    clearPressed();
}

// MA 0x000869f0 MAGoGuiDispatch::ProcessButtons
std::uint32_t MAGoGuiDispatch::processButtons() {
    using menu_input::pressed;
    using menu_input::released;
    if (pressed(m_start))
        notifyCommand(engine::kCommandAccept, nullptr); // slot 9
    if (m_backSound && ((m_faceButtons && pressed(m_b)) || pressed(m_back)))
        ChatterBox::get()->playEvent(("FE_Back"), nullptr, false);
    if ((m_faceButtons && released(m_b)) || released(m_back)) {
        notifyCommand(engine::kCommandReject, nullptr);
        if (!canGoBack()) // slot 20
            return engine::kCommandNone;
        if (m_manager != nullptr && m_manager->requestPop())
            return engine::kCommandReject;
    }
    if (((m_faceButtons && pressed(m_a)) || pressed(m_start)) && m_pressed == nullptr && m_focus != nullptr) {
        GoGuiComponent* focus = m_focus;
        setPressed(focus);
        onHighlight(focus, true); // slot 18
    }
    if ((m_faceButtons && released(m_a)) || released(m_start)) {
        // The port that let go of A or Start.
        m_activePort = 0;
        for (int port = 1; port < 5; ++port) {
            if (released(menu_input::bind(kA, port)) || released(menu_input::bind(kStart, port))) {
                m_activePort = port;
                break;
            }
        }
        GoGuiComponent* button = m_pressed;
        if (button != nullptr) {
            std::uint32_t command = onActivate(button); // slot 21
            if (command == kActivateHandled) {
                clearPressed();
                onHighlight(button, false);
            } else {
                notifyCommand(engine::kCommandSelect, button);
                onAccept(button); // slot 11
                clearPressed();
                onHighlight(button, false);
                if (command == engine::kCommandNone)
                    command = button->activateCommand(); // +0x90
                if (command != engine::kCommandReject || canGoBack())
                    return command;
            }
        }
    }
    return engine::kCommandNone;
}

// MA 0x00086ba0 MAGoGuiDispatch::Update
std::uint32_t MAGoGuiDispatch::update() {
    const bool wasRemoved = m_controllerRemoved;
    if (!wasRemoved) {
        if (m_attractEnabled && kAttractIdleMs < gameTimeMs() - g_lastInputTime) {
            g_lastInputTime = 0;
            return engine::classId("MAGenericLoadingScreen"); // 0x003841b8
        }
        if (!m_inputLocked) {
            if (const std::uint32_t command = processButtons(); command != engine::kCommandNone) { // slot 24
                GoGuiDispatch::update();
                return command;
            }
            handleNavigation(); // slot 25
        }
    } else {
        handleControllerRemoved();
    }
    const std::uint32_t command = GoGuiDispatch::update();
    if (wasRemoved || m_controllerRemoved)
        return engine::kCommandNone;
    if (command == engine::kCommandReject && !canGoBack())
        return engine::kCommandNone;
    return command;
}

// MA 0x00086220 (named MAGoGuiDispatch::ResetInputRepeat)
void MAGoGuiDispatch::bindMenuButtons() {
    m_start = menu_input::bind(kStart, g_menuDevice);
    m_back = menu_input::bind(kBack, g_menuDevice);
    m_b = menu_input::bind(kB, g_menuDevice);
    m_a = menu_input::bind(kA, g_menuDevice);
}

// MA 0x00086150 MAGoGuiDispatch::ShowPopup
GoGuiForm* MAGoGuiDispatch::showPopup(std::uint32_t bodyId, std::uint32_t headingId, std::uint32_t buttons,
                                      const PopupStyle* style, bool dim) {
    const std::optional<std::u16string> heading = textOf(headingId);
    const std::optional<std::u16string> body = textOf(bodyId);
    return frontend::createPopupForm(body, heading, buttons, style, dim);
}

// MA 0x000861a0 MAGoGuiDispatch::MessageBox
std::uint32_t MAGoGuiDispatch::messageBox(engine::GoGuiDispatch* owner, std::uint32_t bodyId,
                                          std::uint32_t headingId, std::uint32_t buttons,
                                          const PopupStyle* style, ModalCallback callback,
                                          std::uintptr_t callbackArg, bool dim, int port) {
    const std::optional<std::u16string> heading = textOf(headingId);
    const std::optional<std::u16string> body = textOf(bodyId);
    return frontend::runModalMessageBox(owner, body, heading, buttons, style, callback, callbackArg, dim,
                                        port);
}

} // namespace ma::game
