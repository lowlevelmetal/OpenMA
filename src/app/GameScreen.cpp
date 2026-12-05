// The game screen: where the ported original runs.
//
// PLACEHOLDER: the original's main loop (local/re/maps/boot.md: the timer
// tick, the input poll, the game's Update and post-update/render passes,
// present) is ported into the game module and driven from here, one
// original frame per update()/drawScene()/drawOverlay(). Until then the
// screen clears the window and shows "OpenMA" with ImGui.
#include "app/Screens.h"
#include "core/StringUtil.h"
#include "core/Version.h"

#include <imgui.h>

#include <format>

namespace ma::app {
namespace {

class GameScreen final : public Screen {
public:
    explicit GameScreen(Context& ctx) {
        if (ctx.gameSource)
            m_source = ctx.gameSource->describe();
    }

    void update(Context& ctx, double) override {
        // TODO(game): the original's frame runs here, and not while ctx.gamePaused is set (the settings page
        // is open, or another window has the focus with [Game] PauseInBackground).
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Always, {0.5f, 0.5f});
        ImGui::Begin("##openma", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                         ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoNav);
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 2.0f);
        ImGui::TextUnformatted("OpenMA");
        ImGui::PopFont();
        ImGui::TextDisabled("%s", std::format("version {}", kProjectVersion).c_str());
        if (!m_source.empty())
            ImGui::TextDisabled("%s", m_source.c_str());
        ImGui::End();
        (void)ctx;
    }

    bool usesScene() const override { return true; }

    void drawScene(Context& ctx) override {
        render::ClearValues clear;
        clear.color = {0.0f, 0.0f, 0.0f, 1.0f};
        ctx.device().beginScene(clear);
        ctx.device().endScene();
    }

private:
    std::string m_source;
};

} // namespace

std::unique_ptr<Screen> makeGameScreen(Context& ctx) {
    return std::make_unique<GameScreen>(ctx);
}

} // namespace ma::app
