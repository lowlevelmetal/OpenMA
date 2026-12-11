#include "game/frontend/MAGoGuiDispatch.h"

#include "core/Scalar.h"
#include "core/StringUtil.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/gogui/GoGuiManager.h"
#include "game/audio/ChatterBox.h"
#include "game/frontend/FrontEnd.h"
#include "game/frontend/MenuInput.h"
#include "game/gui/ControllerMonitor.h"
#include "game/gui/MAComponentCycle.h"
#include "game/gui/MAComponentCycleArrow.h"
#include "game/gui/MAComponentImage.h"
#include "game/gui/MAComponentSlider.h"
#include "game/player/MAPlayer.h"
#include "game/world/World.h"
#include "input/Channels.h"

#include <algorithm>
#include <cstdlib>
#include <utility>
#include <vector>

namespace ma::game {

using engine::GoGuiComponent;
using engine::GoGuiForm;

namespace {

int g_menuDevice = 0;              // 0x003838f8
std::uint32_t g_lastInputTime = 0; // 0x003838f4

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
    return ControllerMonitor::networkCheck();
}
void MAGoGuiDispatch::setMonitorWatchesPorts(bool on) {
    ControllerMonitor::setNetworkCheck(on);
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
    // OpenMA: the pointer's game frame (GoGuiPointer.h): what it did since the last one, taken whether or not
    // this screen uses it, so that nothing waits for a later screen; and whether the current screen is a menu
    // that takes it.
    m_pointerFrame = engine::GoGuiPointer::take();
    engine::GoGuiPointer::setMenuWantsPointer(takesPointer());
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
    while (PlayerList::localInputConnected(i)) { // MA 0x000d3460
        ++i;
        if (PlayerList::countLocal() <= i)
            return;
    }
    ControllerMonitor::setNetworkCheck(false); // 0x0038495d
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
    // The singleton 0x00383900 (unit G34's ControllerMonitor::instance; its
    // constructor stores it there too), made once and kept for good.
    if (ControllerMonitor::instance() == nullptr)
        new ControllerMonitor(); // new(0x1c), MA 0x000c3a90
    return ControllerMonitor::instance();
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
    monitor->clearForm(); // MA 0x000119d0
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
            monitor->clearForm(); // MA 0x000119d0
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
    if (!monitor->hasForm() || m_controllerRemovedForm == nullptr) { // MA 0x000c39f0
        if (m_controllerRemovedForm == nullptr) {
            monitor->clearForm(); // MA 0x000119d0
            m_controllerRemovedForm = loadForm("menus\\pause\\p_ControllerRemoved.ggf");
        }
        monitor->attach(m_controllerRemovedForm); // MA 0x000c3d20
        if (m_controllerRemovedForm != nullptr) {
            engine::DBNode::initializeTree(m_controllerRemovedForm->root()); // MA 0x00022c10
            removeForm(m_controllerRemovedForm); // drawn and updated apart from the list
        }
    }
    if (monitor->hasForm() && monitor->update()) // MA 0x000c39f0, MA 0x000c3cb0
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
        // A screen that cannot go back ends the buttons here: an A or Start of the same frame is not taken.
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
        if (const std::uint32_t command = activatePressed(); command != engine::kCommandNone)
            return command;
    }
    return engine::kCommandNone;
}

// OpenMA: the pointer's back (a right click, the B legend), as ProcessButtons' (MA 0x000869f0) for B or Back
// let go.
std::uint32_t MAGoGuiDispatch::requestBack() {
    notifyCommand(engine::kCommandReject, nullptr);
    if (!canGoBack()) // slot 20
        return engine::kCommandNone;
    if (m_manager != nullptr && m_manager->requestPop())
        return engine::kCommandReject;
    return engine::kCommandNone;
}

// ProcessButtons' activation (MA 0x000869f0, A or Start let go), shared with the pointer's (OpenMA).
std::uint32_t MAGoGuiDispatch::activatePressed() {
    GoGuiComponent* button = m_pressed;
    if (button == nullptr)
        return engine::kCommandNone;
    std::uint32_t command = onActivate(button); // slot 21
    if (command == kActivateHandled) {
        clearPressed();
        onHighlight(button, false);
        return engine::kCommandNone;
    }
    notifyCommand(engine::kCommandSelect, button);
    onAccept(button); // slot 11
    clearPressed();
    onHighlight(button, false);
    if (command == engine::kCommandNone)
        command = button->activateCommand(); // +0x90
    if (command != engine::kCommandReject || canGoBack())
        return command;
    return engine::kCommandNone;
}

