// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
// OpenMA entry point.
#include "app/App.h"
#include "app/CommandLine.h"
#include "app/GameData.h"
#include "core/Log.h"
#include "core/StringUtil.h"
#include "core/Version.h"

#include <SDL3/SDL_main.h>

#include <cstdio>
#include <print>

#ifdef _WIN32
#include <windows.h>
#endif

using namespace ma;

namespace {

#ifdef _WIN32
// The game is a GUI-subsystem program. When started from a console, attach to
// it so --help and friends are visible; when the parent redirected our output
// (e.g. the installer capturing --check-source), keep the inherited handles.
void attachParentConsole() {
    const HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    if (out != nullptr && out != INVALID_HANDLE_VALUE && GetFileType(out) != FILE_TYPE_UNKNOWN)
        return;
    if (AttachConsole(ATTACH_PARENT_PROCESS)) {
        FILE* f = nullptr;
        freopen_s(&f, "CONOUT$", "w", stdout);
        freopen_s(&f, "CONOUT$", "w", stderr);
    }
}
#endif

int checkSource(const std::string& path) {
    const auto r = app::checkGameSource(str::toPath(path));
    std::println("{}", r.message);
    return r.ok ? 0 : 1;
}

} // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    attachParentConsole();
#endif
    const app::CommandLine cl = app::parseCommandLine(argc, argv);
    if (!cl.error.empty()) {
        std::println(stderr, "openma: {}\n\n{}", cl.error, app::commandLineHelp());
        return 2;
    }
    if (cl.logLevel) {
        log::Level level;
        if (log::parseLevel(*cl.logLevel, level))
            log::setLevel(level);
    }

    switch (cl.action) {
    case app::CommandLine::Action::Help: std::print("{}", app::commandLineHelp()); return 0;
    case app::CommandLine::Action::Version: std::println("{} {}", kProjectName, kProjectVersion); return 0;
    case app::CommandLine::Action::CheckSource:
        log::setLevel(log::Level::Error);
        return checkSource(cl.actionArgs.at(0));
    case app::CommandLine::Action::Run: break;
    }

    if (cl.logFile)
        log::setFile(str::toPath(*cl.logFile));
    return app::run(cl);
}
