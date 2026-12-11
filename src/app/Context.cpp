// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "app/Context.h"

#include "core/Log.h"
#include "core/StringUtil.h"

#include <string>
#include <utility>

namespace ma::app {

void Context::useGameSource(GameSource source) {
    disc.clear();
    std::string error;
    if (!vfs::mountGameSource(disc, source, &error))
        log::error("game data: {}", error);
    // The executable the source was identified by, read as data: the
    // engine reads the vertex programs and pixel shaders the original embeds
    // from it (engine/render/EmbeddedPrograms.h). Without it they are all
    // missing: the terrain's DETAIL_BLENDED material draws without its pixel
    // shader (black) and the particles without their vertex program.
    if (!useGameExecutable(disc, source, &error))
        log::error("game data: the game's own vertex programs and pixel shaders are missing: {}", error);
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
