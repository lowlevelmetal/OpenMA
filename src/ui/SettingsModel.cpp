// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
// Display changes are applied between frames as OpenMM2's F2 panel's changeDisplay does.
#include "ui/SettingsModel.h"

#include "core/Ini.h"
#include "core/Log.h"
#include "input/Pads.h"
#include "render/Device.h"
#include "render/Renderer.h"
#include "ui/SettingsPages.h"

#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_stdinc.h>

#include <format>
#include <utility>

namespace ma::ui {
namespace {

// A section's settings as openma.ini would keep them (the structs without a comparison of their own).
template <class T>
std::string savedText(const T& settings) {
    IniFile ini;
    settings.save(ini);
    return ini.serialize();
}

} // namespace

const char* settingsPageName(SettingsPage page) {
    switch (page) {
    case SettingsPage::Video:
        return "Video";
    case SettingsPage::Controls:
        return "Keyboard & mouse";
    case SettingsPage::KeyBindings:
        return "Key bindings";
    case SettingsPage::Advanced:
        return "Advanced";
    }
    return "";
}

SettingsModel::SettingsModel(SettingsContext context)
    : m_ctx(std::move(context)), m_startDisplay(m_ctx.display), m_startAudio(m_ctx.audio),
      m_capture(m_ctx.pads != nullptr ? &m_ctx.pads->settings() : nullptr) {}

SettingsModel::~SettingsModel() = default;

OptionList SettingsModel::page(SettingsPage page, bool inGame) {
    switch (page) {
    case SettingsPage::Video:
        return videoPage(*this);
    case SettingsPage::Controls:
        return controlsPage(*this);
    case SettingsPage::KeyBindings:
        return keyBindingsPage(*this);
    case SettingsPage::Advanced:
        return advancedPage(*this, inGame);
    }
    return {};
}

SettingsSnapshot SettingsModel::snapshot() const {
    SettingsSnapshot s;
    s.display = m_ctx.display;
    s.audio = m_ctx.audio;
    s.game = m_ctx.game;
    s.advanced = m_ctx.advanced;
    if (m_ctx.pads != nullptr)
        s.controls = m_ctx.pads->settings();
    s.showFps = m_ctx.showFps;
    return s;
}

void SettingsModel::restore(const SettingsSnapshot& s) {
    m_capture.cancel();
    if (savedText(m_ctx.display) != savedText(s.display))
        changeDisplay([&s](render::DisplaySettings& d) { d = s.display; });
    if (!(m_ctx.audio == s.audio) || !(m_ctx.game == s.game) || !(m_ctx.advanced == s.advanced) ||
        m_ctx.showFps != s.showFps)
        markChanged();
    m_ctx.audio = s.audio;
    m_ctx.game = s.game;
    if (m_ctx.advanced.logLevel != s.advanced.logLevel)
        log::setLevel(s.advanced.logLevel);
    m_ctx.advanced = s.advanced;
    m_ctx.showFps = s.showFps;
    if (m_ctx.pads != nullptr) {
        if (savedText(m_ctx.pads->settings()) != savedText(s.controls))
            markChanged();
        m_ctx.pads->settings() = s.controls;
    }
    saveIfChanged();
}

void SettingsModel::saveIfChanged() {
    if (!m_dirty)
        return;
    m_dirty = false;
    if (m_ctx.save)
        m_ctx.save();
}

void SettingsModel::changeDisplay(const std::function<void(render::DisplaySettings&)>& change) {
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

void SettingsModel::applyDisplay(const render::DisplaySettings& old) {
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

std::vector<std::string> audioOutputDevices() {
    std::vector<std::string> out;
    if (!SDL_WasInit(SDL_INIT_AUDIO) && !SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        log::warn("settings: cannot list the audio devices: {}", SDL_GetError());
        return out;
    }
    int count = 0;
    SDL_AudioDeviceID* ids = SDL_GetAudioPlaybackDevices(&count);
    for (int i = 0; ids && i < count; ++i)
        if (const char* name = SDL_GetAudioDeviceName(ids[i]))
            out.emplace_back(name);
    SDL_free(ids);
    return out;
}

} // namespace ma::ui
