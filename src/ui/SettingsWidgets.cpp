// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "ui/SettingsWidgets.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace ma::ui {
namespace {

constexpr int kStyleColors = 15;
constexpr int kStyleVars = 7;

// A key that steps a focused slider: the arrows, the gamepad's D-pad and left stick.
int sliderNudge() {
    int d = 0;
    for (ImGuiKey k : {ImGuiKey_LeftArrow, ImGuiKey_GamepadDpadLeft, ImGuiKey_GamepadLStickLeft})
        if (ImGui::IsKeyPressed(k))
            d = -1;
    for (ImGuiKey k : {ImGuiKey_RightArrow, ImGuiKey_GamepadDpadRight, ImGuiKey_GamepadLStickRight})
        if (ImGui::IsKeyPressed(k))
            d = 1;
    return d;
}

} // namespace

void pushPageStyle(float sc) {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 6.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_GrabRounding, 6.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_TabRounding, 6.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 8.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {14.0f * sc, 12.0f * sc});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {8.0f * sc, 7.0f * sc});
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4{0.07f, 0.08f, 0.11f, 0.96f});
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4{0.09f, 0.10f, 0.14f, 1.0f});
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, ImVec4{0.10f, 0.22f, 0.36f, 1.0f});
    ImGui::PushStyleColor(ImGuiCol_Header, ImVec4{0.16f, 0.36f, 0.58f, 0.85f});
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4{0.22f, 0.42f, 0.64f, 0.75f});
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4{0.24f, 0.46f, 0.70f, 0.90f});
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4{0.13f, 0.15f, 0.20f, 1.0f});
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4{0.18f, 0.22f, 0.30f, 1.0f});
    ImGui::PushStyleColor(ImGuiCol_CheckMark, kAccent);
    ImGui::PushStyleColor(ImGuiCol_SliderGrab, kAccent);
    ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, ImVec4{0.55f, 0.85f, 1.0f, 1.0f});
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{0.15f, 0.20f, 0.29f, 1.0f});
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4{0.22f, 0.44f, 0.68f, 0.90f});
    ImGui::PushStyleColor(ImGuiCol_Separator, ImVec4{0.20f, 0.30f, 0.44f, 0.80f});
    // OpenMA: the keyboard/gamepad cursor in the accent colour, so it shows on the lit buttons.
    ImGui::PushStyleColor(ImGuiCol_NavCursor, ImVec4{1.0f, 0.85f, 0.35f, 1.0f});
}

void popPageStyle() {
    ImGui::PopStyleColor(kStyleColors);
    ImGui::PopStyleVar(kStyleVars);
}

bool choiceButton(const std::string& text, bool chosen) {
    if (chosen)
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{0.20f, 0.50f, 0.78f, 1.0f});
    const bool pressed = ImGui::Button(text.c_str());
    if (chosen)
        ImGui::PopStyleColor();
    return pressed;
}

void Rows::beginFrame(float scale) {
    m_scale = scale;
    m_hoverHelp.clear();
    m_focusHelp.clear();
}

Rows::RowStart Rows::rowBegin() {
    m_rowFocused = false;
    return {ImGui::GetCursorScreenPos(), ImGui::GetContentRegionAvail().x};
}

void Rows::rowEnd(const RowStart& row, std::string_view help) {
    if (help.empty())
        return;
    const ImVec2 bottom{row.top.x + row.width, ImGui::GetCursorScreenPos().y};
    if (ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(row.top, bottom))
        m_hoverHelp = help;
    if (m_rowFocused && ImGui::GetIO().NavVisible)
        m_focusHelp = help;
}

bool Rows::buttons(const char* label, const char* id, int& value, std::span<const std::string> names,
                   std::string_view help, bool enabled) {
    const RowStart row = rowBegin();
    ImGui::BeginDisabled(!enabled);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::PushID(id);
    const float col = column();
    const float limit = ImGui::GetCursorStartPos().x + ImGui::GetContentRegionAvail().x;
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    bool changed = false;
    float x = col;
    for (int i = 0; i < static_cast<int>(names.size()); ++i) {
        const std::string& name = names[static_cast<std::size_t>(i)];
        const float w = ImGui::CalcTextSize(name.c_str()).x + 2.0f * ImGui::GetStyle().FramePadding.x;
        if (i == 0) {
            ImGui::SameLine(col);
            x = col;
        } else if (x + spacing + w <= limit) {
            ImGui::SameLine();
            x += spacing;
        } else { // the cursor is already on the next line after the last button
            ImGui::SetCursorPosX(col);
            x = col;
        }
        ImGui::PushID(i);
        if (choiceButton(name, i == value) && i != value) {
            value = i;
            changed = true;
        }
        itemDone();
        ImGui::PopID();
        x += w;
    }
    ImGui::PopID();
    ImGui::EndDisabled();
    rowEnd(row, help);
    return changed;
}

