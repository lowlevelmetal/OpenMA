#include "input/Pads.h"

#include "core/StringUtil.h"
#include "platform/Input.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace ma::input {
namespace {

std::filesystem::path envPath(const char* name) {
    const char* v = std::getenv(name);
    return v && *v ? str::toPath(v) : std::filesystem::path{};
}

} // namespace

Pads::Pads() {
    m_layer.pad().setSource(&m_ports);
    m_layer.setAimSource(&m_aims);
    m_layer.setPointerSource(&m_pointerState);
    m_layer.recorder().setFiles(envPath("OPENMA_DEBUG_INPUT_PLAYBACK"), envPath("OPENMA_DEBUG_INPUT_RECORD"));
}

void Pads::loadSettings(const IniFile& ini) {
    m_settings.load(ini);
}

void Pads::saveSettings(IniFile& ini) const {
    m_settings.save(ini);
}

const XInputPort& Pads::port(int p) const {
    static const XInputPort kNone{};
    return p >= 0 && p < kPortCount ? m_ports[static_cast<std::size_t>(p)] : kNone;
}

void Pads::sample(const platform::Input& in, double dt, InputFocus focus) {
    KeyboardMouseSample s;
    if (focus.active)
        s = sampleKeyboardMouse(in);
    sample(s, in.gamepads(), dt, focus);
}

void Pads::sample(const KeyboardMouseSample& keyboardMouse,
                  const std::vector<platform::GamepadState>& gamepads, double dt, InputFocus focus) {
    const double seconds = dt > 0.0 ? dt : 0.0;
    m_time += seconds;
    if (m_layer.recorder().playbackActive()) {
        // OpenMA: a recording playing back (OPENMA_DEBUG_INPUT_PLAYBACK)
        // replaces port 0's channels only in Input::Update(1) once the first
        // FrameClock::Now has started it, and holds only the channels that
        // change. The game also polls the pads before that (MA 0x00012ba0
        // App::Init's Input::Update(1)) and in its Input::Update(0) calls
        // (MA 0x000143d0 App::TryDirectMissionLaunch, 0x000ddca0
        // LoadLog::ShowEntityInitErrors), where the console read a
        // controller nobody held; a live value latched there would stay for
        // the whole playback. So until the recording ends no device drives a
        // port, whatever the focus and [Controls] say: port 0 is an
        // untouched controller and the others are empty. No gamepad feeds a
        // port, so none gets the game's rumble either (planRumble). The
        // window of samples (below) starts empty once the devices are live
        // again.
        m_ports = PortStates{};
        m_ports[0].connected = true;
        m_gamepadPorts.assign(gamepads.size(), -1);
        m_mouse.reset();
        m_windowPolls = m_layer.pad().polls();
        m_windowSeconds = 0.0;
        m_windowMotion = {};
        m_windowCounts = {};
        m_windowMouse.reset();
        m_held = {};
        m_aims = {};
        m_pointerState = {};
        m_pointerHeld = 0;
        m_keyStartHeld = false;
        m_keyStartAsB = false;
        return;
    }
    // A game frame read the last reports (or none has for too long, or none
    // runs while OpenMA's pause holds): a new window starts from the stick
    // that frame saw.
    if (const std::uint64_t polls = m_layer.pad().polls();
        polls != m_windowPolls || m_windowSeconds >= kMaxWindowSeconds || !focus.gameRuns) {
        m_windowPolls = polls;
        m_mouse = m_windowMouse;
        m_windowSeconds = 0.0;
        m_windowMotion = {};
        m_windowCounts = {};
        m_held = {};
        m_pointerState.pressed = 0;
        m_pointerState.released = 0;
        m_pointerState.wheel = 0.0f;
    }
    m_windowSeconds += seconds;
    PortStates ports{};
    m_aims = {};
    const int kb = m_settings.keyboardPort;
    // OpenMA: the mouse is the game's only while it is captured
    // (PointerLock), less the buttons the lock keeps from it.
    const std::uint32_t gameButtons =
        m_pointer.filterButtons(focus.active && focus.mouse ? keyboardMouse.mouseButtons : 0u);
    const bool mouseGame = focus.active && focus.mouse && m_pointer.captured();
    if (kb >= 0 && kb < kPortCount) {
        KeyboardMouseSample s = keyboardMouse;
        if (!focus.active || !focus.keyboard)
            s.keys.reset();
        if (mouseGame) {
            s.mouseButtons = gameButtons;
        } else {
            s.mouseButtons = 0;
            s.mouseDelta = {};
            s.mouseCounts = {};
            s.wheel = 0.0f;
        }
        const bool mouseLook = mouseGame && focus.mouseLook;
        const bool stickLook = mouseLook && m_settings.mouse.aim == MouseAimMode::Stick;
        const bool directLook = mouseLook && m_settings.mouse.aim == MouseAimMode::Direct;
        if (stickLook && std::isfinite(s.mouseDelta.x) && std::isfinite(s.mouseDelta.y)) {
            m_windowMotion.x += s.mouseDelta.x;
            m_windowMotion.y += s.mouseDelta.y;
        }
        if (directLook && std::isfinite(s.mouseCounts.x) && std::isfinite(s.mouseCounts.y)) {
            m_windowCounts.x += s.mouseCounts.x;
            m_windowCounts.y += s.mouseCounts.y;
        }
        s.mouseDelta = m_windowMotion;
        m_windowMouse = m_mouse;
        XInputPort& p = ports[static_cast<std::size_t>(kb)];
        p.connected = true;
        p.gamepad = keyboardMouseReport(s, m_settings.keys, m_windowMouse, m_windowSeconds, m_settings.mouse,
                                        stickLook);
        if (directLook)
            m_aims[static_cast<std::size_t>(kb)] = aimDeltaFor(m_windowCounts, m_settings.mouse);
        // OpenMA: in the menus the keyboard's Start is B (Escape backs out of
        // a menu instead of accepting its highlight), decided as its keys go
        // down and kept until they are all up. Over the HUD it stays Start
        // (it pauses, and answers the HUD's messages as Start does).
        const bool start = (p.gamepad.buttons & xbutton::kStart) != 0;
        if (start && !m_keyStartHeld)
            m_keyStartAsB = m_pointer.menu();
        m_keyStartHeld = start;
        if (start && m_keyStartAsB) {
            p.gamepad.buttons = static_cast<std::uint16_t>(p.gamepad.buttons & ~xbutton::kStart);
            p.gamepad.at(AnalogButton::B) = 255;
        }
    } else {
        m_mouse.reset();
        m_windowMouse.reset();
        m_windowMotion = {};
        m_windowCounts = {};
        m_keyStartHeld = false;
    }
    // OpenMA: the pointer for the menus, free while the game does not have
    // the mouse; its presses and releases add up until a game frame reads
    // them, as the buttons do.
    {
        const bool free = !m_pointer.captured();
        const std::uint32_t held = free && focus.active && focus.mouse ? keyboardMouse.mouseButtons : 0u;
        PointerState& ps = m_pointerState;
        ps.free = free;
        ps.inside = focus.active && keyboardMouse.inside;
        ps.position = keyboardMouse.position;
        ps.area = m_pointerArea;
        ps.pressed |= held & ~m_pointerHeld;
        ps.released |= m_pointerHeld & ~held;
        ps.buttons = held;
        if (free && focus.active && focus.mouse && std::isfinite(keyboardMouse.wheel))
            ps.wheel += keyboardMouse.wheel;
        m_pointerHeld = held;
    }
    m_gamepadPorts = assignPadPorts(gamepads, m_settings);
    for (std::size_t i = 0; i < gamepads.size(); ++i) {
        const int port = m_gamepadPorts[i];
        if (port < 0)
            continue;
        XInputPort& p = ports[static_cast<std::size_t>(port)];
        const XInputGamepad report = gamepadReport(gamepads[i], m_settings.pad);
        if (!p.connected)
            p.gamepad = report;
        else
            mergeReport(p.gamepad, report);
        p.connected = true;
    }
    // What was held at any sample of the window stays pressed for the game
    // frame that reads it.
    for (std::size_t i = 0; i < ports.size(); ++i) {
        XInputGamepad& now = ports[i].gamepad;
        XInputGamepad& held = m_held[i].gamepad;
        if (!ports[i].connected) {
            held = {};
            continue;
        }
        held.buttons |= now.buttons;
        now.buttons = held.buttons;
        for (std::size_t b = 0; b < kAnalogButtonCount; ++b) {
            held.analog[b] = std::max(held.analog[b], now.analog[b]);
            now.analog[b] = held.analog[b];
        }
    }
    m_ports = ports;
}

