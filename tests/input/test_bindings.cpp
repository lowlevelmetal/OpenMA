// OpenMA's bindings: the [Controls] section of openma.ini, the stored text
// of each kind of source, and the rebinding rules (OpenMM2's controls page:
// capture, duplicates, forcing a duplicate). OpenMA-only behaviour
// (docs/controls.md).
#include "core/Ini.h"
#include "input/Bindings.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::input;
using platform::GamepadAxis;
using platform::GamepadButton;
using platform::Key;
using platform::MouseButton;

namespace {

bool sameSettings(const ControlSettings& a, const ControlSettings& b) {
    if (a.keys != b.keys || a.pad != b.pad || a.keyboardPort != b.keyboardPort || a.vibration != b.vibration)
        return false;
    if (a.mouse.sensitivity != b.mouse.sensitivity || a.mouse.smoothing != b.mouse.smoothing ||
        a.mouse.invertY != b.mouse.invertY)
        return false;
    if (a.padPorts.size() != b.padPorts.size())
        return false;
    for (std::size_t i = 0; i < a.padPorts.size(); ++i)
        if (a.padPorts[i].pad != b.padPorts[i].pad || a.padPorts[i].port != b.padPorts[i].port)
            return false;
    return true;
}

ControlSettings throughText(const ControlSettings& s) {
    IniFile out;
    s.save(out);
    IniFile in;
    in.parse(out.serialize());
    ControlSettings back;
    back.load(in);
    return back;
}

} // namespace

// Every kind of source survives its stored text.
TEST(Bindings, SourceText) {
    const Source sources[] = {
        Source::key(Key::W),
        Source::key(Key::LShift),
        Source::key(Key::Return),
        Source::mouse(MouseButton::Left),
        Source::mouse(MouseButton::X2),
        Source::wheel(1),
        Source::wheel(-1),
        Source::padButton(GamepadButton::South),
        Source::padButton(GamepadButton::LeftShoulder),
        Source::padButton(GamepadButton::DpadRight),
        Source::padAxis(GamepadAxis::LeftTrigger, 1),
        Source::padAxis(GamepadAxis::RightY, -1),
        Source{},
    };
    for (const Source& s : sources) {
        const std::string text = sourceText(s);
        const auto back = parseSource(text);
        ASSERT_TRUE(back.has_value()) << text;
        EXPECT_EQ(*back, s) << text;
    }
    EXPECT_EQ(sourceText(Source::mouse(MouseButton::Left)), "Mouse Left");
    EXPECT_EQ(sourceText(Source::padButton(GamepadButton::South)), "Pad South");
    EXPECT_EQ(sourceText(Source::padAxis(GamepadAxis::RightTrigger, 1)), "Pad Right Trigger");
    EXPECT_EQ(sourceText(Source::wheel(-1)), "Wheel Down");
    EXPECT_EQ(sourceText(Source{}), "None");
    // Case and spaces do not matter; nonsense is refused.
    EXPECT_EQ(parseSource("  mouse right "), Source::mouse(MouseButton::Right));
    EXPECT_EQ(parseSource("pad left shoulder"), Source::padButton(GamepadButton::LeftShoulder));
    EXPECT_FALSE(parseSource("").has_value());
    EXPECT_FALSE(parseSource("Mouse Seventh").has_value());
    EXPECT_FALSE(parseSource("Pad Turbo").has_value());
    EXPECT_FALSE(parseSource("Not A Key Name").has_value());
    // The controls page's label drops "Pad " and names the face button.
    platform::GamepadState ps;
    ps.faceLabels = {platform::GamepadButtonLabel::Cross, platform::GamepadButtonLabel::Circle,
                     platform::GamepadButtonLabel::Square, platform::GamepadButtonLabel::Triangle};
    EXPECT_EQ(sourceLabel(Source::padButton(GamepadButton::South), &ps), "Cross (South)");
    EXPECT_EQ(sourceLabel(Source::padButton(GamepadButton::Start), &ps), "Start");
    EXPECT_EQ(sourceLabel(Source{}), "-");
}

