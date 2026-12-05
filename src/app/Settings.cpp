// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "app/Settings.h"

#include "core/Paths.h"

namespace ma::app {

void Settings::load(const std::filesystem::path& path) {
    *this = Settings{};
    ini.load(path);
    gameSource = ini.getString("GameData", "Source");
}

bool Settings::save(const std::filesystem::path& path) {
    ini.set("GameData", "Source", gameSource);
    return ini.save(path);
}

std::filesystem::path Settings::defaultPath() {
    return paths::userConfigDir() / "openma.ini";
}

std::filesystem::path installDefaultsPath() {
    return paths::executableDir() / "openma-install.ini";
}

std::string installDefaultGameSource() {
    IniFile ini;
    if (!ini.load(installDefaultsPath()))
        return {};
    return ini.getString("GameData", "Source");
}

} // namespace ma::app
