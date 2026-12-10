#include "game/app/Launch.h"

#include <string>
#include <utility>

namespace ma::game::launch {
namespace {

struct State {
    LaunchData store;
    CmdLine commandLine;
    bool relaunch = false;
    std::optional<std::vector<std::byte>> relaunchData;
};

State& state() {
    static State s;
    return s;
}

} // namespace

LaunchData& store() {
    return state().store;
}

// The original's CmdLine::Get scans the store's "cmd" string on every call;
// the port keeps one CmdLine whose text follows the entry (its resume state
// is kept while the text stays the same).
CmdLine& commandLine() {
    State& s = state();
    const std::string_view cmd = s.store.cmdString();
    if (s.commandLine.string() != cmd)
        s.commandLine.setString(std::string(cmd));
    return s.commandLine;
}

void requestRelaunch(std::optional<std::vector<std::byte>> launchData) {
    State& s = state();
    if (s.relaunch)
        return;
    s.relaunch = true;
    s.relaunchData = std::move(launchData);
}

bool relaunchRequested() {
    return state().relaunch;
}

std::optional<std::vector<std::byte>> takeRelaunch() {
    State& s = state();
    s.relaunch = false;
    return std::exchange(s.relaunchData, std::nullopt);
}

void reset() {
    state() = State{};
}

} // namespace ma::game::launch
