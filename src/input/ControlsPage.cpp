#include "input/ControlsPage.h"

#include "input/Pads.h"
#include "platform/Input.h"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <format>

namespace ma::input {
namespace {

using platform::GamepadAxis;
using platform::GamepadButton;

constexpr double kCaptureTimeout = 10.0; // seconds before a capture gives up
constexpr double kMessageSeconds = 2.5;

// --- The controller drawing ------------------------------------------------------------------------

// OpenMA's own drawing of an Xbox controller ("Controller S" layout), in a
// 400 x 270 design space scaled to the width the page gives it.
constexpr float kDesignWidth = 400.0f;
constexpr float kDesignHeight = 270.0f;

struct Element {
    Control control;
    bool round; // a circle of radius `r`, else a rounded box of `w` x `h`
    float x, y, r, w, h;
    const char* label;
};

constexpr std::array<Element, 16> kElements = {{
    {Control::LeftTrigger, false, 105, 30, 0, 72, 22, "LT"},
    {Control::RightTrigger, false, 295, 30, 0, 72, 22, "RT"},
    {Control::LeftStickClick, true, 108, 92, 27, 0, 0, nullptr},
    {Control::RightStickClick, true, 252, 168, 27, 0, 0, nullptr},
    {Control::DpadUp, false, 148, 150, 0, 16, 20, nullptr},
    {Control::DpadDown, false, 148, 186, 0, 16, 20, nullptr},
    {Control::DpadLeft, false, 130, 168, 0, 20, 16, nullptr},
    {Control::DpadRight, false, 166, 168, 0, 20, 16, nullptr},
    {Control::Back, true, 180, 122, 7, 0, 0, "Back"},
    {Control::Start, true, 220, 122, 7, 0, 0, "Start"},
    {Control::A, true, 300, 112, 13, 0, 0, "A"},
    {Control::B, true, 326, 88, 13, 0, 0, "B"},
    {Control::X, true, 274, 88, 13, 0, 0, "X"},
    {Control::Y, true, 300, 64, 13, 0, 0, "Y"},
    {Control::White, true, 300, 146, 9, 0, 0, "White"},
    {Control::Black, true, 326, 138, 9, 0, 0, "Black"},
}};

ImU32 rgba(int r, int g, int b, int a = 255) {
    return IM_COL32(r, g, b, a);
}

ImU32 mix(ImU32 a, ImU32 b, float t) {
    const ImVec4 x = ImGui::ColorConvertU32ToFloat4(a);
    const ImVec4 y = ImGui::ColorConvertU32ToFloat4(b);
    t = std::clamp(t, 0.0f, 1.0f);
    return ImGui::ColorConvertFloat4ToU32(
        {x.x + (y.x - x.x) * t, x.y + (y.y - x.y) * t, x.z + (y.z - x.z) * t, x.w + (y.w - x.w) * t});
}

ImU32 baseColour(Control c) {
    switch (c) {
    case Control::A:
        return rgba(50, 150, 60);
    case Control::B:
        return rgba(180, 50, 45);
    case Control::X:
        return rgba(45, 85, 180);
    case Control::Y:
        return rgba(200, 170, 40);
    case Control::Black:
        return rgba(20, 20, 22);
    case Control::White:
        return rgba(215, 215, 215);
    case Control::Start:
    case Control::Back:
        return rgba(140, 140, 146);
    default:
        return rgba(78, 78, 84);
    }
}

// How far the control is pressed in the report, 0 .. 1.
float pressure(const XInputGamepad& g, Control c) {
    const std::size_t i = index(c);
    if (i < kAnalogButtonCount)
        return static_cast<float>(g.analog[i]) / 255.0f;
    static constexpr std::array<std::uint16_t, 8> kBits = {
        xbutton::kDpadUp, xbutton::kDpadDown, xbutton::kDpadLeft,  xbutton::kDpadRight,
        xbutton::kStart,  xbutton::kBack,     xbutton::kLeftThumb, xbutton::kRightThumb,
    };
    const std::size_t d = i - index(Control::DpadUp);
    return d < kBits.size() && (g.buttons & kBits[d]) != 0 ? 1.0f : 0.0f;
}

bool hit(const Element& e, ImVec2 p) {
    if (e.round) {
        const float dx = p.x - e.x, dy = p.y - e.y;
        return dx * dx + dy * dy <= (e.r + 3.0f) * (e.r + 3.0f);
    }
    return std::fabs(p.x - e.x) <= e.w * 0.5f + 2.0f && std::fabs(p.y - e.y) <= e.h * 0.5f + 2.0f;
}

// The control under `p` (design space), if any.
std::optional<Control> elementAt(ImVec2 p) {
    for (auto it = kElements.rbegin(); it != kElements.rend(); ++it)
        if (hit(*it, p))
            return it->control;
    return std::nullopt;
}

// A stick drawing stands for its click and its four directions.
bool sameStick(Control element, Control c) {
    if (element == Control::LeftStickClick)
        return c == Control::LeftStickClick ||
               (index(c) >= index(Control::LeftStickUp) && index(c) <= index(Control::LeftStickRight));
    if (element == Control::RightStickClick)
        return c == Control::RightStickClick ||
               (index(c) >= index(Control::RightStickUp) && index(c) <= index(Control::RightStickRight));
    return element == c;
}

void drawController(ImVec2 origin, float scale, const XInputGamepad& g, bool connected,
                    std::optional<Control> hovered, std::optional<Control> selected) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    auto at = [&](float x, float y) { return ImVec2{origin.x + x * scale, origin.y + y * scale}; };
    const ImU32 accent = rgba(255, 196, 70);
    const ImU32 outline = rgba(110, 110, 118);
    const float fade = connected ? 1.0f : 0.45f;
    auto faded = [fade](ImU32 c) { return mix(rgba(30, 30, 32), c, fade); };

