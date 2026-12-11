// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "app/Context.h"

#include "core/Log.h"
#include "core/StringUtil.h"
#include "engine/render/EmbeddedPrograms.h"
#include "xgfx/Xbe.h"

#include <memory>
#include <string>
#include <utility>

namespace ma::app {

void Context::useGameSource(GameSource source) {
    disc.clear();
    std::string error;
    if (!vfs::mountGameSource(disc, source, &error))
        log::error("game data: {}", error);
    gameSource = std::move(source);
    // The executable the source was identified by, read as data: the
    // engine reads the vertex programs and pixel shaders the original embeds
    // from it (engine/render/EmbeddedPrograms.h). Without it they are all
    // missing: the terrain's DETAIL_BLENDED material draws without its pixel
    // shader (black) and the particles without their vertex program.
    std::shared_ptr<const xgfx::XbeImage> executable;
    if (!gameSource->identityFile.empty()) {
        if (auto bytes = disc.readAll(gameSource->identityFile)) {
            if (auto image = xgfx::XbeImage::parse(std::move(*bytes), &error))
                executable = std::make_shared<const xgfx::XbeImage>(std::move(*image));
            else
                log::error("game data: {} cannot be read: {}", gameSource->identityFile, error);
        } else {
            log::error("game data: {} cannot be read", gameSource->identityFile);
        }
    }
    engine::setGameExecutable(std::move(executable));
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
