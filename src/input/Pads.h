#pragma once

// The input module's front: OpenMA's four virtual Xbox controllers, fed
// every frame from the keyboard, the mouse and the SDL gamepads through
// the [Controls] bindings, and the original's input layer reading them
// (InputLayer.h). app::Context holds one; the app samples the devices and
// sends the rumble each frame, and the ported game calls the input layer
// where the original called Input::Update, the channel readers and Rumble.
//
// Development aids: OPENMA_DEBUG_INPUT_PLAYBACK=<file> plays back an input
// recording (the original's /Si switch), OPENMA_DEBUG_INPUT_RECORD=<file>
// records one (/So); see Recorder.h. While a recording plays back, from the
// start of the run to its end, no device drives the controllers: port 0
// reports an untouched controller and the others nothing (sample).

#include "input/Bindings.h"
#include "input/InputLayer.h"
#include "input/MouseAim.h"
#include "input/PointerLock.h"
#include "input/VirtualPad.h"
#include "input/XInputState.h"

#include <cstdint>
#include <span>
#include <vector>

namespace ma {
class IniFile;
}

namespace ma::platform {
class Input;
}

namespace ma::input {

// Which devices may drive the controllers this frame.
struct InputFocus {
    bool active = true;    // the window has the input focus (else no keys, mouse or rumble)
    bool keyboard = true;  // the keyboard is not typing into OpenMA's own interface
    bool mouse = true;     // the mouse is not over OpenMA's own interface
    bool mouseLook = true; // mouse movement may aim (it does so only while the game has captured the
                           // mouse besides: PointerLock)
    bool gameRuns = true;  // game frames run (not OpenMA's pause): what is pressed while they do not
                           // (the settings page's gamepad navigation) is not kept for the next one
};

// One rumble request for an SDL gamepad: what Pads::applyRumble sends.
struct RumbleRequest {
    std::size_t pad = 0; // index into platform::Input::gamepads()
    float low = 0.0f;    // the Xbox controller's left (heavy) motor, 0..1
    float high = 0.0f;   // its right (light) motor
    std::uint32_t durationMs = 0;
    bool operator==(const RumbleRequest&) const = default;
};

class Pads {
public:
    Pads();
    Pads(const Pads&) = delete;
    Pads& operator=(const Pads&) = delete;

    // [Controls] in openma.ini.
    void loadSettings(const IniFile& ini);
    void saveSettings(IniFile& ini) const;
    ControlSettings& settings() { return m_settings; }
    const ControlSettings& settings() const { return m_settings; }

    // Builds the four ports' reports from the devices (`dt`: this frame's
    // seconds, for the mouse). Once per frame, after the events.
    //
    // Frame rate (docs/framerate.md): the game reads the ports once per game
    // frame, and several frames may be drawn (and sampled) between two game
    // frames. So the reports cover everything since the last game frame read
    // them (XboxPad::polls() tells): the mouse moves the stick by its speed
    // over that whole time (all its motion over all the time, smoothed over
    // it), and a button or key held at any sample since stays pressed until a
    // game frame has seen it. With one sample per game frame (the original's
    // 30 Hz) this is the frame's own input, as before.
    //
    // While a recording plays back (InputRecorder::playbackActive) the
    // devices are ignored: port 0 is connected with nothing pressed, the
    // others are empty and no gamepad feeds a port.
    //
    // OpenMA (docs/controls.md): the mouse aims and its buttons and wheel
    // press the controller's controls only while the game has captured it
    // (pointerLock()), less the buttons the lock keeps from the game. Its
    // aim is direct (the motion since the last game frame as the angles of
    // aim(), MouseAim.h) or the right stick ([Controls] MouseAim). While the
    // mouse is free the menus read it as the input layer's pointer(). While
    // a menu has the screen (PointerLock::menu: the front end's or the
    // pause's, not the HUD) the keys bound to Start press B instead, so
    // Escape leaves a menu as on a PC (over the HUD it pauses the game and
    // answers its messages as Start does); a key keeps the meaning it had
    // when it went down until it is released.
    void sample(const platform::Input& in, double dt, InputFocus focus = {});
    // The same from a keyboard and mouse sample and a list of gamepads (for
    // tests and tools).
    void sample(const KeyboardMouseSample& keyboardMouse, const std::vector<platform::GamepadState>& gamepads,
                double dt, InputFocus focus = {});

    // Sends each SDL gamepad the motor speeds of the port it feeds
    // (planRumble), or stops it when vibration is off or the window is
    // inactive.
    void applyRumble(platform::Input& in, bool active = true);
    // What applyRumble would send now: a request per pad whose motors
    // change, and again every second while they run (each request lasts
    // two seconds, so a stalled frame stops the motors instead of leaving
    // them on). Remembers what it planned.
    std::vector<RumbleRequest> planRumble(const std::vector<platform::GamepadState>& gamepads, bool active);

    // The virtual controllers as the last sample left them.
    const PortStates& ports() const { return m_ports; }
    // OpenMA: what each port's mouse asks of the aim, as the last sample left
    // it (the motion since the last game frame; MouseAim.h), until an
    // Input::Update takes it (InputLayer::setAimSource).
    const AimStates& aims() const { return m_aims; }
    // OpenMA: when the game has the mouse (app::GameScreen updates it).
    PointerLock& pointerLock() { return m_pointer; }
    const PointerLock& pointerLock() const { return m_pointer; }
    // OpenMA: the window's drawable size in pixels, for PointerState::area.
    void setPointerArea(Vec2 pixels) { m_pointerArea = pixels; }
    // The pointer as the last sample left it (InputLayer::pointer latches it
    // and takes its presses, releases and wheel).
    const PointerState& pointer() const { return m_pointerState; }
    const XInputPort& port(int p) const;
    // The port each of the last sample's gamepads feeds (in the order of
    // platform::Input::gamepads()), -1 for none.
    const std::vector<int>& gamepadPorts() const { return m_gamepadPorts; }

    InputLayer& layer() { return m_layer; }
    const InputLayer& layer() const { return m_layer; }

    static constexpr std::uint32_t kRumbleRequestMs = 2000;
    static constexpr double kRumbleRefreshSeconds = 1.0;
    // The longest the input waits for a game frame to read it (loading, a
    // recording playing back) before its window starts again.
    static constexpr double kMaxWindowSeconds = 0.25;

private:
    struct SentRumble {
        std::uint32_t padId = 0;
        XboxPad::Motors motors;
        double sentAt = 0.0;
    };

    ControlSettings m_settings;
    PortStates m_ports{};
    std::vector<int> m_gamepadPorts;
    MouseStick m_mouse; // the stick as the last game frame read it
    InputLayer m_layer;
    // The window of samples since a game frame last read the ports (see
    // sample()): the pad driver's polls at its start, its time, the mouse's
    // motion, the stick it gives so far, the buttons held in it.
    std::uint64_t m_windowPolls = 0;
    double m_windowSeconds = 0.0;
    Vec2 m_windowMotion;
    Vec2 m_windowCounts; // OpenMA: direct aim's counts
    MouseStick m_windowMouse;
    PortStates m_held{};
    AimStates m_aims{};
    PointerLock m_pointer;
    PointerState m_pointerState;
    Vec2 m_pointerArea;
    std::uint32_t m_pointerHeld = 0;
    // The keyboard's Start as B in the menus, latched while its keys are held.
    bool m_keyStartHeld = false;
    bool m_keyStartAsB = false;
    std::vector<SentRumble> m_sent;
    double m_time = 0.0;
};

} // namespace ma::input
