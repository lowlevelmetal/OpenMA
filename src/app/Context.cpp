// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "app/Context.h"

#include "core/Log.h"
#include "core/StringUtil.h"
#include "engine/render/EmbeddedPrograms.h"
#include "xgfx/Xbe.h"

#include <memory>

namespace ma::app {

namespace {

// The executable the source was identified by (default.bak when the disc has
// it, else default.xbe), read from the mounted disc as data; null, and
// `error`, when it cannot be read.
std::shared_ptr<const xgfx::XbeImage> readGameExecutable(const vfs::Vfs& disc, const GameSource& source,
                                                         std::string* error) {
    if (source.identityFile.empty()) {
        *error = "the source has no executable";
        return nullptr;
    }
    auto bytes = disc.readAll(source.identityFile);
    if (!bytes) {
        *error = source.identityFile + " cannot be read";
        return nullptr;
    }
    auto xbe = xgfx::XbeImage::parse(std::move(*bytes), error);
    if (!xbe) {
        *error = source.identityFile + ": " + *error;
        return nullptr;
    }
    return std::make_shared<const xgfx::XbeImage>(std::move(*xbe));
}

} // namespace

void Context::useGameSource(GameSource source) {
    disc.clear();
    std::string error;
    if (!vfs::mountGameSource(disc, source, &error))
        log::error("game data: {}", error);
    // The vertex programs, declarations and pixel shaders the game's code
    // points at in its own .data are read from this executable
    // (engine/render/EmbeddedPrograms.h): without it the shadow volumes, the
    // particles, the detail-blended terrain and the other programmed draws
    // have no shader.
    auto xbe = readGameExecutable(disc, source, &error);
    if (!xbe)
        log::error("game data: {}; the game's vertex programs and pixel shaders are missing", error);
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
