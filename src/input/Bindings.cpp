// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "input/Bindings.h"

#include "core/Ini.h"
#include "core/Log.h"
#include "core/StringUtil.h"
#include "input/XInputState.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace ma::input {
namespace {

using platform::GamepadAxis;
using platform::GamepadButton;
using platform::Key;
using platform::MouseButton;

constexpr const char* kSection = "Controls";

struct ControlInfo {
    const char* key;
    const char* label;
    const char* action;
};

// What each control does with the game's default schemes ("A Default"
// buttons, "Default" sticks: MA 0x00193270 ControlMap::BindThumbsticks,
// 0x00193510 ControlMap::BindButtons; the menus read the channels directly).
constexpr std::array<ControlInfo, kControlCount> kControls = {{
    {"A", "A", "Fire (with the right trigger); menu: accept"},
    {"B", "B", "Select missile weapons; menu: back"},
    {"X", "X", "Select energy weapons"},
    {"Y", "Y", "Select ballistic weapons"},
    {"Black", "Black", "Black button (multiplayer only)"},
    {"White", "White", "White button"},
    {"LeftTrigger", "Left trigger", "Cycle weapon group"},
    {"RightTrigger", "Right trigger", "Fire"},
    {"DpadUp", "D-pad up", "Menu: up"},
    {"DpadDown", "D-pad down", "Menu: down"},
    {"DpadLeft", "D-pad left", "Menu: left"},
    {"DpadRight", "D-pad right", "Menu: right"},
    {"Start", "Start", "Pause; menu: accept"},
    {"Back", "Back", "Menu: back"},
    {"LeftStickClick", "Left stick click", "Jump jets"},
    {"RightStickClick", "Right stick click", "Special / defensive weapon"},
    {"LeftStickUp", "Left stick up", "Walk forward; menu: up"},
    {"LeftStickDown", "Left stick down", "Walk backward; menu: down"},
    {"LeftStickLeft", "Left stick left", "Walk left; menu: left"},
    {"LeftStickRight", "Left stick right", "Walk right; menu: right"},
    {"RightStickUp", "Right stick up", "Aim up or down (the game's Invert Y decides)"},
    {"RightStickDown", "Right stick down", "Aim the other way"},
    {"RightStickLeft", "Right stick left", "Twist torso left"},
    {"RightStickRight", "Right stick right", "Twist torso right"},
}};

// The gamepad buttons by SDL_GamepadButton, as stored after "Pad ".
constexpr std::array<const char*, static_cast<std::size_t>(GamepadButton::Count)> kPadButtonNames = {
    "South",          "East",          "West",        "North",         "Back",           "Guide",
    "Start",          "Left Stick",    "Right Stick", "Left Shoulder", "Right Shoulder", "Dpad Up",
    "Dpad Down",      "Dpad Left",     "Dpad Right",  "Misc 1",        "Right Paddle 1", "Left Paddle 1",
    "Right Paddle 2", "Left Paddle 2", "Touchpad",    "Misc 2",        "Misc 3",         "Misc 4",
    "Misc 5",         "Misc 6",
};

struct AxisName {
    GamepadAxis axis;
    int sign;
    const char* name;
};
// SDL's stick Y grows downward.
constexpr std::array<AxisName, 10> kPadAxisNames = {{
    {GamepadAxis::LeftTrigger, 1, "Left Trigger"},
    {GamepadAxis::RightTrigger, 1, "Right Trigger"},
    {GamepadAxis::LeftX, -1, "Left Stick Left"},
    {GamepadAxis::LeftX, 1, "Left Stick Right"},
    {GamepadAxis::LeftY, -1, "Left Stick Up"},
    {GamepadAxis::LeftY, 1, "Left Stick Down"},
    {GamepadAxis::RightX, -1, "Right Stick Left"},
    {GamepadAxis::RightX, 1, "Right Stick Right"},
    {GamepadAxis::RightY, -1, "Right Stick Up"},
    {GamepadAxis::RightY, 1, "Right Stick Down"},
}};

struct MouseName {
    MouseButton button;
    const char* name;
};
constexpr std::array<MouseName, 5> kMouseNames = {{
    {MouseButton::Left, "Left"},
    {MouseButton::Middle, "Middle"},
    {MouseButton::Right, "Right"},
    {MouseButton::X1, "X1"},
    {MouseButton::X2, "X2"},
}};

constexpr const char* kNone = "None";

const char* faceLabel(platform::GamepadButtonLabel l) {
    using L = platform::GamepadButtonLabel;
    switch (l) {
    case L::A:
        return "A";
    case L::B:
        return "B";
    case L::X:
        return "X";
    case L::Y:
        return "Y";
    case L::Cross:
        return "Cross";
    case L::Circle:
        return "Circle";
    case L::Square:
        return "Square";
    case L::Triangle:
        return "Triangle";
    default:
        return nullptr;
    }
}

std::string iniKey(int column, Control c) {
    return std::format("{}.{}", column == 0 ? "Key" : (column == 1 ? "Key2" : "Pad"), controlKey(c));
}

bool sourceFitsColumn(Source s, int column) {
    return column == kPadColumn ? s.gamepad() : s.keyboardOrMouse();
}

} // namespace

