// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

// OpenMA's bindings: which key, mouse button or gamepad control presses
// each control of the virtual Xbox controller. They do not choose what a
// control does in the game: that stays the game's own Controller Settings
// (its stick and button schemes, MA 0x00193db0 ControlMap::Setup), which
// read the controller as the original did. Stored in the [Controls] section
// of openma.ini; docs/controls.md lists the defaults. The rebinding rules
// (capture, duplicates, forcing a duplicate) are OpenMM2's controls page's,
// applied to OpenMA's own binding slots. Everything here is OpenMA's: the
// original has no keyboard or mouse path and no remapping.

#include "platform/Input.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ma {
class IniFile;
}

namespace ma::input {

// The controls of the Xbox controller: the eight analog buttons and the
// eight digital ones in the XDK's order, then the stick directions (which
// only keys and mouse buttons bind; a gamepad's sticks are its own).
enum class Control : std::uint8_t {
    A,
    B,
    X,
    Y,
    Black,
    White,
    LeftTrigger,
    RightTrigger,
    DpadUp,
    DpadDown,
    DpadLeft,
    DpadRight,
    Start,
    Back,
    LeftStickClick,
    RightStickClick,
    LeftStickUp,
    LeftStickDown,
    LeftStickLeft,
    LeftStickRight,
    RightStickUp,
    RightStickDown,
    RightStickLeft,
    RightStickRight,
    Count
};
inline constexpr std::size_t kControlCount = static_cast<std::size_t>(Control::Count);
inline constexpr std::size_t kButtonControlCount = static_cast<std::size_t>(Control::LeftStickUp);

constexpr std::size_t index(Control c) {
    return static_cast<std::size_t>(c);
}
constexpr bool isStickDirection(Control c) {
    return index(c) >= kButtonControlCount && c != Control::Count;
}

// The [Controls] key name ("A", "LeftTrigger", "LeftStickUp"), the label
// the controls page shows, and what the control does with the game's
// default schemes (MA 0x00193270 ControlMap::BindThumbsticks and
// 0x00193510 ControlMap::BindButtons, scheme 0).
const char* controlKey(Control c);
const char* controlLabel(Control c);
const char* controlAction(Control c);
std::optional<Control> controlFromKey(std::string_view key);

// One physical input.
struct Source {
    enum class Kind : std::uint8_t { None, Key, MouseButton, MouseWheel, PadButton, PadAxis };
    Kind kind = Kind::None;
    std::int16_t code = 0; // the key, mouse button, gamepad button or axis
    std::int8_t sign = 0;  // the wheel's or the axis's direction: +1 or -1

    static Source key(platform::Key k) { return {Kind::Key, static_cast<std::int16_t>(k), 0}; }
    static Source mouse(platform::MouseButton b) {
        return {Kind::MouseButton, static_cast<std::int16_t>(b), 0};
    }
    static Source wheel(int direction) {
        return {Kind::MouseWheel, 0, static_cast<std::int8_t>(direction < 0 ? -1 : 1)};
    }
    static Source padButton(platform::GamepadButton b) {
        return {Kind::PadButton, static_cast<std::int16_t>(b), 0};
    }
    static Source padAxis(platform::GamepadAxis a, int direction) {
        return {Kind::PadAxis, static_cast<std::int16_t>(a),
                static_cast<std::int8_t>(direction < 0 ? -1 : 1)};
    }

    bool none() const { return kind == Kind::None; }
    // Keys and the mouse bind in the keyboard columns, gamepad controls in
    // the gamepad column.
    bool keyboardOrMouse() const {
        return kind == Kind::Key || kind == Kind::MouseButton || kind == Kind::MouseWheel;
    }
    bool gamepad() const { return kind == Kind::PadButton || kind == Kind::PadAxis; }
    bool operator==(const Source&) const = default;
};

// The stored text of a source ("W", "Left Shift", "Mouse Left", "Wheel Up",
// "Pad South", "Pad Left Trigger", "None"), and back. Key names are SDL's
// scancode names.
std::string sourceText(Source s);
std::optional<Source> parseSource(std::string_view text);
// What the controls page shows: the stored text without the "Pad " prefix,
// and with the face button's label when the pad's kind is known ("A
// (South)", "Cross (South)").
std::string sourceLabel(Source s, const platform::GamepadState* pad = nullptr);

// Two keyboard/mouse sources per control, one gamepad source per button
// control (the stick directions have none: a gamepad's sticks are mapped
// directly).
inline constexpr int kKeyColumns = 2;
using KeyBindings = std::array<std::array<Source, kKeyColumns>, kControlCount>;
using PadBindings = std::array<Source, kControlCount>;

KeyBindings defaultKeyBindings();
PadBindings defaultPadBindings();

// How the mouse aims (docs/controls.md): directly (OpenMA's direct aim,
// MouseAim.h: its motion turns the torso and pitches the view by so many
// degrees) or as the right stick (VirtualPad.h: its speed deflects the
// stick, which the game reads as a rate through its curve and smoothing).
enum class MouseAimMode : std::uint8_t { Direct, Stick };
// Direct aim's up and down: mouse forward looks up, looks down, or pushes
// the stick up so that the game's own Invert Y (the player profile's)
// decides, as for the right stick.
enum class MouseLookY : std::uint8_t { Normal, Inverted, Game };

// The mouse ([Controls] Mouse*).
struct MouseSettings {
    MouseAimMode aim = MouseAimMode::Direct;
    float sensitivity = 1.0f; // 0.1 .. 10, both modes
    float scaleX = 1.0f;      // 0.1 .. 4, both modes: left and right
    float scaleY = 1.0f;      // 0.1 .. 4, both modes: up and down
    // Direct aim.
    MouseLookY lookY = MouseLookY::Normal;
    bool slowDown = false; // the game's aim slow-down over targets (0.3) scales the mouse too
    // The mouse as the right stick.
    float smoothing = 0.05f; // seconds, 0 .. 0.25
    bool invertY = false;    // moving the mouse forward pushes the stick down
    // Relative motion straight from the device (no system acceleration).
    bool rawInput = true;