// --- OpenMA: the pointer ---------------------------------------------------------------------------

namespace {

MAComponentCycleArrow* asCycleArrow(GoGuiComponent* c) {
    return c != nullptr && c->isKindOf(MAComponentCycleArrow::staticClassId())
               ? static_cast<MAComponentCycleArrow*>(c)
               : nullptr;
}

MAComponentSliderArrow* asSliderArrow(GoGuiComponent* c) {
    return c != nullptr && c->isKindOf(MAComponentSliderArrow::staticClassId())
               ? static_cast<MAComponentSliderArrow*>(c)
               : nullptr;
}

// The legend a component belongs to: 'A' or 'B' for a button_a / button_b image, its text child or the
// text it is the child of (the forms' "Button A" with its text, MAFrontEnd::CreateButtonLegend's text with
// its image), 0 otherwise.
char legendOf(GoGuiComponent* c) {
    const auto imageLegend = [](GoGuiComponent* image) -> char {
        const MAComponentImage* i = MAComponentImage::from(image);
        if (i == nullptr)
            return 0;
        if (str::iendsWith(i->textureName(), "button_a.tif"))
            return 'A';
        if (str::iendsWith(i->textureName(), "button_b.tif"))
            return 'B';
        return 0;
    };
    if (c == nullptr)
        return 0;
    if (const char l = imageLegend(c))
        return l;
    if (const char l = imageLegend(GoGuiComponent::fromNode(c->parent())))
        return l;
    for (engine::DBNode* child = c->child(); child != nullptr; child = child->sibling())
        if (const char l = imageLegend(GoGuiComponent::fromNode(child)))
            return l;
    return 0;
}

// A slider's value under the pointer's x (its positions across its viewport).
float sliderValueAt(const MAComponentSlider& slider, float x) {
    const engine::GoGuiRect r = slider.viewport();
    if (r.width <= 1)
        return slider.value();
    return std::clamp((x - static_cast<float>(r.x)) / static_cast<float>(r.width - 1), 0.0f, 1.0f);
}

} // namespace

void MAGoGuiDispatch::navigatePointer(int step) {
    if (step == 0)
        return;
    GoGuiComponent* focus = m_focus;
    if (focus == nullptr) {
        focusFirstComponent();
        return;
    }
    const Vec3 direction{0.0f, step < 0 ? -1.0f : 1.0f, 0.0f};
    onNavigate(&direction, 0); // slot 10
    GoGuiComponent* next = findComponentInDirection(focus, direction);
    if (next == nullptr || next == focus)
        return;
    setFocus(next, 1);
    ChatterBox::get()->playEvent(("FE_MoveHighlight"), nullptr, false);
}

