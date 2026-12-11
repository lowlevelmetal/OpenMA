// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "ui/DebugOverlays.h"

#include "platform/Input.h"
#include "render/Device.h"
#include "render/Renderer.h"
#include "ui/SettingsModel.h"

#include <imgui.h>

#include <algorithm>
#include <numeric>

namespace ma::ui {

void DebugOverlays::draw(const SettingsContext& ctx) {
    const float dt = ImGui::GetIO().DeltaTime;
    m_frameTimes.push_back(dt * 1000.0f);
    if (m_frameTimes.size() > 240)
        m_frameTimes.erase(m_frameTimes.begin(),
                           m_frameTimes.begin() + static_cast<long>(m_frameTimes.size() - 240));
    const settings::Advanced& a = ctx.advanced;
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
    if (a.overlayRenderer && ctx.renderer.device) {
        place();
        ImGui::Begin("Renderer", nullptr, kFlags);
        render::Device& dev = *ctx.renderer.device;
        const render::DeviceInfo& info = dev.info();
        const render::FrameStats& st = dev.stats();
        const render::DisplaySettings& d = ctx.display;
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
    if (a.overlayInput && ctx.input) {
        place();
        ImGui::Begin("Gamepads", nullptr, kFlags);
        const auto& pads = ctx.input->gamepads();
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