const char* controlKey(Control c) {
    return index(c) < kControlCount ? kControls[index(c)].key : "";
}
const char* controlLabel(Control c) {
    return index(c) < kControlCount ? kControls[index(c)].label : "";
}
const char* controlAction(Control c) {
    return index(c) < kControlCount ? kControls[index(c)].action : "";
}

const char* mouseAimModeName(MouseAimMode mode) {
    return mode == MouseAimMode::Stick ? "Stick" : "Direct";
}

const char* mouseLookYName(MouseLookY look) {
    switch (look) {
    case MouseLookY::Inverted:
        return "Inverted";
    case MouseLookY::Game:
        return "Game";
    case MouseLookY::Normal:
        break;
    }
    return "Normal";
}

std::optional<Control> controlFromKey(std::string_view key) {
    for (std::size_t i = 0; i < kControlCount; ++i)
        if (str::iequals(key, kControls[i].key))
            return static_cast<Control>(i);
    return std::nullopt;
}

std::string sourceText(Source s) {
    switch (s.kind) {
    case Source::Kind::Key: {
        std::string name = platform::keyName(static_cast<Key>(s.code));
        return name.empty() ? std::string(kNone) : name;
    }
    case Source::Kind::MouseButton:
        for (const auto& m : kMouseNames)
            if (static_cast<int>(m.button) == s.code)
                return std::format("Mouse {}", m.name);
        break;
    case Source::Kind::MouseWheel:
        return s.sign < 0 ? "Wheel Down" : "Wheel Up";
    case Source::Kind::PadButton:
        if (s.code >= 0 && static_cast<std::size_t>(s.code) < kPadButtonNames.size())
            return std::format("Pad {}", kPadButtonNames[static_cast<std::size_t>(s.code)]);
        break;
    case Source::Kind::PadAxis:
        for (const auto& a : kPadAxisNames)
            if (static_cast<int>(a.axis) == s.code && a.sign == s.sign)
                return std::format("Pad {}", a.name);
        break;
    case Source::Kind::None:
        break;
    }
    return kNone;
}

std::optional<Source> parseSource(std::string_view text) {
    text = str::trim(text);
    if (text.empty())
        return std::nullopt;
    if (str::iequals(text, kNone))
        return Source{};
    if (str::iequals(text, "Wheel Up"))
        return Source::wheel(1);
    if (str::iequals(text, "Wheel Down"))
        return Source::wheel(-1);
    if (str::istartsWith(text, "Mouse ")) {
        const std::string_view rest = text.substr(6);
        for (const auto& m : kMouseNames)
            if (str::iequals(rest, m.name))
                return Source::mouse(m.button);
        return std::nullopt;
    }
    if (str::istartsWith(text, "Pad ")) {
        const std::string_view rest = text.substr(4);
        for (std::size_t i = 0; i < kPadButtonNames.size(); ++i)
            if (str::iequals(rest, kPadButtonNames[i]))
                return Source::padButton(static_cast<GamepadButton>(i));
        for (const auto& a : kPadAxisNames)
            if (str::iequals(rest, a.name))
                return Source::padAxis(a.axis, a.sign);
        return std::nullopt;
    }
    const Key k = platform::keyFromName(text);
    if (k == Key::Unknown)
        return std::nullopt;
    return Source::key(k);
}

std::string sourceLabel(Source s, const platform::GamepadState* pad) {
    if (s.none())
        return "-";
    if (s.kind == Source::Kind::PadButton && pad && s.code >= 0 && s.code < 4) {
        if (const char* face = faceLabel(pad->faceLabels[static_cast<std::size_t>(s.code)]))
            return std::format("{} ({})", face, kPadButtonNames[static_cast<std::size_t>(s.code)]);
    }
    std::string text = sourceText(s);
    if (s.gamepad() && text.starts_with("Pad "))
        text.erase(0, 4);
    return text;
}

