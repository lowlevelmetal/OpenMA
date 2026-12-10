// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

#include <optional>
#include <string>
#include <vector>

namespace ma::app {

struct CommandLine {
    enum class Action { Run, CheckSource, Version, Help };

    Action action = Action::Run;
    std::vector<std::string> actionArgs; // operands of --check-source

    bool forceSetup = false;               // --setup: show the game data setup even if configured
    std::optional<std::string> source;     // --source <path>: game data source for this run only
    std::optional<std::string> backend;    // --backend vulkan|opengl|auto
    std::optional<bool> fullscreen;        // --fullscreen / --windowed
    std::optional<int> width, height;      // --width / --height
    std::optional<std::string> logLevel;   // --log-level trace|debug|info|warn|error
    std::optional<std::string> logFile;    // --log-file <path>
    std::optional<std::string> configPath; // --config <path>

    // Automation (tests, screenshots for documentation):
    std::optional<int> frames;             // --frames N: exit after N frames
    std::optional<std::string> screenshot; // --screenshot <png>: capture the last frame

    // The original's own switches (one dash: -m:"Mission01", -timelimit:90,
    // -vsynch:off, -aa, -loadorder), in order: the game reads them as the
    // command line of its launch data (boot.md 5).
    std::vector<std::string> gameArgs;
    // The game's command line: gameArgs joined by spaces.
    std::string gameArguments() const;

    std::string error; // set when parsing failed
};

CommandLine parseCommandLine(int argc, char** argv);
std::string commandLineHelp();

} // namespace ma::app
