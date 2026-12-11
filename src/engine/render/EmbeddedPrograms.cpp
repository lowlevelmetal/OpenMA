#include "engine/render/EmbeddedPrograms.h"

#include "core/Log.h"
#include "xgfx/EmbeddedShaders.h"
#include "xgfx/Xbe.h"

#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace ma::engine {

namespace {

struct State {
    std::mutex mutex;
    std::shared_ptr<const xgfx::XbeImage> xbe;
    std::map<std::uint32_t, std::vector<std::uint32_t>> programs;
    std::map<std::uint32_t, std::vector<std::uint32_t>> declarations;
    bool reportedNoExecutable = false;
};

State& state() {
    static State s;
    return s;
}

// OpenMA: a program or declaration asked for before the executable was given
// (the application gives it when it takes the game source) is null, and
// every draw that needs it goes wrong: said once.
void reportNoExecutable(State& s, std::uint32_t address) {
    if (s.reportedNoExecutable)
        return;
    s.reportedNoExecutable = true;
    log::warn("render: no game executable to read the vertex program or declaration at {:#010x} (and the "
              "others) from",
              address);
}

} // namespace

void setGameExecutable(std::shared_ptr<const xgfx::XbeImage> xbe) {
    State& s = state();
    const std::lock_guard lock(s.mutex);
    s.xbe = std::move(xbe);
    s.reportedNoExecutable = false;
    s.programs.clear();
    s.declarations.clear();
}

const xgfx::XbeImage* gameExecutable() {
    State& s = state();
    const std::lock_guard lock(s.mutex);
    return s.xbe.get();
}

const std::uint32_t* embeddedVertexProgram(std::uint32_t address) {
    State& s = state();
    const std::lock_guard lock(s.mutex);
    if (const auto found = s.programs.find(address); found != s.programs.end())
        return found->second.data();
    if (!s.xbe) {
        reportNoExecutable(s, address);
        return nullptr;
    }
    std::string error;
    auto words = xgfx::loadEmbeddedVertexProgramWords(*s.xbe, address, &error);
    if (!words) {
        log::warn("render: no vertex program at {:#010x}: {}", address, error);
        return nullptr;
    }
    return s.programs.emplace(address, std::move(*words)).first->second.data();
}

const std::uint32_t* embeddedDeclaration(std::uint32_t address) {
    State& s = state();
    const std::lock_guard lock(s.mutex);
    if (const auto found = s.declarations.find(address); found != s.declarations.end())
        return found->second.data();
    if (!s.xbe) {
        reportNoExecutable(s, address);
        return nullptr;
    }
    std::string error;
    auto tokens = xgfx::loadEmbeddedDeclaration(*s.xbe, address, &error);
    if (!tokens) {
        log::warn("render: no vertex declaration at {:#010x}: {}", address, error);
        return nullptr;
    }
    return s.declarations.emplace(address, std::move(*tokens)).first->second.data();
}

} // namespace ma::engine
