// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

// OpenMA's settings as rows: OpenMM2's table model of its visual tweaks
// (app/Tweaks.h: rows of choices and sliders, each with a label, one line of
// help, a default and a range, clamped when read, a row dimmed while what it
// depends on is off) made generic. A row is bound to the value it changes
// through get/set instead of to a key of its own, so one model serves every
// section of openma.ini: the structs that own the sections ([Display],
// [Audio], [Controls], [Game], [Advanced]) keep the keys and the persistence,
// the rows only show and change their fields.
//
// Nothing here draws: the game's own option screens show the rows with the
// original's GoGui components (game/frontend/OpenMAMenus.h), a choice or a
// toggle as a barrel, a range as a slider, an action as a button, a text as a
// label and its value, a binding as a row of key cells. A page builds its
// list (ui/SettingsPages.h) and the screen reads and sets the rows; "reset to
// defaults" sets every row to its default.

#include "input/Bindings.h"

#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace ma::ui {

struct Option {
    enum class Kind : std::uint8_t {
        Choice,  // one of `choices` (a barrel)
        Toggle,  // off or on, `choices` naming the two (a barrel)
        Slider,  // a value in [min, max] (a slider)
        Action,  // a button: `activate` when chosen
        Text,    // a label and the value `text` gives (not focusable)
        Section, // a heading over the rows after it (not focusable)
        Binding, // the bindings of `control` (key cells)
    };

    // The most positions a slider row offers in a menu (its step, or the
    // range in this many positions when the step is 0 or finer).
    static constexpr int kMaxSliderPositions = 41;

    Kind kind = Kind::Choice;
    std::string id; // unique within its list: the tests' and the screens' handle
    std::string label;
    std::string help; // shown under the rows while the row has the focus
    // Choice: the label of each value 0..n-1. Toggle: the labels of off and on.
    std::vector<std::string> choices;
    // Slider: the range, the step a value snaps to (0: none) and the printf
    // format of the shown value ("%.2f", "%.0f%%": formatValue).
    float min = 0.0f, max = 1.0f, step = 0.0f;
    std::string format = "%.2f";
    std::function<float()> get;
    std::function<void(float)> set;
    float fallback = 0.0f;         // the default: a choice's index, a toggle's 0/1, a slider's value
    std::function<bool()> enabled; // dimmed and left alone while false (empty: always)
    bool nextStart = false;        // takes effect at the next start
    // A status line shown with the help while the row has the focus ("The
    // renderer changes at the next start."); empty: none.
    std::function<std::string()> note;
    std::function<std::string()> text;          // Text: the value shown
    std::function<void()> activate;             // Action
    input::Control control = input::Control::A; // Binding

    // The value as the row shows it: a choice's index clamped to its choices
    // (-1 when it has none), a toggle 0 or 1, a slider clamped to its range.
    float value() const;
    int index() const { return static_cast<int>(value()); }
    bool isEnabled() const { return !enabled || enabled(); }
    bool isDefault() const { return value() == clamp(fallback); }
    // A row that keeps a value (choice, toggle, slider).
    bool hasValue() const { return kind == Kind::Choice || kind == Kind::Toggle || kind == Kind::Slider; }
    // A row a menu can move to (not a text or a heading).
    bool focusable() const { return kind != Kind::Text && kind != Kind::Section; }
    // Sets the value, clamped (and snapped to the step) as value() would
    // show it. True when it changed; a disabled row is left alone.
    bool assign(float v) const;
    // `v` as this row keeps it (clamped, snapped, whole for choices).
    float clamp(float v) const;
    // The value's text: the choice's label, "" for a choice without choices,
    // the slider's value in its format, the text row's text.
    std::string valueText() const;

    // A slider in a menu: its positions (at least 2), the position nearest
    // to its value, and the value of a position (snapped by assign).
    int positions() const;
    int position() const;
    float positionValue(int position) const;
};

class OptionList {
public:
    Option& choice(std::string id, std::string label, std::vector<std::string> choices,
                   std::function<int()> get, std::function<void(int)> set, int fallback,
                   std::string help = {});
    Option& toggle(std::string id, std::string label, std::function<bool()> get,
                   std::function<void(bool)> set, bool fallback, std::string help = {},
                   std::string offText = "Off", std::string onText = "On");
    Option& slider(std::string id, std::string label, float min, float max, float step, std::string format,
                   std::function<float()> get, std::function<void(float)> set, float fallback,
                   std::string help = {});

    // Rows bound to a field directly (the field must outlive the list).
    template <class E>
    Option& choiceOf(std::string id, std::string label, std::vector<std::string> choices, E& field,
                     E fallback, std::string help = {}) {
        return choice(
            std::move(id), std::move(label), std::move(choices), [&field] { return static_cast<int>(field); },
            [&field](int v) { field = static_cast<E>(v); }, static_cast<int>(fallback), std::move(help));
    }
    Option& toggleOf(std::string id, std::string label, bool& field, bool fallback, std::string help = {},
                     std::string offText = "Off", std::string onText = "On");

    // A group's title.
    Option& section(std::string title);
    // A label and a value that changes (the graphics device, a file's path).
    Option& text(std::string id, std::string label, std::function<std::string()> value,
                 std::string help = {});
    // A button: `activate` when chosen.
    Option& action(std::string id, std::string label, std::function<void()> activate, std::string help = {});
    // The bindings of one control of the virtual Xbox controller.
    Option& binding(input::Control control, std::string label, std::string help = {});

    const Option* find(std::string_view id) const;
    // The rows that keep a value (choices, toggles, sliders), in order.
    std::vector<const Option*> options() const;
    // Every row in order.
    const std::deque<Option>& rows() const { return m_rows; }
    bool allDefault() const;
    // Every enabled value row to its default; true when anything changed.
    bool resetAll() const;

private:
    Option& add(Option option);
    std::deque<Option> m_rows; // a deque: the Option& returned stay valid as rows are added
};

// `v` in a printf-style `format` of the settings rows: literal text, "%%",
// and "%.Nf" (N 0-6; "%f" is "%.6f"); anything else is copied as it is.
std::string formatValue(std::string_view format, float v);

} // namespace ma::ui
