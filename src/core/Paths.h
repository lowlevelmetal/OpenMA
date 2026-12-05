// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

#include <filesystem>

namespace ma::paths {

// Directory containing the running executable.
std::filesystem::path executableDir();

// Per-user configuration directory (created on demand).
//   Windows: %APPDATA%\OpenMA
//   Linux:   $XDG_CONFIG_HOME/openma (default ~/.config/openma)
std::filesystem::path userConfigDir();

// Per-user data directory for saves, imported game data and logs (created on demand).
//   Windows: %LOCALAPPDATA%\OpenMA
//   Linux:   $XDG_DATA_HOME/openma (default ~/.local/share/openma)
std::filesystem::path userDataDir();

// When "portable.txt" exists next to the executable, config and data live
// next to the executable instead (USB-stick installs, development builds).
bool isPortable();

} // namespace ma::paths
