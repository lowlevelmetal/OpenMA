// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "app/GameData.h"

#include "app/Settings.h"

namespace ma::app {

std::string configuredGameSource(const Settings& settings) {
    if (!settings.gameSource.empty())
        return settings.gameSource;
    return installDefaultGameSource();
}

} // namespace ma::app