std::vector<RumbleRequest> Pads::planRumble(const std::vector<platform::GamepadState>& gamepads,
                                            bool active) {
    std::vector<RumbleRequest> out;
    std::erase_if(m_sent, [&gamepads](const SentRumble& s) {
        return std::ranges::none_of(gamepads,
                                    [&s](const platform::GamepadState& g) { return g.id == s.padId; });
    });
    for (std::size_t i = 0; i < gamepads.size(); ++i) {
        if (!gamepads[i].hasRumble)
            continue;
        const int port = i < m_gamepadPorts.size() ? m_gamepadPorts[i] : -1;
        XboxPad::Motors want;
        if (active && m_settings.vibration && port >= 0)
            want = m_layer.pad().motors(port);
        auto it =
            std::ranges::find_if(m_sent, [&](const SentRumble& s) { return s.padId == gamepads[i].id; });
        if (it == m_sent.end()) {
            m_sent.push_back({gamepads[i].id, {}, m_time});
            it = std::prev(m_sent.end());
        }
        const bool running = want.left != 0 || want.right != 0;
        if (want == it->motors && !(running && m_time - it->sentAt >= kRumbleRefreshSeconds))
            continue;
        // The Xbox controller's left motor is the heavy, low-frequency one,
        // like SDL's "low frequency" motor.
        out.push_back({i, static_cast<float>(want.left) / 65535.0f, static_cast<float>(want.right) / 65535.0f,
                       running ? kRumbleRequestMs : 0});
        it->motors = want;
        it->sentAt = m_time;
    }
    return out;
}

void Pads::applyRumble(platform::Input& in, bool active) {
    for (const RumbleRequest& r : planRumble(in.gamepads(), active))
        in.rumbleGamepad(r.pad, r.low, r.high, r.durationMs);
}

} // namespace ma::input
