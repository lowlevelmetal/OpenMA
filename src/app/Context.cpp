// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "app/Context.h"

#include "core/Log.h"
#include "core/StringUtil.h"

namespace ma::app {

void Context::useGameSource(GameSource source) {
    disc.clear();
    std::string error;
    if (!vfs::mountGameSource(disc, source, &error))
        log::error("game data: {}", error);
    gameSource = std::move(source);
}

void Context::saveSettings() {
    display.save(settings.ini);
    pads.saveSettings(settings.ini);
    audio.save(settings.ini);
    game.save(settings.ini);
    advanced.save(settings.ini);
    if (showFps || settings.ini.get("Display", "ShowFps"))
        settings.ini.setBool("Display", "ShowFps", showFps);
    if (!settings.save(settingsPath))
        log::warn("settings: cannot write {}", str::fromPath(settingsPath));
}

} // namespace ma::app
