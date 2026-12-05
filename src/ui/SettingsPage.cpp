// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
// The page's window follows OpenMM2's F2 enhancements panel (RaceScreen): its size and scale for the screen,
// a reset per tab, the help line of the current row and the keys under it; display changes are applied
// between frames as the panel's changeDisplay does.
#include "ui/SettingsPage.h"

#include "core/Log.h"
#include "core/StringUtil.h"
#include "platform/Input.h"
#include "render/Device.h"
#include "render/Renderer.h"

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <format>
#include <numeric>

namespace ma::ui {

void TabContext::changed() {
    page.markChanged();
}

void TabContext::changeDisplay(const std::function<void(render::DisplaySettings&)>& change) {
    page.changeDisplay(change);
}

SettingsPage::SettingsPage(SettingsContext context)
    : m_ctx(std::move(context)), m_startDisplay(m_ctx.display), m_startAudio(m_ctx.audio) {}

SettingsPage::~SettingsPage() = default;

void SettingsPage::addTab(std::string name, int order, DrawTab draw, bool resettable) {
    for (Tab& t : m_tabs) {
        if (t.name == name) {
            t.order = order;
            t.draw = std::move(draw);
            t.resettable = resettable;
            sortTabs();
            return;
        }
    }
    m_tabs.push_back({std::move(name), order, m_added++, std::move(draw), resettable});
    sortTabs();
}

bool SettingsPage::removeTab(std::string_view name) {
    return std::erase_if(m_tabs, [&](const Tab& t) { return t.name == name; }) > 0;
}

std::vector<std::string> SettingsPage::tabNames() const {
    std::vector<std::string> names;
    for (const Tab& t : m_tabs)
        names.push_back(t.name);
    return names;
}

void SettingsPage::sortTabs() {
    std::ranges::sort(m_tabs, [](const Tab& a, const Tab& b) {
        return a.order != b.order ? a.order < b.order : a.added < b.added;
    });
}

void SettingsPage::open(std::string_view tab) {
    m_open = true;
    m_justOpened = true;
    m_appearedTab.clear();
    if (tab.empty())
        return;
    for (const Tab& t : m_tabs)
        if (str::iequals(t.name, tab))
            m_selectRequest = t.name;
    if (const auto n = str::parseInt(tab); n && *n >= 1 && *n <= static_cast<long long>(m_tabs.size()))
        m_selectRequest = m_tabs[static_cast<std::size_t>(*n - 1)].name;
}

bool SettingsPage::toggleRequested(const platform::Input& input, bool screenBindsF2) {
    if (input.keyPressed(platform::Key::F2) && !screenBindsF2)
        return true;
    return std::ranges::any_of(input.gamepads(), [](const platform::GamepadState& p) {
        return p.pressed.test(static_cast<std::size_t>(platform::GamepadButton::Guide));
    });
}

void SettingsPage::close() {
    m_open = false;
    saveIfChanged();
}

void SettingsPage::saveIfChanged() {
    if (!m_dirty)
        return;
    m_dirty = false;
    if (m_ctx.save)
        m_ctx.save();
}

void SettingsPage::changeDisplay(const std::function<void(render::DisplaySettings&)>& change) {
    render::DisplaySettings next = m_ctx.display;
    change(next);
    next.sanitize();
    // OpenMA (as OpenMM2's panel): the device takes the change between frames, outside any render pass. The
    // changes of one frame go together, from the settings in force before the first of them.
    if (!m_displayQueued) {
        m_displayQueued = true;
        const render::DisplaySettings old = m_ctx.display;
        m_ctx.afterFrame.push_back([this, old] {
            m_displayQueued = false;
            applyDisplay(old);
        });
    }
    m_ctx.display = next;
    markChanged();
}

void SettingsPage::applyDisplay(const render::DisplaySettings& old) {
    render::Renderer& r = m_ctx.renderer;
    if (!r.device || !r.window)
        return;
    const render::DisplaySettings next = m_ctx.display;
    // The validation layers are chosen for the next start: the running device keeps what it has.
    render::DisplaySettings current = old;
    current.validation = next.validation;
    if (render::applyDisplaySettings(r, current, next))
        return;
    // Another backend: a new renderer, made from every setting, when the app can let go of the device now.
    if (m_ctx.replaceRenderer && m_ctx.replaceRenderer(next) && r.device) {
        m_rendererWaits = false;
        m_startDisplay.validation = next.validation; // the new device was made with it
        const render::Backend now = r.device->backend();
        if (next.backend != render::Backend::Auto && now != next.backend)
            m_rendererNote =
                std::format("{} could not start; still drawing with {}. {}",
                            render::backendName(next.backend), render::backendName(now), r.fallbackReason);
        else
            m_rendererNote = std::format("Now drawing with {}.", r.device->info().apiVersion);
        log::info("settings: renderer replaced ({})", render::backendName(now));
    } else {
        m_rendererWaits = true;
        m_rendererNote = "The renderer changes at the next start.";
    }
}

void SettingsPage::draw() {
    const float dt = ImGui::GetIO().DeltaTime;
    m_frameTimes.push_back(dt * 1000.0f);
    if (m_frameTimes.size() > 240)
        m_frameTimes.erase(m_frameTimes.begin(),
                           m_frameTimes.begin() + static_cast<long>(m_frameTimes.size() - 240));
    if (m_open)
        drawWindow();
    drawOverlays();
    // Saved once the control is let go: a slider reports a change on every frame of a drag, and each save
    // writes the whole settings file (as OpenMM2's panel).
    if (m_dirty && !ImGui::IsAnyItemActive())
        saveIfChanged();
}

void SettingsPage::drawWindow() {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    // Scaled with the window as OpenMM2's panel (it was made for a 1080-line screen).
    const float sc = std::clamp(vp->Size.y / 1080.0f, 1.0f, 3.0f);
    const ImVec2 size{std::min(960.0f * sc, vp->Size.x - 16.0f), std::min(860.0f * sc, vp->Size.y - 16.0f)};
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Appearing, {0.5f, 0.5f});
    ImGui::SetNextWindowSize(size, ImGuiCond_Appearing);
    if (m_justOpened)
        ImGui::SetNextWindowFocus();
    pushPageStyle(sc);
    bool open = true;
    ImGui::Begin("OpenMA settings", &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);
    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * sc);
    m_rows.beginFrame(sc);
    const ImGuiStyle& style = ImGui::GetStyle();

    // The keys of the page itself: Escape or B closes it, LB/RB (Ctrl+Page Up/Down) change tabs. Not while a
    // control or a popup had them in the last frame (Escape and B first leave a slider being moved or close
    // a list, which ImGui does before the page runs).
    const bool focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
    const bool free = focused && !m_justOpened && !m_blockedLastFrame && !ImGui::IsAnyItemActive();
    if (free && (ImGui::IsKeyPressed(ImGuiKey_Escape, false) ||
                 ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false)))
        open = false;
    if (free && !m_tabs.empty()) {
        int step = 0;
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false) ||
            ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_PageUp))
            step = -1;
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false) ||
            ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_PageDown))
            step = 1;
        if (step != 0) {
            const int n = static_cast<int>(m_tabs.size());
            int at = 0;
            for (int i = 0; i < n; ++i)
                if (m_tabs[static_cast<std::size_t>(i)].name == m_current)
                    at = i;
            m_selectRequest = m_tabs[static_cast<std::size_t>((at + step + n) % n)].name;
        }
    }

    const float footer = ImGui::GetTextLineHeightWithSpacing() * 3.2f + style.ItemSpacing.y;
    if (ImGui::BeginTabBar("##tabs", ImGuiTabBarFlags_FittingPolicyScroll)) {
        for (Tab& tab : m_tabs) {
            const ImGuiTabItemFlags flags = m_selectRequest == tab.name ? ImGuiTabItemFlags_SetSelected : 0;
            if (!ImGui::BeginTabItem(tab.name.c_str(), nullptr, flags))
                continue;
            m_current = tab.name;
            const bool appeared = m_appearedTab != tab.name;
            m_appearedTab = tab.name;
            // The tab's name, and its reset on the right (OpenMM2's panel).
            bool reset = false;
            ImGui::AlignTextToFramePadding();
            ImGui::TextColored(kAccent, "%s", tab.name.c_str());
            if (tab.resettable) {
                const char* label = "Reset this tab";
                const float w = ImGui::CalcTextSize(label).x + 2.0f * style.FramePadding.x;
                ImGui::SameLine(ImGui::GetWindowWidth() - w - style.WindowPadding.x);
                reset = ImGui::SmallButton(label);
                if (ImGui::IsItemHovered() || (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible))
                    ImGui::SetItemTooltip(
                        "Every setting of this tab back to its default (the original's where "
                        "the original had one).");
            }
            const float height = std::max(80.0f * sc, ImGui::GetContentRegionAvail().y - footer);
            // NavFlattened: the keyboard and the gamepad move from the tabs into the rows and back.
            ImGui::BeginChild("##content", {0.0f, height},
                              ImGuiChildFlags_Borders | ImGuiChildFlags_NavFlattened);
            TabContext t{*this, m_ctx, m_rows, reset, appeared};
            if (tab.draw)
                tab.draw(t);
            if (reset)
                markChanged();
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    m_selectRequest.clear();

    // The help of the current row, then the keys.
    const std::string& help = m_rows.help();
    if (help.empty())
        ImGui::TextDisabled(
            "Point at a setting, or move to it with the keyboard or a gamepad, to see what it does.");
    else
        ImGui::TextWrapped("%s", help.c_str());
    ImGui::SetCursorPosY(ImGui::GetWindowHeight() - ImGui::GetTextLineHeightWithSpacing() -
                         style.WindowPadding.y);
    ImGui::TextDisabled(
        "F2 / Guide: close   Esc / B: back   LB / RB: tabs   F10 frame rate   F11 full screen   "
        "F12 screenshot");
    {
        char fps[48];
        std::snprintf(fps, sizeof fps, "%.0f fps  %.1f ms", static_cast<double>(ImGui::GetIO().Framerate),
                      static_cast<double>(ImGui::GetIO().DeltaTime * 1000.0f));
        const float w = ImGui::CalcTextSize(fps).x;
        ImGui::SameLine(
            std::max(ImGui::GetCursorPosX() + 16.0f, ImGui::GetWindowWidth() - w - style.WindowPadding.x));
        ImGui::TextDisabled("%s", fps);
    }

    m_blockedLastFrame = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup) || ImGui::IsAnyItemActive();
    m_justOpened = false;
    ImGui::PopFont();
    ImGui::End();
    popPageStyle();
    if (!open)
        close();
}