KeyBindings defaultKeyBindings() {
    // docs/controls.md explains the layout.
    KeyBindings b{};
    auto set = [&b](Control c, Source first, Source second = {}) { b[index(c)] = {first, second}; };
    set(Control::A, Source::key(Key::Return), Source::key(Key::F));
    set(Control::B, Source::key(Key::Num3), Source::key(Key::Backspace));
    set(Control::X, Source::key(Key::Num1));
    set(Control::Y, Source::key(Key::Num2));
    set(Control::Black, Source::key(Key::C));
    set(Control::White, Source::key(Key::Z));
    set(Control::LeftTrigger, Source::key(Key::Q), Source::wheel(-1));
    set(Control::RightTrigger, Source::mouse(MouseButton::Left), Source::key(Key::LCtrl));
    set(Control::DpadUp, Source::key(Key::Up));
    set(Control::DpadDown, Source::key(Key::Down));
    set(Control::DpadLeft, Source::key(Key::Left));
    set(Control::DpadRight, Source::key(Key::Right));
    set(Control::Start, Source::key(Key::Escape));
    set(Control::Back, Source::key(Key::Tab));
    set(Control::LeftStickClick, Source::key(Key::Space));
    set(Control::RightStickClick, Source::mouse(MouseButton::Right), Source::key(Key::LShift));
    set(Control::LeftStickUp, Source::key(Key::W));
    set(Control::LeftStickDown, Source::key(Key::S));
    set(Control::LeftStickLeft, Source::key(Key::A));
    set(Control::LeftStickRight, Source::key(Key::D));
    set(Control::RightStickUp, Source::key(Key::I));
    set(Control::RightStickDown, Source::key(Key::K));
    set(Control::RightStickLeft, Source::key(Key::J));
    set(Control::RightStickRight, Source::key(Key::L));
    return b;
}

PadBindings defaultPadBindings() {
    // The Xbox layout on SDL's: the face buttons by position, the triggers,
    // Back and Start, the stick clicks and the D-pad. White and Black have
    // no modern counterpart; the shoulder buttons stand in for them.
    PadBindings b{};
    auto set = [&b](Control c, Source s) { b[index(c)] = s; };
    set(Control::A, Source::padButton(GamepadButton::South));
    set(Control::B, Source::padButton(GamepadButton::East));
    set(Control::X, Source::padButton(GamepadButton::West));
    set(Control::Y, Source::padButton(GamepadButton::North));
    set(Control::Black, Source::padButton(GamepadButton::RightShoulder));
    set(Control::White, Source::padButton(GamepadButton::LeftShoulder));
    set(Control::LeftTrigger, Source::padAxis(GamepadAxis::LeftTrigger, 1));
    set(Control::RightTrigger, Source::padAxis(GamepadAxis::RightTrigger, 1));
    set(Control::DpadUp, Source::padButton(GamepadButton::DpadUp));
    set(Control::DpadDown, Source::padButton(GamepadButton::DpadDown));
    set(Control::DpadLeft, Source::padButton(GamepadButton::DpadLeft));
    set(Control::DpadRight, Source::padButton(GamepadButton::DpadRight));
    set(Control::Start, Source::padButton(GamepadButton::Start));
    set(Control::Back, Source::padButton(GamepadButton::Back));
    set(Control::LeftStickClick, Source::padButton(GamepadButton::LeftStick));
    set(Control::RightStickClick, Source::padButton(GamepadButton::RightStick));
    return b;
}

bool slotExists(BindingSlot slot) {
    if (index(slot.control) >= kControlCount || slot.column < 0 || slot.column > kPadColumn)
        return false;
    return slot.column != kPadColumn || !isStickDirection(slot.control);
}

Source slotSource(const ControlSettings& s, BindingSlot slot) {
    if (!slotExists(slot))
        return {};
    if (slot.column == kPadColumn)
        return s.pad[index(slot.control)];
    return s.keys[index(slot.control)][static_cast<std::size_t>(slot.column)];
}

void setSlotSource(ControlSettings& s, BindingSlot slot, Source source) {
    if (!slotExists(slot))
        return;
    if (slot.column == kPadColumn)
        s.pad[index(slot.control)] = source;
    else
        s.keys[index(slot.control)][static_cast<std::size_t>(slot.column)] = source;
}

bool reservedKey(platform::Key k) {
    return k == Key::F10 || k == Key::F11 || k == Key::F12;
}

// --- [Controls] ---------------------------------------------------------------------------------

