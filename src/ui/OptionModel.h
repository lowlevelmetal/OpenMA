// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

// The settings page's option rows: OpenMM2's table model of its visual
// tweaks (app/Tweaks.h: rows of choices and sliders, each with a label, one
// line of help, a default and a range, clamped when read, a slider dimmed
// while what it depends on is off) made generic. A row is bound to the value
// it changes through get/set instead of to a key of its own, so one model
// serves every section of openma.ini: the structs that own the sections
// ([Display], [Audio], [Game], [Advanced]) keep the keys and the
// persistence, the rows only show and change their fields. A tab builds its
// list each frame and draws it; "Reset this tab" sets every row to its
// default.

#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace ma::ui {

class Rows;

struct Option {
    enum class Kind : std::uint8_t { Choice, Toggle, Slider };

    Kind kind = Kind::Choice;
    std::string id; // unique within its list: the row's ImGui id and the tests' handle
    std::string label;
    std::string help; // shown under the page while the row is current
    // Choice: the label of each value 0..n-1. Toggle: the labels of off and on.
    std::vector<std::string> choices;
    bool dropDown = false; // Choice: a drop-down list instead of a row of buttons (long lists)
    // Slider: the range, the step a value snaps to (0: none) and the printf
    // format of the shown value (a focused slider moves by its last digit).
    float min = 0.0f, max = 1.0f, step = 0.0f;
    std::string format = "%.2f";
    std::function<float()> get;
    std::function<void(float)> set;
    float fallback = 0.0f;         // the default: a choice's index, a toggle's 0/1, a slider's value
    std::function<bool()> enabled; // dimmed and left alone while false (empty: always)
    bool nextStart = false;        // takes effect at the next start (the tab says so)

    // The value as the row shows it: a choice's index clamped to its choices
    // (-1 when it has none), a toggle 0 or 1, a slider clamped to its range.
    float value() const;
    int index() const { return static_cast<int>(value()); }
    bool isEnabled() const { return !enabled || enabled(); }
    bool isDefault() const { return value() == clamp(fallback); }
    // Sets the value, clamped (and snapped to the step) as value() would
    // show it. True when it changed; a disabled row is left alone.
    bool assign(float v) const;
    // `v` as this row keeps it (clamped, snapped, whole for choices).
    float clamp(float v) const;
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
    void section(std::string title);
    // A row the tab draws itself (device lists, notes); returns true when
    // it changed a setting. Reset leaves it alone.
    void custom(std::function<bool(Rows&)> draw);

    const Option* find(std::string_view id) const;
    std::vector<const Option*> options() const;
    bool allDefault() const;
    // Every enabled row to its default; true when anything changed.
    bool resetAll() const;
    // Draws every row in order; true when a value changed.
    bool draw(Rows& rows) const;

private:
    struct Entry {
        enum class Type : std::uint8_t { Option, Section, Custom } type = Type::Option;
        ui::Option option;
        std::string title;
        std::function<bool(Rows&)> custom;
    };
    Option& add(Option option);
    std::deque<Entry> m_entries; // a deque: the Option& returned stay valid as rows are added
};

} // namespace ma::ui