void SettingsPage::drawOverlays() {
    const settings::Advanced& a = m_ctx.advanced;
    if (!a.overlayFrameTimes && !a.overlayRenderer && !a.overlayInput)
        return;
    constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_AlwaysAutoResize |
                                        ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav |
                                        ImGuiWindowFlags_NoSavedSettings;
    float y = 10.0f;
    auto place = [&y] {
        ImGui::SetNextWindowPos({10.0f, y}, ImGuiCond_Appearing);
        ImGui::SetNextWindowBgAlpha(0.65f);
    };
    auto below = [&y] { y += ImGui::GetWindowHeight() + 8.0f; };

    if (a.overlayFrameTimes && !m_frameTimes.empty()) {
        place();
        ImGui::Begin("Frame times", nullptr, kFlags);
        const float sum = std::accumulate(m_frameTimes.begin(), m_frameTimes.end(), 0.0f);
        const float avg = sum / static_cast<float>(m_frameTimes.size());
        const float worst = *std::ranges::max_element(m_frameTimes);
        ImGui::Text("average %.2f ms (%.0f fps)   worst %.2f ms", static_cast<double>(avg),
                    static_cast<double>(avg > 0.0f ? 1000.0f / avg : 0.0f), static_cast<double>(worst));
        ImGui::PlotLines("##times", m_frameTimes.data(), static_cast<int>(m_frameTimes.size()), 0, nullptr,
                         0.0f, std::max(40.0f, worst * 1.1f), {360.0f, 70.0f});
        below();
        ImGui::End();
    }
    if (a.overlayRenderer && m_ctx.renderer.device) {
        place();
        ImGui::Begin("Renderer", nullptr, kFlags);
        render::Device& dev = *m_ctx.renderer.device;
        const render::DeviceInfo& info = dev.info();
        const render::FrameStats& st = dev.stats();
        const render::DisplaySettings& d = m_ctx.display;
        ImGui::Text("%s  %s", render::backendName(info.backend), info.apiVersion.c_str());
        ImGui::Text("%s", info.deviceName.c_str());
        ImGui::Text("window %u x %u   3D %u x %u", dev.outputExtent().width, dev.outputExtent().height,
                    dev.sceneExtent().width, dev.sceneExtent().height);
        ImGui::Text("draws %u   pipelines %u   primitives %llu", st.drawCalls, st.pipelineBinds,
                    static_cast<unsigned long long>(st.primitives));
        ImGui::Text("transient %.1f KB   API errors %u", static_cast<double>(st.transientBytes) / 1024.0,
                    st.apiErrors);
        ImGui::Text("vsync %s   cap %d   MSAA %u   aniso %u   scale %.2f", render::vsyncModeName(d.vsync),
                    d.frameCap, d.msaa, d.anisotropy, static_cast<double>(d.renderScale));
        below();
        ImGui::End();
    }
    if (a.overlayInput && m_ctx.input) {
        place();
        ImGui::Begin("Gamepads", nullptr, kFlags);
        const auto& pads = m_ctx.input->gamepads();
        if (pads.empty())
            ImGui::TextDisabled("No gamepad connected.");
        static constexpr const char* kButtons[] = {"A",     "B",    "X",  "Y",  "Back", "Guide", "Start",
                                                   "LS",    "RS",   "LB", "RB", "Up",   "Down",  "Left",
                                                   "Right", "Misc", "P1", "P2", "P3",   "P4",    "Touch"};
        for (std::size_t i = 0; i < pads.size(); ++i) {
            const platform::GamepadState& p = pads[i];
            ImGui::Text("%zu: %s", i + 1, p.name.c_str());
            std::string held;
            for (std::size_t b = 0; b < std::size(kButtons) && b < p.buttons.size(); ++b)
                if (p.buttons.test(b))
                    held += std::string(held.empty() ? "" : " ") + kButtons[b];
            ImGui::Text("   L %+.2f %+.2f   R %+.2f %+.2f   LT %.2f  RT %.2f   %s",
                        static_cast<double>(p.axes[0]), static_cast<double>(p.axes[1]),
                        static_cast<double>(p.axes[2]), static_cast<double>(p.axes[3]),
                        static_cast<double>(p.axes[4]), static_cast<double>(p.axes[5]), held.c_str());
        }
        below();
        ImGui::End();
    }
}

} // namespace ma::ui