void ControlSettings::load(const IniFile& ini) {
    *this = ControlSettings{};
    for (std::size_t i = 0; i < kControlCount; ++i) {
        const auto c = static_cast<Control>(i);
        for (int column = 0; column <= kPadColumn; ++column) {
            const BindingSlot slot{c, column};
            if (!slotExists(slot))
                continue;
            const std::string name = iniKey(column, c);
            const auto text = ini.get(kSection, name);
            if (!text)
                continue;
            const auto source = parseSource(*text);
            if (!source || (!source->none() && !sourceFitsColumn(*source, column)) ||
                (source->kind == Source::Kind::Key && reservedKey(static_cast<Key>(source->code)))) {
                log::warn("input: [Controls] {} = {} is not a usable binding; using the default", name,
                          *text);
                continue;
            }
            setSlotSource(*this, slot, *source);
        }
    }
    // 1-4, or 0 for none; anything else keeps the default.
    const long long port = ini.getInt(kSection, "KeyboardPort", keyboardPort + 1);
    if (port >= 0 && port <= kPortCount)
        keyboardPort = static_cast<int>(port) - 1;
    else
        log::warn("input: [Controls] KeyboardPort = {} is not a port (0 = none, 1-4); using port {}", port,
                  keyboardPort + 1);
    // A NaN ("nan" parses as a number) would pass the clamp and stop the
    // mouse stick for good, so it keeps the default.
    auto ranged = [&ini](const char* key, float fallback, float lo, float hi) {
        const double v = ini.getDouble(kSection, key, fallback);
        return std::isnan(v) ? fallback : std::clamp(static_cast<float>(v), lo, hi);
    };
    if (const auto text = ini.get(kSection, "MouseAim")) {
        if (str::iequals(*text, mouseAimModeName(MouseAimMode::Direct)))
            mouse.aim = MouseAimMode::Direct;
        else if (str::iequals(*text, mouseAimModeName(MouseAimMode::Stick)))
            mouse.aim = MouseAimMode::Stick;
        else
            log::warn("input: [Controls] MouseAim = {} is not Direct or Stick; using {}", *text,
                      mouseAimModeName(mouse.aim));
    }
    mouse.sensitivity = ranged("MouseSensitivity", mouse.sensitivity, 0.1f, 10.0f);
    mouse.scaleX = ranged("MouseScaleX", mouse.scaleX, 0.1f, 4.0f);
    mouse.scaleY = ranged("MouseScaleY", mouse.scaleY, 0.1f, 4.0f);
    if (const auto text = ini.get(kSection, "MouseLookY")) {
        bool known = false;
        for (const MouseLookY y : {MouseLookY::Normal, MouseLookY::Inverted, MouseLookY::Game}) {
            if (str::iequals(*text, mouseLookYName(y))) {
                mouse.lookY = y;
                known = true;
            }
        }
        if (!known)
            log::warn("input: [Controls] MouseLookY = {} is not Normal, Inverted or Game; using {}", *text,
                      mouseLookYName(mouse.lookY));
    }
    mouse.slowDown = ini.getBool(kSection, "MouseAimSlowdown", mouse.slowDown);
    mouse.smoothing = ranged("MouseSmoothing", mouse.smoothing, 0.0f, 0.25f);
    mouse.invertY = ini.getBool(kSection, "MouseInvertY", mouse.invertY);
    mouse.rawInput = ini.getBool(kSection, "MouseRawInput", mouse.rawInput);
    vibration = ini.getBool(kSection, "Vibration", vibration);
    for (const std::string& key : ini.keys(kSection)) {
        if (!str::istartsWith(key, "PadPort."))
            continue;
        const std::string name = key.substr(8);
        const long long p = ini.getInt(kSection, key, -1);
        if (name.empty() || p < 0 || p > kPortCount) {
            log::warn("input: [Controls] {} is not a port (0 = none, 1-4); ignored", key);
            continue;
        }
        assignPort(name, static_cast<int>(p) - 1);
    }
}