    bool operator==(const MouseSettings&) const = default;
};

const char* mouseAimModeName(MouseAimMode mode);
const char* mouseLookYName(MouseLookY look);

// Where a gamepad plugs in: the pad (padKey) and its port (0-3, or -1 for
// none). Pads without an entry take the free ports in the order they were
// connected.
struct PadPortAssignment {
    std::string pad;
    int port = -1;
};

// How a connected gamepad is named in the settings: its SDL GUID, which is
// the same for every pad of one model, followed by ".2", ".3" ... for the
// second and further pads of that GUID in connection order.
std::string padKey(const std::vector<platform::GamepadState>& pads, std::size_t index);

struct ControlSettings {
    KeyBindings keys = defaultKeyBindings();
    PadBindings pad = defaultPadBindings();
    int keyboardPort = 0; // 0-3, or -1 for none
    MouseSettings mouse;
    bool vibration = true;
    std::vector<PadPortAssignment> padPorts;

    // [Controls]: missing or unreadable keys keep their defaults. Bindings
    // are stored when they differ from the default (a cleared default as
    // "None"); resetting removes them.
    void load(const IniFile& ini);
    void save(IniFile& ini) const;

    // The explicit port of a pad (`name`: its padKey), if any.
    std::optional<int> assignedPort(std::string_view name) const;
    // Sets (port -1 = none) or clears (nullopt = automatic) a pad's port.
    void assignPort(std::string_view name, std::optional<int> port);

    void resetBindings();
    void resetAll() { *this = ControlSettings{}; }
};

// --- Rebinding (OpenMM2's controls page rules) ------------------------------------------------

// A binding slot: a control's keyboard/mouse column 0 or 1, or its gamepad
// column.
struct BindingSlot {
    Control control = Control::A;
    int column = 0; // 0, 1: keyboard and mouse; kPadColumn: gamepad
    bool operator==(const BindingSlot&) const = default;
};
inline constexpr int kPadColumn = kKeyColumns;

Source slotSource(const ControlSettings& s, BindingSlot slot);
void setSlotSource(ControlSettings& s, BindingSlot slot, Source source);
// Whether a slot can be rebound at all (the stick directions have no
// gamepad column).
bool slotExists(BindingSlot slot);

// The keys app::run keeps for itself (F10 frame counter, F11 window mode,
// F12 screenshot); the controls page refuses them.
bool reservedKey(platform::Key k);

enum class CaptureResult : std::uint8_t {
    Rejected,  // the source cannot serve the slot
    Assigned,  // bound
    Duplicate, // another control uses it: bind with forceAssign()
};

class Rebinder {
public:
    explicit Rebinder(ControlSettings& settings) : m_settings(settings) {}
    // Binds `source` to `slot` unless it is refused (a keyboard or mouse
    // source in the gamepad column or the other way round, a reserved key,
    // a slot that does not exist) or another control already uses it
    // (Duplicate, with that slot in `other`). The same control's other
    // keyboard column giving it up is not a duplicate: the source moves.
    CaptureResult capture(BindingSlot slot, Source source, BindingSlot* other = nullptr);
    // Binds the last captured source to `slot` and unbinds it everywhere
    // else in the same columns.
    void forceAssign(BindingSlot slot);
    Source last() const { return m_last; }

private:
    void assign(BindingSlot slot, Source source);
    ControlSettings& m_settings;
    Source m_last;
};

} // namespace ma::input