// [Controls]: the defaults write no bindings; changed settings come back
// the same through the file's text.
TEST(Bindings, IniRoundTrip) {
    const ControlSettings defaults;
    IniFile ini;
    defaults.save(ini);
    for (const std::string& key : ini.keys("Controls"))
        EXPECT_FALSE(key.starts_with("Key.") || key.starts_with("Key2.") || key.starts_with("Pad.") ||
                     key.starts_with("PadPort."))
            << key;
    EXPECT_EQ(ini.getInt("Controls", "KeyboardPort", 0), 1);
    EXPECT_TRUE(sameSettings(throughText(defaults), defaults));

    ControlSettings s;
    setSlotSource(s, {Control::A, 0}, Source::key(Key::E));
    setSlotSource(s, {Control::A, 1}, Source{}); // a cleared default
    setSlotSource(s, {Control::White, kPadColumn}, Source::padButton(GamepadButton::Misc1));
    setSlotSource(s, {Control::Black, kPadColumn}, Source{});
    setSlotSource(s, {Control::LeftStickUp, 1}, Source::key(Key::Up));
    s.keyboardPort = 2;
    s.mouse.sensitivity = 2.5f;
    s.mouse.smoothing = 0.0f;
    s.mouse.invertY = true;
    s.vibration = false;
    s.assignPort("03000000de280000ff11000001000000", 1);
    s.assignPort("03000000de280000ff11000001000000.2", -1);
    const ControlSettings back = throughText(s);
    EXPECT_TRUE(sameSettings(back, s));
    EXPECT_EQ(slotSource(back, {Control::A, 1}), Source{});

    // Back to the defaults: the stored bindings and pad ports go away.
    IniFile file;
    s.save(file);
    ControlSettings reset;
    reset.save(file);
    for (const std::string& key : file.keys("Controls"))
        EXPECT_FALSE(key.starts_with("Key.") || key.starts_with("Key2.") || key.starts_with("Pad.") ||
                     key.starts_with("PadPort."))
            << key;
}

// What a hand-edited file cannot do: a binding in the wrong column, a key
// OpenMA keeps, an unknown name or port all keep the default.
TEST(Bindings, IniRejectsUnusableEntries) {
    IniFile ini;
    ini.parse("[Controls]\n"
              "Key.A = Nonsense\n"
              "Key.B = Pad South\n"
              "Pad.X = W\n"
              "Key.Start = F11\n"
              "Key2.A = None\n"
              "Key.X = Mouse Middle\n"
              "Pad.Y = Pad Right Trigger\n"
              "Pad.LeftStickUp = Pad North\n"
              "KeyboardPort = 9\n"
              "MouseSensitivity = 100\n"
              "MouseSmoothing = -1\n"
              "PadPort.abc = 7\n"
              "PadPort.def = 0\n");
    ControlSettings s;
    s.load(ini);
    const KeyBindings keys = defaultKeyBindings();
    const PadBindings pad = defaultPadBindings();
    EXPECT_EQ(s.keys[index(Control::B)], keys[index(Control::B)]);
    EXPECT_EQ(s.pad[index(Control::X)], pad[index(Control::X)]);
    EXPECT_EQ(s.keys[index(Control::Start)], keys[index(Control::Start)]);
    EXPECT_EQ(s.keys[index(Control::A)][0], keys[index(Control::A)][0]);
    EXPECT_EQ(s.keys[index(Control::A)][1], Source{});
    EXPECT_EQ(s.keys[index(Control::X)][0], Source::mouse(MouseButton::Middle));
    EXPECT_EQ(s.pad[index(Control::Y)], Source::padAxis(GamepadAxis::RightTrigger, 1));
    EXPECT_EQ(s.pad[index(Control::LeftStickUp)], Source{}); // stick directions have no pad column
    EXPECT_EQ(s.keyboardPort, 0);
    EXPECT_EQ(s.mouse.sensitivity, 10.0f);
    EXPECT_EQ(s.mouse.smoothing, 0.0f);
    EXPECT_FALSE(s.assignedPort("abc").has_value());
    EXPECT_EQ(s.assignedPort("DEF"), -1);
}