void ControlSettings::save(IniFile& ini) const {
    const KeyBindings keyDefaults = defaultKeyBindings();
    const PadBindings padDefaults = defaultPadBindings();
    for (std::size_t i = 0; i < kControlCount; ++i) {
        const auto c = static_cast<Control>(i);
        for (int column = 0; column <= kPadColumn; ++column) {
            const BindingSlot slot{c, column};
            if (!slotExists(slot))
                continue;
            const Source now = slotSource(*this, slot);
            const Source def =
                column == kPadColumn ? padDefaults[i] : keyDefaults[i][static_cast<std::size_t>(column)];
            const std::string name = iniKey(column, c);
            if (now == def)
                ini.remove(kSection, name);
            else
                ini.set(kSection, name, sourceText(now));
        }
    }
    ini.setInt(kSection, "KeyboardPort", keyboardPort + 1);
    ini.set(kSection, "MouseAim", mouseAimModeName(mouse.aim));
    ini.setDouble(kSection, "MouseSensitivity", mouse.sensitivity);
    ini.setDouble(kSection, "MouseScaleX", mouse.scaleX);
    ini.setDouble(kSection, "MouseScaleY", mouse.scaleY);
    ini.set(kSection, "MouseLookY", mouseLookYName(mouse.lookY));
    ini.setBool(kSection, "MouseAimSlowdown", mouse.slowDown);
    ini.setDouble(kSection, "MouseSmoothing", mouse.smoothing);
    ini.setBool(kSection, "MouseInvertY", mouse.invertY);
    ini.setBool(kSection, "MouseRawInput", mouse.rawInput);
    ini.setBool(kSection, "Vibration", vibration);
    for (const std::string& key : ini.keys(kSection))
        if (str::istartsWith(key, "PadPort."))
            ini.remove(kSection, key);
    for (const PadPortAssignment& a : padPorts)
        ini.setInt(kSection, "PadPort." + a.pad, a.port + 1);
}

std::string padKey(const std::vector<platform::GamepadState>& pads, std::size_t index) {
    if (index >= pads.size())
        return {};
    std::size_t same = 0;
    for (std::size_t i = 0; i < index; ++i)
        if (str::iequals(pads[i].guid, pads[index].guid))
            ++same;
    return same == 0 ? pads[index].guid : std::format("{}.{}", pads[index].guid, same + 1);
}

std::optional<int> ControlSettings::assignedPort(std::string_view name) const {
    for (const PadPortAssignment& a : padPorts)
        if (str::iequals(a.pad, name))
            return a.port;
    return std::nullopt;
}

void ControlSettings::assignPort(std::string_view name, std::optional<int> port) {
    std::erase_if(padPorts, [name](const PadPortAssignment& a) { return str::iequals(a.pad, name); });
    if (port)
        padPorts.push_back({std::string(name), *port >= 0 && *port < kPortCount ? *port : -1});
}

void ControlSettings::resetBindings() {
    keys = defaultKeyBindings();
    pad = defaultPadBindings();
}

// --- Rebinding ----------------------------------------------------------------------------------

CaptureResult Rebinder::capture(BindingSlot slot, Source source, BindingSlot* other) {
    // OpenMM2's controls::Rebinder::capture: the control must suit the slot,
    // and one that another slot already uses is a duplicate the player
    // confirms (forceAssign).
    m_last = source;
    if (!slotExists(slot) || source.none() || !sourceFitsColumn(source, slot.column))
        return CaptureResult::Rejected;
    if (source.kind == Source::Kind::Key && reservedKey(static_cast<Key>(source.code)))
        return CaptureResult::Rejected;
    const bool padColumn = slot.column == kPadColumn;
    for (std::size_t i = 0; i < kControlCount; ++i) {
        const auto c = static_cast<Control>(i);
        if (c == slot.control)
            continue; // the control's own other column gives it up
        for (int column = padColumn ? kPadColumn : 0; column <= (padColumn ? kPadColumn : kKeyColumns - 1);
             ++column) {
            const BindingSlot s{c, column};
            if (slotExists(s) && slotSource(m_settings, s) == source) {
                if (other)
                    *other = s;
                return CaptureResult::Duplicate;
            }
        }
    }
    assign(slot, source);
    return CaptureResult::Assigned;
}

void Rebinder::forceAssign(BindingSlot slot) {
    // The same refusals as capture(): it records a refused source as the
    // last one too, and forcing it must not bind it.
    if (!slotExists(slot) || m_last.none() || !sourceFitsColumn(m_last, slot.column))
        return;
    if (m_last.kind == Source::Kind::Key && reservedKey(static_cast<Key>(m_last.code)))
        return;
    assign(slot, m_last);
}

void Rebinder::assign(BindingSlot slot, Source source) {
    // The slot takes the control, and every other slot of the same columns
    // using it is unbound.
    const bool padColumn = slot.column == kPadColumn;
    for (std::size_t i = 0; i < kControlCount; ++i) {
        for (int column = padColumn ? kPadColumn : 0; column <= (padColumn ? kPadColumn : kKeyColumns - 1);
             ++column) {
            const BindingSlot s{static_cast<Control>(i), column};
            if (s != slot && slotExists(s) && slotSource(m_settings, s) == source)
                setSlotSource(m_settings, s, {});
        }
    }
    setSlotSource(m_settings, slot, source);
}

} // namespace ma::input
