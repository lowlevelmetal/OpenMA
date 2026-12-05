// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

#include "core/Ini.h"

#include <filesystem>
#include <string>

namespace ma::app {

// User settings, persisted to <userConfigDir>/openma.ini. Sections owned by
// other subsystems (e.g. [Display], later [Controls] and [Audio]) are kept in
// `ini` and read/written by those subsystems with their own load(ini) /
// save(ini), so unknown keys and sections survive a load/save round trip.
struct Settings {
    // [GameData]
    std::string gameSource; // the disc image, or a folder holding the disc's files

    IniFile ini;

    // Loads `path`, falling back to defaults for anything missing.
    void load(const std::filesystem::path& path);
    bool save(const std::filesystem::path& path);

    static std::filesystem::path defaultPath();
};

// An installer may write "<install dir>/openma-install.ini" with the game
// data source the user picked; it is used when the per-user settings have
// no source yet.
std::filesystem::path installDefaultsPath();
std::string installDefaultGameSource();

} // namespace ma::app
