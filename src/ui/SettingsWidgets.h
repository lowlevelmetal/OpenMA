// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

// The widgets of OpenMA's settings page: OpenMM2's F2 enhancements panel
// helpers (RaceScreen's choiceButton, rowButtons, rowSlider, rowToggle,
// sectionHeader and the panel's look), made navigable with the keyboard and
// a gamepad. A row is a label on the left and its controls from a fixed
// column; the page shows one line of help for the row under the pointer, or
// for the row holding the keyboard/gamepad focus while that is in use.

#include <imgui.h>

#include <span>
#include <string>
#include <string_view>

namespace ma::ui {

inline constexpr ImVec4 kAccent{0.36f, 0.72f, 1.00f, 1.00f};
inline constexpr ImVec4 kWarn{1.00f, 0.72f, 0.35f, 1.00f};
inline constexpr ImVec4 kGood{0.50f, 0.90f, 0.50f, 1.00f};
inline constexpr ImVec4 kBad{1.00f, 0.55f, 0.45f, 1.00f};

// The page's colours, rounding and spacing (OpenMM2's panel), spacing scaled
// by `scale`. popPageStyle() undoes them.
void pushPageStyle(float scale);
void popPageStyle();

// One button of a choice, lit when it is the chosen one; true when pressed.
bool choiceButton(const std::string& text, bool chosen);

class Rows {
public:
    // Starts a frame of the page: `scale` sizes the label column and the
    // indents (1 at 1080 lines). Clears the help of the last frame.
    void beginFrame(float scale);
    float scale() const { return m_scale; }
    // The help of the row under the pointer, else of the row with the
    // keyboard/gamepad focus (while the navigation cursor shows); empty
    // when neither has any.
    const std::string& help() const { return m_hoverHelp.empty() ? m_focusHelp : m_hoverHelp; }

    // A label, then a row of buttons (the chosen one lit; none when `value`
    // is none of them) that wrap onto lines below the label's column when
    // they do not fit. True when another button than the lit one was
    // pressed: pressing the lit one again changes nothing.
    bool buttons(const char* label, const char* id, int& value, std::span<const std::string> names,
                 std::string_view help = {}, bool enabled = true);
    // Two buttons, `off` and `on`.
    bool toggle(const char* label, const char* id, bool& on, std::string_view help = {}, bool enabled = true,
                const char* offText = "Off", const char* onText = "On");
    // A label, then a slider across the rest of the row.
    bool slider(const char* label, const char* id, float& value, float lo, float hi, const char* format,
                std::string_view help = {}, bool enabled = true, ImGuiSliderFlags flags = 0);
    // A label, then a drop-down list (for long lists: display modes, devices).
    // `preview` is shown while it is closed (default: the chosen name).
    bool combo(const char* label, const char* id, int& value, std::span<const std::string> names,
               std::string_view help = {}, const char* preview = nullptr, bool enabled = true);
    // A label and a read-only value.
    void text(const char* label, std::string_view value, std::string_view help = {},
              const ImVec4* colour = nullptr);
    // A label and one action button; true when pressed.
    bool action(const char* label, const char* button, std::string_view help = {}, bool enabled = true);
    // A group's title in the accent colour, with its rule.
    void section(const char* title);
    // A dimmed (or coloured) paragraph across the page.
    void note(std::string_view text, const ImVec4* colour = nullptr);

    // Where a row's controls start, from the left of the page's content.
    float column() const { return kLabelColumn * m_scale; }

private:
    static constexpr float kLabelColumn = 230.0f;
    struct RowStart {
        ImVec2 top;
        float width;
    };
    RowStart rowBegin();
    // After each focusable item of a row: whether it holds the focus.
    void itemDone() { m_rowFocused |= ImGui::IsItemFocused(); }
    void rowEnd(const RowStart& row, std::string_view help);

    float m_scale = 1.0f;
    bool m_rowFocused = false;
    std::string m_hoverHelp;
    std::string m_focusHelp;
};

} // namespace ma::ui