// Capture: the source must suit the column; one another control uses is a
// duplicate until forced, which unbinds it there.
TEST(Bindings, Rebinding) {
    ControlSettings s;
    Rebinder r(s);
    BindingSlot other;
    // W already moves the left stick up.
    EXPECT_EQ(r.capture({Control::A, 0}, Source::key(Key::W), &other), CaptureResult::Duplicate);
    EXPECT_EQ(other, (BindingSlot{Control::LeftStickUp, 0}));
    EXPECT_EQ(slotSource(s, {Control::A, 0}), Source::key(Key::Return)); // unchanged
    r.forceAssign({Control::A, 0});
    EXPECT_EQ(slotSource(s, {Control::A, 0}), Source::key(Key::W));
    EXPECT_EQ(slotSource(s, {Control::LeftStickUp, 0}), Source{});

    // A free key binds at once.
    EXPECT_EQ(r.capture({Control::LeftStickUp, 0}, Source::key(Key::T)), CaptureResult::Assigned);
    EXPECT_EQ(slotSource(s, {Control::LeftStickUp, 0}), Source::key(Key::T));
    // The control's own other column gives it up: no duplicate.
    EXPECT_EQ(r.capture({Control::LeftStickUp, 1}, Source::key(Key::T)), CaptureResult::Assigned);
    EXPECT_EQ(slotSource(s, {Control::LeftStickUp, 1}), Source::key(Key::T));
    EXPECT_EQ(slotSource(s, {Control::LeftStickUp, 0}), Source{});

    // Wrong columns, reserved keys and missing slots are refused.
    EXPECT_EQ(r.capture({Control::A, kPadColumn}, Source::key(Key::G)), CaptureResult::Rejected);
    EXPECT_EQ(r.capture({Control::A, 0}, Source::padButton(GamepadButton::South)), CaptureResult::Rejected);
    EXPECT_EQ(r.capture({Control::A, 0}, Source::key(Key::F12)), CaptureResult::Rejected);
    r.forceAssign({Control::A, 0}); // forcing a refused key binds nothing
    EXPECT_EQ(slotSource(s, {Control::A, 0}), Source::key(Key::W));
    EXPECT_EQ(r.capture({Control::LeftStickUp, kPadColumn}, Source::padButton(GamepadButton::North)),
              CaptureResult::Rejected);
    EXPECT_EQ(r.capture({Control::A, 0}, Source{}), CaptureResult::Rejected);

    // The gamepad column has its own duplicates.
    EXPECT_EQ(r.capture({Control::White, kPadColumn}, Source::padButton(GamepadButton::South), &other),
              CaptureResult::Duplicate);
    EXPECT_EQ(other, (BindingSlot{Control::A, kPadColumn}));
    r.forceAssign({Control::White, kPadColumn});
    EXPECT_EQ(s.pad[index(Control::White)], Source::padButton(GamepadButton::South));
    EXPECT_EQ(s.pad[index(Control::A)], Source{});
    // A keyboard capture never counts the gamepad column as a duplicate.
    EXPECT_EQ(r.capture({Control::B, 0}, Source::mouse(MouseButton::Middle)), CaptureResult::Assigned);

    s.resetBindings();
    EXPECT_EQ(s.keys, defaultKeyBindings());
    EXPECT_EQ(s.pad, defaultPadBindings());
}

// The defaults docs/controls.md lists: every button control has a key or
// mouse binding, every gamepad binding is distinct, no key is used twice.
TEST(Bindings, DefaultsAreCompleteAndDistinct) {
    const KeyBindings keys = defaultKeyBindings();
    const PadBindings pad = defaultPadBindings();
    std::vector<Source> seen;
    for (std::size_t i = 0; i < kControlCount; ++i) {
        EXPECT_FALSE(keys[i][0].none()) << controlKey(static_cast<Control>(i));
        for (const Source& s : keys[i]) {
            if (s.none())
                continue;
            EXPECT_TRUE(std::ranges::find(seen, s) == seen.end()) << sourceText(s);
            seen.push_back(s);
            if (s.kind == Source::Kind::Key) {
                EXPECT_FALSE(reservedKey(static_cast<Key>(s.code)));
            }
        }
        const bool stick = isStickDirection(static_cast<Control>(i));
        EXPECT_EQ(pad[i].none(), stick) << controlKey(static_cast<Control>(i));
    }
    for (std::size_t i = 0; i < kControlCount; ++i) {
        for (std::size_t j = i + 1; j < kControlCount; ++j) {
            if (!pad[i].none()) {
                EXPECT_NE(pad[i], pad[j]);
            }
        }
    }
    EXPECT_EQ(controlFromKey("lefttrigger"), Control::LeftTrigger);
    EXPECT_FALSE(controlFromKey("Turbo").has_value());
}
