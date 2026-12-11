// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "app/GameData.h"

#include "app/Settings.h"
#include "vfs/Vfs.h"
#include "xgfx/Xbe.h"

#include <utility>

namespace ma::app {

std::string configuredGameSource(const Settings& settings) {
    if (!settings.gameSource.empty())
        return settings.gameSource;
    return installDefaultGameSource();
}

std::shared_ptr<const xgfx::XbeImage> readGameExecutable(const vfs::Vfs& disc, const GameSource& source,
                                                         std::string* error) {
    if (source.identityFile.empty()) {
        if (error)
            *error = "the game source has no executable (default.bak or default.xbe)";
        return nullptr;
    }
    auto bytes = disc.readAll(source.identityFile);
    if (!bytes) {
        if (error)
            *error = source.identityFile + " cannot be read";
        return nullptr;
    }
    std::string parseError;
    auto xbe = xgfx::XbeImage::parse(std::move(*bytes), &parseError);
    if (!xbe) {
        if (error)
            *error = source.identityFile + ": " + parseError;
        return nullptr;
    }
    return std::make_shared<const xgfx::XbeImage>(std::move(*xbe));
}

} // namespace ma::app
