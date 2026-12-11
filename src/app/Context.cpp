// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "app/Context.h"

#include "core/Log.h"
#include "core/StringUtil.h"
#include "engine/render/EmbeddedPrograms.h"
#include "xgfx/Xbe.h"

namespace ma::app {

void Context::useGameSource(GameSource source) {
    disc.clear();
    std::string error;
    if (!vfs::mountGameSource(disc, source, &error))
        log::error("game data: {}", error);
    // The programs the original's renderer finds in its own .data (the
    // particles' and shadows' vertex programs, the terrain's pixel shaders)
    // are read from the source's executable (GameData.h); without it those
    // draws have neither.
    auto xbe = readGameExecutable(disc, source, &error);
    if (!xbe)
        log::error("game data: {}: the game's vertex programs and pixel shaders are missing", error);
    engine::setGameExecutable(std::move(xbe));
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