std::uint32_t MAGoGuiDispatch::processPointer(const engine::PointerFrame& p) {
    if (!p.available) {
        m_pointerPressed = nullptr;
        m_pointerSlider = nullptr;
        m_pointerLegend = nullptr;
        return engine::kCommandNone;
    }
    const bool acted =
        p.moved || p.leftPresses > 0 || p.leftReleases > 0 || p.rightReleases > 0 || p.wheel != 0;
    if (acted)
        g_lastInputTime = gameTimeMs(); // the attract mode's idle time, as the pads' input restarts it
    GoGuiComponent* hover = buttonAt(p.position);
    // What the pointer is over: a button, else what the screen gives the focus to there (a row's label).
    GoGuiComponent* target = hover != nullptr ? hover : pointerFocusAt(p.position);
    // Hovering moves the focus (only when the pointer moves, so that it does not take the focus back from
    // the d-pad).
    if (p.moved && target != nullptr && target != m_focus && m_pressed == nullptr) {
        setFocus(target, 1);
        ChatterBox::get()->playEvent(("FE_MoveHighlight"), nullptr, false);
    }
    // A slider being dragged follows the pointer.
    if (MAComponentSlider* slider = MAComponentSlider::from(m_pointerSlider); slider != nullptr && p.leftDown)
        slider->setValueSnapped(sliderValueAt(*slider, p.position.x));

    for (int i = 0; i < p.leftPresses; ++i) {
        const std::vector<GoGuiComponent*> hits = componentsAt(p.position);
        GoGuiComponent* top = hits.empty() ? nullptr : hits.back();
        // An arrow steps the barrel or slider it is linked to.
        if (const MAComponentCycleArrow* arrow = asCycleArrow(top)) {
            if (MAComponentCycle* barrel = MAComponentCycle::from(arrow->linked())) {
                if (barrel->isButton() && barrel->state() != GoGuiComponent::kStateDisabled) {
                    setFocus(barrel, 1);
                    arrow->upArrow() ? barrel->selectPrevious() : barrel->selectNext();
                }
            }
            continue;
        }
        if (const MAComponentSliderArrow* arrow = asSliderArrow(top)) {
            if (MAComponentSlider* slider = MAComponentSlider::from(arrow->linked())) {
                if (slider->isButton() && slider->state() != GoGuiComponent::kStateDisabled) {
                    setFocus(slider, 1);
                    slider->step(arrow->upArrow() ? -1 : 1);
                }
            }
            continue;
        }
        if (hover == nullptr) {
            // A legend acts on its release.
            for (auto it = hits.rbegin(); it != hits.rend() && m_pointerLegend == nullptr; ++it)
                if (legendOf(*it) != 0)
                    m_pointerLegend = *it;
            // A click on what the screen focuses there (a row's label) focuses it, and does nothing else.
            if (m_pointerLegend == nullptr && target != nullptr && target != m_focus && m_pressed == nullptr) {
                setFocus(target, 1);
                ChatterBox::get()->playEvent(("FE_MoveHighlight"), nullptr, false);
            }
            continue;
        }
        if (hover != m_focus)
            setFocus(hover, 1);
        if (MAComponentSlider* slider = MAComponentSlider::from(hover);
            slider != nullptr && slider->sliderType() <= 1) {
            m_pointerSlider = slider;
            slider->setValueSnapped(sliderValueAt(*slider, p.position.x));
            continue;
        }
        if (MAComponentCycle* barrel = MAComponentCycle::from(hover);
            barrel != nullptr && !barrel->vertical()) {
            barrel->selectNext();
            continue;
        }
        if (m_pressed == nullptr && setPressed(hover)) {
            m_pointerPressed = hover;
            onHighlight(hover, true); // slot 18
        }
    }
    std::uint32_t command = engine::kCommandNone;
    for (int i = 0; i < p.leftReleases && command == engine::kCommandNone; ++i) {
        m_pointerSlider = nullptr;
        if (GoGuiComponent* legend = std::exchange(m_pointerLegend, nullptr)) {
            const std::vector<GoGuiComponent*> hits = componentsAt(p.position);
            const bool over =
                std::ranges::any_of(hits, [&](GoGuiComponent* c) { return legendOf(c) == legendOf(legend); });
            if (!over)
                continue;
            if (legendOf(legend) == 'B') {
                if (m_backSound)
                    ChatterBox::get()->playEvent(("FE_Back"), nullptr, false);
                command = requestBack();
            } else if (m_focus != nullptr && m_pressed == nullptr && setPressed(m_focus)) {
                m_activePort = p.port;
                onHighlight(m_focus, true);
                command = activatePressed();
            }
            continue;
        }
        GoGuiComponent* pressed = std::exchange(m_pointerPressed, nullptr);
        if (pressed == nullptr || pressed != m_pressed)
            continue;
        if (buttonAt(p.position) != pressed) {
            clearPressed();
            onHighlight(pressed, false);
            continue;
        }
        m_activePort = p.port; // the keyboard and mouse's port, as A's release gives the pad's
        command = activatePressed();
    }
    if (command != engine::kCommandNone)
        return command;
    if (p.rightReleases > 0) {
        if (m_backSound)
            ChatterBox::get()->playEvent(("FE_Back"), nullptr, false);
        if (const std::uint32_t back = requestBack(); back != engine::kCommandNone)
            return back;
    }
    if (p.wheel != 0) {
        // Over the focused barrel or slider the wheel steps it; anywhere else it moves the focus.
        GoGuiComponent* focus = buttonAt(p.position) == m_focus ? m_focus : nullptr;
        MAComponentCycle* barrel = MAComponentCycle::from(focus);
        MAComponentSlider* slider = MAComponentSlider::from(focus);
        for (int n = 0; n < std::abs(p.wheel); ++n) {
            if (barrel != nullptr && !barrel->vertical())
                p.wheel > 0 ? barrel->selectNext() : barrel->selectPrevious();
            else if (slider != nullptr && slider->sliderType() <= 1)
                slider->step(p.wheel > 0 ? 1 : -1);
            else
                navigatePointer(p.wheel > 0 ? -1 : 1);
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
            // OpenMA: the mouse, after the pads (GoGuiPointer.h).
            if (takesPointer()) {
                if (const std::uint32_t command = processPointer(m_pointerFrame);
                    command != engine::kCommandNone) {
                    GoGuiDispatch::update();
                    return command;
                }
            }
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