bool Rows::toggle(const char* label, const char* id, bool& on, std::string_view help, bool enabled,
                  const char* offText, const char* onText) {
    int v = on ? 1 : 0;
    const std::string names[] = {offText, onText};
    if (!buttons(label, id, v, names, help, enabled))
        return false;
    on = v != 0;
    return true;
}

bool Rows::slider(const char* label, const char* id, float& value, float lo, float hi, const char* format,
                  std::string_view help, bool enabled, ImGuiSliderFlags flags) {
    const RowStart row = rowBegin();
    ImGui::BeginDisabled(!enabled);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(column());
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 6.0f * m_scale);
    bool changed = ImGui::SliderFloat(id, &value, lo, hi, format, flags);
    // OpenMA: with the keyboard or a gamepad a focused slider moves by one shown step (the format's last
    // digit) on Left/Right, without activating it first as ImGui wants.
    if (enabled && ImGui::IsItemFocused() && !ImGui::IsItemActive() && ImGui::GetIO().NavVisible) {
        if (const int d = sliderNudge()) {
            const char* dot = std::strchr(format, '.');
            const int decimals = dot ? std::max(0, std::atoi(dot + 1)) : 0;
            const float step = std::pow(10.0f, static_cast<float>(-decimals));
            const float stepped = std::round(value / step + static_cast<float>(d)) * step;
            const float next = std::clamp(stepped, lo, hi);
            if (next != value) {
                value = next;
                changed = true;
            }
        }
    }
    itemDone();
    ImGui::EndDisabled();
    rowEnd(row, help);
    return changed;
}

bool Rows::combo(const char* label, const char* id, int& value, std::span<const std::string> names,
                 std::string_view help, const char* preview, bool enabled) {
    const RowStart row = rowBegin();
    ImGui::BeginDisabled(!enabled);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(column());
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 6.0f * m_scale);
    const bool inRange = value >= 0 && value < static_cast<int>(names.size());
    if (!preview)
        preview = inRange ? names[static_cast<std::size_t>(value)].c_str() : "";
    bool changed = false;
    if (ImGui::BeginCombo(id, preview, ImGuiComboFlags_HeightLarge)) {
        for (int i = 0; i < static_cast<int>(names.size()); ++i) {
            ImGui::PushID(i);
            const bool chosen = i == value;
            if (ImGui::Selectable(names[static_cast<std::size_t>(i)].c_str(), chosen) && !chosen) {
                value = i;
                changed = true;
            }
            if (chosen)
                ImGui::SetItemDefaultFocus();
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    itemDone();
    ImGui::EndDisabled();
    rowEnd(row, help);
    return changed;
}

void Rows::text(const char* label, std::string_view value, std::string_view help, const ImVec4* colour) {
    const RowStart row = rowBegin();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(column());
    ImGui::PushTextWrapPos(0.0f);
    if (colour)
        ImGui::PushStyleColor(ImGuiCol_Text, *colour);
    ImGui::TextUnformatted(value.data(), value.data() + value.size());
    if (colour)
        ImGui::PopStyleColor();
    ImGui::PopTextWrapPos();
    rowEnd(row, help);
}

bool Rows::action(const char* label, const char* button, std::string_view help, bool enabled) {
    const RowStart row = rowBegin();
    ImGui::BeginDisabled(!enabled);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(column());
    const bool pressed = ImGui::Button(button);
    itemDone();
    ImGui::EndDisabled();
    rowEnd(row, help);
    return pressed;
}

void Rows::section(const char* title) {
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_Text, kAccent);
    ImGui::SeparatorText(title);
    ImGui::PopStyleColor();
}

void Rows::note(std::string_view text, const ImVec4* colour) {
    ImGui::PushStyleColor(ImGuiCol_Text, colour ? *colour : ImGui::GetStyle().Colors[ImGuiCol_TextDisabled]);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(text.data(), text.data() + text.size());
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
}

} // namespace ma::ui