    // Triggers behind the body, filled as far as they are pressed.
    for (const Element& e : kElements) {
        if (e.control != Control::LeftTrigger && e.control != Control::RightTrigger)
            continue;
        const ImVec2 a = at(e.x - e.w * 0.5f, e.y - e.h * 0.5f), b = at(e.x + e.w * 0.5f, e.y + e.h * 0.5f);
        dl->AddRectFilled(a, b, faded(rgba(60, 60, 66)), 6.0f * scale);
        const float p = pressure(g, e.control);
        if (p > 0.0f)
            dl->AddRectFilled(a, {a.x + (b.x - a.x) * p, b.y}, faded(rgba(170, 170, 178)), 6.0f * scale);
    }
    // The body: two grips and the shell.
    const ImU32 body = faded(rgba(44, 44, 49));
    dl->AddCircleFilled(at(100, 200), 58 * scale, body, 48);
    dl->AddCircleFilled(at(300, 200), 58 * scale, body, 48);
    dl->AddRectFilled(at(58, 42), at(342, 178), body, 46.0f * scale);
    dl->AddRect(at(58, 42), at(342, 178), faded(rgba(70, 70, 76)), 46.0f * scale, 1.5f * scale);
    dl->AddCircleFilled(at(200, 80), 17 * scale, faded(rgba(30, 30, 34)), 32);
    dl->AddCircle(at(200, 80), 17 * scale, faded(rgba(70, 120, 70)), 32, 2.0f * scale);

