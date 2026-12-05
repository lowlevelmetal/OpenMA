// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
// First-run setup: choose where the original game data comes from.
#include "app/GameData.h"
#include "app/Screens.h"
#include "core/Log.h"
#include "core/StringUtil.h"
#include "platform/Dialogs.h"

#include <imgui.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <future>

namespace ma::app {
namespace {

class SetupScreen final : public Screen {
public:
    explicit SetupScreen(Context& ctx) {
        const std::string current = configuredGameSource(ctx.settings);
        if (!current.empty())
            setPath(current);
        m_suggestions = std::async(std::launch::async, [] { return suggestGameSources(); });
    }

    void update(Context& ctx, double) override {
        pollBackgroundWork();

        const ImGuiViewport* vp = ImGui::GetMainViewport();
        const float scale = ctx.window().displayScale();
        ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Always, {0.5f, 0.5f});
        ImGui::SetNextWindowSize({std::min(720.0f * scale, vp->Size.x - 20), 0});
        ImGui::Begin("OpenMA setup", nullptr,
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                         ImGuiWindowFlags_NoSavedSettings);

        ImGui::TextWrapped("OpenMA plays MechAssault using the files from your own copy of the game. "
                           "Point it at the Xbox disc image (.iso) or at a folder holding the disc's files "
                           "(default.xbe, Common.mgf, ...). Nothing there is modified.");
        ImGui::Spacing();

        drawSuggestions();
        ImGui::Spacing();
        ImGui::SeparatorText("Location");
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputTextWithHint("##path", "Path to the disc image or a folder of the disc's files",
                                     m_pathBuf, sizeof(m_pathBuf), ImGuiInputTextFlags_EnterReturnsTrue))
            setPath(m_pathBuf);
        if (ImGui::IsItemDeactivatedAfterEdit())
            setPath(m_pathBuf);
        if (ImGui::Button("Browse for disc image...")) {
            static const platform::FileFilter filters[] = {{"Xbox disc images", "iso;xiso"},
                                                           {"All files", "*"}};
            platform::openFileDialog(&ctx.window(), filters, startDir(),
                                     [this, alive = std::weak_ptr(m_alive)](auto path) {
                                         if (path && alive.lock())
                                             setPath(str::fromPath(*path));
                                     });
        }
        ImGui::SameLine();
        if (ImGui::Button("Browse for folder...")) {
            platform::openFolderDialog(&ctx.window(), startDir(),
                                       [this, alive = std::weak_ptr(m_alive)](auto path) {
                                           if (path && alive.lock())
                                               setPath(str::fromPath(*path));
                                       });
        }

        ImGui::Spacing();
        drawStatus();

        ImGui::Spacing();
        ImGui::Separator();
        const bool ready = m_check && m_check->ok && !m_checking.valid();
        ImGui::BeginDisabled(!ready);
        if (ImGui::Button("Continue", {140 * scale, 0}))
            finish(ctx);
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Quit", {100 * scale, 0}))
            ctx.quit = true;
        ImGui::End();
    }

    void drawOverlay(Context& ctx) override {
        // Dark backdrop in the 640x480 space, behind the dialog.
        auto& ov = *ctx.overlay;
        ov.begin(ctx.display.uiScale);
        const auto& l = ov.layout();
        ov.rect(l.left, l.top, l.right - l.left, l.bottom - l.top, render::packColor(12, 16, 14));
        ov.rect(l.left, 330, l.right - l.left, 150, render::packColor(36, 44, 30));
        ov.end();
    }

private:
    void setPath(std::string path) {
        if (path == m_checkedPath && (m_check || m_checking.valid()))
            return;
        std::snprintf(m_pathBuf, sizeof(m_pathBuf), "%s", path.c_str());
        m_checkedPath = path;
        m_check.reset();
        m_error.clear();
        if (path.empty())
            return;
        m_checking = std::async(std::launch::async, [path] { return checkGameSource(str::toPath(path)); });
    }

    std::filesystem::path startDir() const {
        if (const char* home = std::getenv("HOME"))
            return home;
        if (const char* profile = std::getenv("USERPROFILE"))
            return profile;
        return {};
    }

    void pollBackgroundWork() {
        auto ready = [](auto& f) {
            return f.valid() && f.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
        };
        if (ready(m_suggestions)) {
            m_found = m_suggestions.get();
            if (m_checkedPath.empty() && !m_found.empty())
                setPath(str::fromPath(m_found.front()));
        }
        if (ready(m_checking))
            m_check = m_checking.get();
    }

    void drawSuggestions() {
        ImGui::SeparatorText("Found on this computer");
        if (m_suggestions.valid()) {
            ImGui::TextDisabled("Searching for disc images and game folders...");
            return;
        }
        if (m_found.empty()) {
            ImGui::TextDisabled("Nothing found automatically. Use Browse below.");
            return;
        }
        for (const auto& p : m_found) {
            const std::string label = str::fromPath(p);
            if (ImGui::Selectable(label.c_str(), label == m_checkedPath))
                setPath(label);
        }
    }

    void drawStatus() {
        if (m_checking.valid()) {
            ImGui::TextDisabled("Checking...");
        } else if (m_check) {
            const ImVec4 colour = m_check->ok ? ImVec4(0.5f, 0.9f, 0.5f, 1) : ImVec4(1.0f, 0.55f, 0.45f, 1);
            ImGui::PushStyleColor(ImGuiCol_Text, colour);
            ImGui::TextWrapped("%s", m_check->message.c_str());
            ImGui::PopStyleColor();
        }
        if (!m_error.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.55f, 0.45f, 1));
            ImGui::TextWrapped("%s", m_error.c_str());
            ImGui::PopStyleColor();
        }
    }

    void finish(Context& ctx) {
        auto check = checkGameSource(str::toPath(m_checkedPath));
        if (!check.ok) {
            m_error = check.message;
            return;
        }
        log::info("setup: using {}", check.source->describe());
        ctx.useGameSource(std::move(*check.source));
        ctx.settings.gameSource = m_checkedPath;
        ctx.saveSettings();
        ctx.nextScreen = makeGameScreen(ctx);
    }

    // Dialog callbacks may arrive after this screen is gone; they hold a weak
    // reference to this token and do nothing once it has expired.
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
    char m_pathBuf[1024] = {};
    std::string m_checkedPath;
    std::future<std::vector<std::filesystem::path>> m_suggestions;
    std::vector<std::filesystem::path> m_found;
    std::future<SourceCheck> m_checking;
    std::optional<SourceCheck> m_check;
    std::string m_error;
};

} // namespace

std::unique_ptr<Screen> makeSetupScreen(Context& ctx) {
    return std::make_unique<SetupScreen>(ctx);
}

} // namespace ma::app
