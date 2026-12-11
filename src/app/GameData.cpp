// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "app/GameData.h"

#include "app/Settings.h"
#include "engine/render/EmbeddedPrograms.h"
#include "vfs/Vfs.h"
#include "xgfx/Xbe.h"

#include <format>
#include <memory>
#include <utility>

namespace ma::app {

std::string configuredGameSource(const Settings& settings) {
    if (!settings.gameSource.empty())
        return settings.gameSource;
    return installDefaultGameSource();
}

bool useGameExecutable(const vfs::Vfs& disc, const GameSource& source, std::string* error) {
    engine::setGameExecutable(nullptr);
    if (source.identityFile.empty()) {
        if (error)
            *error = "the game source has no executable";
        return false;
    }
    auto bytes = disc.readAll(source.identityFile);
    if (!bytes) {
        if (error)
            *error = std::format("{} cannot be read", source.identityFile);
        return false;
    }
    std::string why;
    auto xbe = xgfx::XbeImage::parse(std::move(*bytes), &why);
    if (!xbe) {
        if (error)
            *error = std::format("{}: {}", source.identityFile, why);
        return false;
    }
    engine::setGameExecutable(std::make_shared<const xgfx::XbeImage>(std::move(*xbe)));
    return true;
}

} // namespace ma::app
