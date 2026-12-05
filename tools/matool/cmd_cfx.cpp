// matool cfx: list an effect sequence (.cfx): its controllers, emitters,
// timed events, parameter lists, tracks and string table.
#include "Command.h"
#include "core/File.h"
#include "core/StringUtil.h"
#include "fmt/EffectFile.h"

#include <format>
#include <print>
#include <span>
#include <string>
#include <string_view>

namespace ma::tool {
namespace {

// The names the effects map gives the object types (fx.md section 2).
std::string controllerName(const fmt::CfxObjectType& t) {
    if (t.module == 0) {
        switch (t.type) {
        case 0:
            return "StdCtrl Sine";
        case 1:
            return "StdCtrl LinearFade";
        case 2:
            return "StdCtrl ExpFade";
        default:
            break;
        }
    }
    return std::format("module {} type {}", t.module, t.type);
}

std::string emitterName(const fmt::CfxObjectType& t) {
    if (t.module == 1) {
        switch (t.type) {
        case 0:
            return "ParticleFX Particle Emitter";
        case 1:
            return "ParticleFX node per particle";
        case 2:
            return "ParticleFX oriented mesh";
        default:
            break;
        }
    }
    return std::format("module {} type {}", t.module, t.type);
}

std::string paramText(const fmt::CfxParam& p) {
    switch (p.kind) {
    case 0:
        return std::format("{:#04x} = {}", p.param, p.value);
    case 1:
        return std::format("{:#04x} <- controller {}", p.param, p.index);
    case 2:
        return std::format("{:#04x} <- input slot {}", p.param, p.index);
    default:
        return std::format("{:#04x} kind {} index {} value {}", p.param, p.kind, p.index, p.value);
    }
}

int cmdCfx(std::span<char* const> args) {
    if (args.size() != 1) {
        std::println(stderr, "usage: matool cfx <file.cfx>");
        return 2;
    }
    const char* path = args[0];
    const auto file = OsFile::open(str::toPath(path));
    if (!file) {
        std::println(stderr, "{}: cannot open", path);
        return 1;
    }
    std::string error;
    const auto cfx = fmt::readCfx(file->readAll(), &error);
    if (!cfx) {
        std::println(stderr, "{}: {}", path, error);
        return 1;
    }
    std::println("{}: version {:#x}, {} chunks{}{}", path, cfx->version, cfx->chunks.size(),
                 cfx->unknownType ? std::format(", stopped at unknown chunk type {:#x}", *cfx->unknownType)
                                  : "",
                 cfx->truncated ? ", cut short" : "");
    std::string order;
    for (const auto& c : cfx->chunks)
        order += std::format(" {:x}", c.type);
    std::println("  chunk order {}", order);
    for (std::size_t i = 0; i < cfx->controllers.size(); ++i)
        std::println("  controller {}: {}", i, controllerName(cfx->controllers[i]));
    for (std::size_t i = 0; i < cfx->emitters.size(); ++i)
        std::println("  emitter {}: {}", i, emitterName(cfx->emitters[i]));
    for (const auto& e : cfx->timedEvents)
        std::println("  at {} ms fire event {}", e.timeMs, e.eventId);
    for (std::size_t i = 0; i < cfx->strings.size(); ++i)
        std::println("  string {}: {}", i, cfx->strings[i]);
    for (std::size_t i = 0; i < cfx->paramLists.size(); ++i) {
        std::println("  parameter list {}:", i);
        for (const auto& p : cfx->paramLists[i])
            std::println("    {}", paramText(p));
    }
    for (const auto& t : cfx->tracks) {
        std::println("  track for event {}:", t.eventId);
        for (const auto& a : t.actions) {
            if (a.action == 0)
                std::println("    {} {} <- parameter list {}",
                             a.targetIsController ? "controller" : "emitter", a.index, a.paramList);
            else if (a.action == 1)
                std::println("    fire event {}", a.index);
            else
                std::println("    action {} target {} list {} index {}", a.action, a.targetIsController,
                             a.paramList, a.index);
        }
    }
    if (cfx->slotCount)
        std::println("  {} input slot{}", cfx->slotCount, cfx->slotCount == 1 ? "" : "s");
    return 0;
}

const Registrar reg({"cfx", "<file.cfx>", "list an effect sequence's objects, parameters and tracks",
                     &cmdCfx});

} // namespace
} // namespace ma::tool