    for (const Element& e : kElements) {
        const bool isTrigger = e.control == Control::LeftTrigger || e.control == Control::RightTrigger;
        const bool hot =
            (hovered && sameStick(e.control, *hovered)) || (selected && sameStick(e.control, *selected));
        if (isTrigger) {
            if (hot)
                dl->AddRect(at(e.x - e.w * 0.5f, e.y - e.h * 0.5f), at(e.x + e.w * 0.5f, e.y + e.h * 0.5f),
                            accent, 6.0f * scale, 2.0f * scale);
            continue;
        }
        const float p = pressure(g, e.control);
        const ImU32 fill = faded(mix(baseColour(e.control), rgba(255, 255, 255), p * 0.55f));
        if (e.control == Control::LeftStickClick || e.control == Control::RightStickClick) {
            const bool left = e.control == Control::LeftStickClick;
            const float sx = static_cast<float>(left ? g.thumbLX : g.thumbRX) / 32767.0f;
            const float sy = static_cast<float>(left ? g.thumbLY : g.thumbRY) / 32767.0f;
            dl->AddCircleFilled(at(e.x, e.y), e.r * scale, faded(rgba(28, 28, 31)), 40);
            dl->AddCircle(at(e.x, e.y), e.r * scale, hot ? accent : outline, 40, (hot ? 2.5f : 1.5f) * scale);
            const ImVec2 cap = at(e.x + sx * e.r * 0.45f, e.y - sy * e.r * 0.45f);
            dl->AddCircleFilled(cap, e.r * 0.62f * scale, fill, 32);
            dl->AddCircle(cap, e.r * 0.62f * scale, faded(rgba(120, 120, 128)), 32, 1.0f * scale);
            continue;
        }
        if (e.round) {
            dl->AddCircleFilled(at(e.x, e.y), e.r * scale, fill, 32);
            dl->AddCircle(at(e.x, e.y), e.r * scale, hot ? accent : outline, 32, (hot ? 2.5f : 1.0f) * scale);
        } else {
            const ImVec2 a = at(e.x - e.w * 0.5f, e.y - e.h * 0.5f),
                         b = at(e.x + e.w * 0.5f, e.y + e.h * 0.5f);
            dl->AddRectFilled(a, b, fill, 3.0f * scale);
            dl->AddRect(a, b, hot ? accent : outline, 3.0f * scale, (hot ? 2.5f : 1.0f) * scale);
        }
    }
    // Labels: the face letters on the buttons, the rest beside them.
    ImFont* font = ImGui::GetFont();
    const float big = 13.0f * scale, small = 10.0f * scale;
    for (const Element& e : kElements) {
        if (!e.label)
            continue;
        const bool face = e.control == Control::A || e.control == Control::B || e.control == Control::X ||
                          e.control == Control::Y;
        const bool trigger = e.control == Control::LeftTrigger || e.control == Control::RightTrigger;
        const float size = face ? big : small;
        const ImVec2 ext = font->CalcTextSizeA(size, FLT_MAX, 0.0f, e.label);
        ImVec2 pos = at(e.x, e.y);
        if (face || trigger) {
            pos = {pos.x - ext.x * 0.5f, pos.y - ext.y * 0.5f};
        } else if (e.control == Control::Back || e.control == Control::Start) {
            pos = {pos.x - ext.x * 0.5f, pos.y + (e.r + 2.0f) * scale};
        } else {
            pos = {pos.x - ext.x * 0.5f, pos.y + (e.r + 1.0f) * scale};
        }
        const ImU32 text = face ? rgba(245, 245, 245) : rgba(190, 190, 196);
        dl->AddText(font, size, pos, faded(text), e.label);
    }
}

// --- Rebinding --------------------------------------------------------------------------------------

const char* columnName(int column) {
    return column == kPadColumn ? "gamepad" : (column == 0 ? "key or mouse" : "alternate key or mouse");
}

void showMessage(ControlsPageState& st, std::string text) {
    st.message = std::move(text);
    st.messageUntil = ImGui::GetTime() + kMessageSeconds;
}

void beginCapture(ControlsPageState& st, const platform::Input& in, BindingSlot slot) {
    st.capturing = true;
    st.duplicate = false;
    st.slot = slot;
    st.captureStart = ImGui::GetTime();
    st.captureFrames = 0;
    st.message.clear();
    st.triggers.clear();
    for (const auto& pad : in.gamepads())
        st.triggers.push_back({pad.id, pad.axes[static_cast<std::size_t>(GamepadAxis::LeftTrigger)],
                               pad.axes[static_cast<std::size_t>(GamepadAxis::RightTrigger)]});
}

// What the player pressed this frame for the slot's column.
std::optional<Source> captured(ControlsPageState& st, const platform::Input& in) {
    if (st.slot.column != kPadColumn) {
        if (!in.keysPressedThisFrame().empty())
            return Source::key(in.keysPressedThisFrame().front());
        if (!st.popupButtonHovered)
            for (int b = 1; b <= 5; ++b)
                if (in.mousePressed(static_cast<platform::MouseButton>(b)))
                    return Source::mouse(static_cast<platform::MouseButton>(b));
        if (in.mouseWheel().y > 0.0f)
            return Source::wheel(1);
        if (in.mouseWheel().y < 0.0f)
            return Source::wheel(-1);
        return std::nullopt;
    }
    std::optional<Source> found;
    for (const auto& pad : in.gamepads()) {
        const float lt = pad.axes[static_cast<std::size_t>(GamepadAxis::LeftTrigger)];
        const float rt = pad.axes[static_cast<std::size_t>(GamepadAxis::RightTrigger)];
        auto it = std::ranges::find_if(st.triggers, [&](const auto& t) { return t.padId == pad.id; });
        const float lastLt = it != st.triggers.end() ? it->left : 1.0f;
        const float lastRt = it != st.triggers.end() ? it->right : 1.0f;
        if (it != st.triggers.end()) {
            it->left = lt;
            it->right = rt;
        } else {
            st.triggers.push_back({pad.id, lt, rt});
        }
        if (found)
            continue;
        for (std::size_t b = 0; b < pad.pressed.size(); ++b) {
            const auto button = static_cast<GamepadButton>(b);
            if (pad.pressed.test(b) && button != GamepadButton::Guide) {
                found = Source::padButton(button);
                break;
            }
        }
        if (!found && lt > 0.5f && lastLt <= 0.5f)
            found = Source::padAxis(GamepadAxis::LeftTrigger, 1);
        if (!found && rt > 0.5f && lastRt <= 0.5f)
            found = Source::padAxis(GamepadAxis::RightTrigger, 1);
    }
    return found;
}

const platform::GamepadState* firstPadOn(const Pads& pads, const platform::Input& in, int port) {
    const auto& list = in.gamepads();
    const auto& ports = pads.gamepadPorts();
    for (std::size_t i = 0; i < list.size() && i < ports.size(); ++i)
        if (ports[i] == port)
            return &list[i];
    return list.empty() ? nullptr : &list.front();
}

// The rebinding popup. Returns true when a binding changed.
bool drawCapturePopup(ControlsPageState& st, Pads& pads, platform::Input& in) {
    bool changed = false;
    constexpr const char* kPopup = "Change binding###openma_rebind";
    if (st.capturing && !ImGui::IsPopupOpen(kPopup))
        ImGui::OpenPopup(kPopup);
    if (!ImGui::BeginPopupModal(kPopup, nullptr,
                                ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) {
        return false;
    }
    auto finish = [&st] {
        st.capturing = false;
        st.duplicate = false;
        ImGui::CloseCurrentPopup();
    };
    ControlSettings& settings = pads.settings();
    const char* control = controlLabel(st.slot.control);
    const bool padColumn = st.slot.column == kPadColumn;
    if (!st.capturing) {
        ImGui::CloseCurrentPopup();
    } else if (!st.duplicate) {
        // The press that opened the popup is not taken: listening starts
        // on the next frame.
        std::optional<Source> got;
        if (st.captureFrames++ > 0) {
            if (padColumn && in.keyPressed(platform::Key::Escape)) {
                finish();
                ImGui::EndPopup();
                return false;
            }
            got = captured(st, in);
        }
        if (got) {
            BindingSlot other;
            switch (Rebinder(settings).capture(st.slot, *got, &other)) {
            case CaptureResult::Assigned:
                changed = true;
                finish();
                break;
            case CaptureResult::Duplicate:
                st.duplicate = true;
                st.duplicateOf = other;
                st.pending = *got;
                break;
            case CaptureResult::Rejected:
                if (got->kind == Source::Kind::Key && reservedKey(static_cast<platform::Key>(got->code)))
                    showMessage(st, "F10, F11 and F12 are OpenMA's own keys (frame counter, full screen, "
                                    "screenshot).");
                else
                    showMessage(st, std::format("{} cannot be used here.", sourceLabel(*got)));
                break;
            }
        }
        if (st.capturing && ImGui::GetTime() - st.captureStart > kCaptureTimeout)
            finish();
        if (st.capturing && !st.duplicate) {
            ImGui::Text("%s", std::format("{}: {}", control, columnName(st.slot.column)).c_str());
            ImGui::Spacing();
            if (padColumn)
                ImGui::TextUnformatted("Press a button or pull a trigger on a gamepad. Esc cancels.");
            else
                ImGui::TextUnformatted("Press a key, click a mouse button or turn the wheel.");
            ImGui::TextDisabled("%s",
                                std::format("Cancels in {:.0f} s",
                                            std::ceil(kCaptureTimeout - (ImGui::GetTime() - st.captureStart)))
                                    .c_str());
            if (!st.message.empty() && ImGui::GetTime() < st.messageUntil)
                ImGui::TextColored({1.0f, 0.6f, 0.4f, 1.0f}, "%s", st.message.c_str());
            ImGui::Spacing();
            bool hovered = false;
            if (ImGui::Button("Clear")) {
                setSlotSource(settings, st.slot, {});
                changed = true;
                finish();
            }
            hovered |= ImGui::IsItemHovered();
            ImGui::SameLine();
            if (ImGui::Button("Cancel"))
                finish();
            hovered |= ImGui::IsItemHovered();
            st.popupButtonHovered = hovered;
        }
    } else {
        ImGui::Text("%s", std::format("{} is already bound to {} ({}).", sourceLabel(st.pending),
                                      controlLabel(st.duplicateOf.control), columnName(st.duplicateOf.column))
                              .c_str());
        ImGui::Text("%s", std::format("Use it for {} instead?", control).c_str());
        ImGui::Spacing();
        if (ImGui::Button("Use it here")) {
            Rebinder r(settings);
            r.capture(st.slot, st.pending);
            r.forceAssign(st.slot);
            changed = true;
            finish();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
            finish();
    }
    ImGui::EndPopup();
    return changed;
}

// --- The page ---------------------------------------------------------------------------------------

std::string portName(int port) {
    return port < 0 ? std::string("None") : std::format("Port {}", port + 1);
}

bool portCombo(const char* id, int& port) {
    bool changed = false;
    if (ImGui::BeginCombo(id, portName(port).c_str())) {
        for (int p = -1; p < kPortCount; ++p) {
            if (ImGui::Selectable(portName(p).c_str(), p == port)) {
                changed = p != port;
                port = p;
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

bool drawDevices(Pads& pads, platform::Input& in) {
    bool changed = false;
    ControlSettings& s = pads.settings();
    ImGui::SeparatorText("Ports");
    ImGui::TextDisabled("Which devices act as the controller in each of the Xbox's four ports.");
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8.0f);
    changed |= portCombo("Keyboard and mouse##kbport", s.keyboardPort);
    const auto& list = in.gamepads();
    const auto& ports = pads.gamepadPorts();
    if (list.empty())
        ImGui::TextDisabled("No gamepad connected.");
    for (std::size_t i = 0; i < list.size(); ++i) {
        const auto& pad = list[i];
        ImGui::PushID(static_cast<int>(pad.id));
        const std::string key = padKey(list, i);
        const auto assigned = s.assignedPort(key);
        const int now = i < ports.size() ? ports[i] : -1;
        const std::string current =
            assigned ? portName(*assigned) : std::format("Automatic ({})", portName(now));
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8.0f);
        if (ImGui::BeginCombo("##padport", current.c_str())) {
            if (ImGui::Selectable("Automatic", !assigned)) {
                s.assignPort(key, std::nullopt);
                changed = true;
            }
            for (int p = -1; p < kPortCount; ++p) {
                if (ImGui::Selectable(portName(p).c_str(), assigned && *assigned == p)) {
                    s.assignPort(key, p);
                    changed = true;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        ImGui::TextUnformatted(pad.name.c_str());
        if (pad.hasRumble) {
            ImGui::SameLine();
            if (ImGui::SmallButton("Test vibration"))
                in.rumbleGamepad(i, 0.6f, 0.6f, 400);
        }
        ImGui::PopID();
    }
    ImGui::SeparatorText("Mouse");
    ImGui::TextDisabled("While a mission is played the game captures the mouse; Escape pauses and frees it.");
    int aim = static_cast<int>(s.mouse.aim);
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0f);
    if (ImGui::Combo("Mouse aim", &aim, "Direct\0As the right stick\0")) {
        s.mouse.aim = static_cast<MouseAimMode>(aim);
        changed = true;
    }
    const bool direct = s.mouse.aim == MouseAimMode::Direct;
    ImGui::TextDisabled(direct ? "The mouse turns the torso and the view by its motion (OpenMA)."
                               : "The mouse's speed deflects the right stick, as the original read a stick.");
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0f);
    changed |= ImGui::SliderFloat("Sensitivity", &s.mouse.sensitivity, 0.1f, 10.0f, "%.2f",
                                  ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0f);
    changed |= ImGui::SliderFloat("Left and right", &s.mouse.scaleX, 0.1f, 4.0f, "x %.2f",
                                  ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0f);
    changed |= ImGui::SliderFloat("Up and down", &s.mouse.scaleY, 0.1f, 4.0f, "x %.2f",
                                  ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
    if (direct) {
        int look = static_cast<int>(s.mouse.lookY);
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0f);
        if (ImGui::Combo("Mouse forward", &look, "Looks up\0Looks down\0As the game's Invert Y\0")) {
            s.mouse.lookY = static_cast<MouseLookY>(look);
            changed = true;
        }
        changed |= ImGui::Checkbox("Aim slow-down over targets", &s.mouse.slowDown);
    } else {
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0f);
        changed |= ImGui::SliderFloat("Smoothing", &s.mouse.smoothing, 0.0f, 0.25f, "%.2f s",
                                      ImGuiSliderFlags_AlwaysClamp);
        changed |= ImGui::Checkbox("Invert mouse Y", &s.mouse.invertY);
    }
    changed |= ImGui::Checkbox("Raw mouse input", &s.mouse.rawInput);
    ImGui::SeparatorText("Vibration");
    changed |= ImGui::Checkbox("Vibration on gamepads", &s.vibration);
    ImGui::TextDisabled("The game's own Vibration option (Controller Settings) applies as well.");
    return changed;
}

bool drawBindings(ControlsPageState& st, Pads& pads, platform::Input& in, std::optional<Control> hovered) {
    bool changed = false;
    ControlSettings& s = pads.settings();
    const platform::GamepadState* pad = firstPadOn(pads, in, st.viewPort);
    const ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH |
                                  ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp;
    const float height =
        std::max(ImGui::GetContentRegionAvail().y, ImGui::GetFrameHeightWithSpacing() * 8.0f);
    if (!ImGui::BeginTable("##bindings", 5, flags, {0.0f, height}))
        return false;
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("Control", ImGuiTableColumnFlags_WidthStretch, 1.1f);
    ImGui::TableSetupColumn("In the game (default scheme)", ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableSetupColumn("Key or mouse", ImGuiTableColumnFlags_WidthStretch, 1.0f);
    ImGui::TableSetupColumn("Alternate", ImGuiTableColumnFlags_WidthStretch, 1.0f);
    ImGui::TableSetupColumn("Gamepad", ImGuiTableColumnFlags_WidthStretch, 1.0f);
    ImGui::TableHeadersRow();
    for (std::size_t i = 0; i < kControlCount; ++i) {
        const auto c = static_cast<Control>(i);
        ImGui::TableNextRow();
        const bool hot = (hovered && sameStick(*hovered, c)) || (st.selected && sameStick(*st.selected, c));
        if (hot)
            ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg1, rgba(120, 90, 30, 110));
        if (st.scrollTo && *st.scrollTo == c) {
            ImGui::SetScrollHereY(0.3f);
            st.scrollTo.reset();
        }
        ImGui::TableSetColumnIndex(0);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(controlLabel(c));
        ImGui::TableSetColumnIndex(1);
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%s", controlAction(c));
        for (int column = 0; column <= kPadColumn; ++column) {
            ImGui::TableSetColumnIndex(column + 2);
            const BindingSlot slot{c, column};
            if (!slotExists(slot)) {
                ImGui::AlignTextToFramePadding();
                ImGui::TextDisabled("%s", c <= Control::LeftStickRight ? "left stick" : "right stick");
                continue;
            }
            const std::string label =
                std::format("{}##b{}_{}", sourceLabel(slotSource(s, slot), pad), i, column);
            if (ImGui::Button(label.c_str(), {-FLT_MIN, 0.0f}))
                beginCapture(st, in, slot);
            if (ImGui::IsItemClicked(ImGuiMouseButton_Right) && !slotSource(s, slot).none()) {
                setSlotSource(s, slot, {});
                changed = true;
            }
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
                ImGui::SetTooltip("Click to change, right-click to clear.");
        }
    }
    ImGui::EndTable();
    return changed;
}

} // namespace

void drawControlsPage(ControlsPageState& st, Pads& pads, platform::Input& input) {
    bool changed = false;
    ControlSettings& s = pads.settings();
    if (st.viewPort < 0 || st.viewPort >= kPortCount)
        st.viewPort = s.keyboardPort >= 0 ? s.keyboardPort : 0;

    // Top row: which port the drawing shows, and the reset.
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Show");
    for (int p = 0; p < kPortCount; ++p) {
        ImGui::SameLine();
        const std::string label = std::format("Port {}{}", p + 1, pads.port(p).connected ? "" : " (empty)");
        if (ImGui::RadioButton(label.c_str(), st.viewPort == p))
            st.viewPort = p;
    }
    ImGui::SameLine();
    const float resetWidth =
        ImGui::CalcTextSize("Reset to defaults").x + ImGui::GetStyle().FramePadding.x * 2.0f;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() +
                         std::max(0.0f, ImGui::GetContentRegionAvail().x - resetWidth));
    if (ImGui::Button("Reset to defaults")) {
        s.resetAll();
        changed = true;
    }

    // The drawing on the left, the devices on the right.
    const float avail = ImGui::GetContentRegionAvail().x;
    const float drawWidth = std::min(avail * 0.5f, ImGui::GetFontSize() * 26.0f);
    const float scale = drawWidth / kDesignWidth;
    std::optional<Control> hovered;
    ImGui::BeginGroup();
    {
        const ImVec2 origin = ImGui::GetCursorScreenPos();
        ImGui::InvisibleButton("##controller", {drawWidth, kDesignHeight * scale});
        if (ImGui::IsItemHovered()) {
            const ImVec2 m = ImGui::GetIO().MousePos;
            hovered = elementAt({(m.x - origin.x) / scale, (m.y - origin.y) / scale});
        }
        if (hovered && ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
            st.selected = hovered;
            st.scrollTo = hovered;
        }
        const XInputPort& port = pads.port(st.viewPort);
        drawController(origin, scale, port.gamepad, port.connected, hovered, st.selected);
        if (hovered) {
            const platform::GamepadState* pad = firstPadOn(pads, input, st.viewPort);
            ImGui::BeginTooltip();
            ImGui::TextUnformatted(controlLabel(*hovered));
            ImGui::TextDisabled("%s", controlAction(*hovered));
            for (int column = 0; column <= kPadColumn; ++column) {
                const BindingSlot slot{*hovered, column};
                if (slotExists(slot) && !slotSource(s, slot).none())
                    ImGui::Text(
                        "%s", std::format("{}: {}", columnName(column), sourceLabel(slotSource(s, slot), pad))
                                  .c_str());
            }
            ImGui::EndTooltip();
        }
        if (!port.connected)
            ImGui::TextDisabled("%s",
                                std::format("Nothing is plugged into port {}.", st.viewPort + 1).c_str());
    }
    ImGui::EndGroup();
    ImGui::SameLine(0.0f, ImGui::GetStyle().ItemSpacing.x * 3.0f);
    ImGui::BeginGroup();
    changed |= drawDevices(pads, input);
    ImGui::EndGroup();

    ImGui::SeparatorText("Bindings");
    ImGui::TextDisabled(
        "Which key, mouse button or gamepad button presses each control of the Xbox controller. "
        "What the controls do is the game's own choice (its Controller Settings).");
    changed |= drawBindings(st, pads, input, hovered);
    changed |= drawCapturePopup(st, pads, input);
    if (changed)
        st.changed = true;
}

} // namespace ma::input
