// matool mat: describe a material (.mat) as the engine's loader reads it.
#include "Command.h"
#include "core/File.h"
#include "core/StringUtil.h"
#include "fmt/Material.h"

#include <format>
#include <print>
#include <span>
#include <string>
#include <string_view>

namespace ma::tool {
namespace {

std::string rgb(const fmt::Rgb8& c) {
    return std::format("{}, {}, {}", c.r, c.g, c.b);
}

std::string_view tilingName(fmt::Tiling t) {
    switch (t) {
    case fmt::Tiling::Wrap:
        return "wrap";
    case fmt::Tiling::Mirror:
        return "mirror";
    case fmt::Tiling::Clamp:
        return "clamp";
    }
    return "?";
}

std::string_view shadingName(std::uint32_t s) {
    switch (s) {
    case 1:
        return "none (unlit)";
    case 2:
        return "flat";
    case 3:
        return "gouraud";
    default:
        return "unset";
    }
}

std::string_view blendName(std::uint32_t b) {
    switch (b) {
    case 1:
        return "normal (alpha test at 224)";
    case 2:
        return "alpha";
    case 3:
        return "additive";
    case 4:
        return "subtractive";
    default:
        return "unset";
    }
}

int cmdMat(std::span<char* const> args) {
    if (args.size() != 1) {
        std::println(stderr, "usage: matool mat <file.mat>");
        return 2;
    }
    const char* path = args[0];
    const auto file = OsFile::open(str::toPath(path));
    if (!file) {
        std::println(stderr, "{}: cannot open", path);
        return 1;
    }
    std::string error;
    const auto m = fmt::readMaterial(file->readAll(), &error);
    if (!m) {
        std::println(stderr, "{}: {} (the game would not load this material)", path, error);
        return 1;
    }
    std::println("{}: {} material, file_version {}{}", path, fmt::materialTypeName(m->type), m->fileVersion,
                 m->unique ? ", unique" : "");
    std::println("  diffuse      {}  -> {:.6f} {:.6f} {:.6f}", rgb(m->diffuseColor), m->baseDiffuse[0],
                 m->baseDiffuse[1], m->baseDiffuse[2]);
    if (m->selfIllumColor)
        std::println("  self-illum   {}  -> emissive {:.6f} {:.6f} {:.6f}", rgb(*m->selfIllumColor),
                     m->d3dEmissive[0], m->d3dEmissive[1], m->d3dEmissive[2]);
    if (m->shininess)
        std::println("  shininess    {}{}", *m->shininess,
                     m->specularColor
                         ? std::format(", strength {}, colour {} -> specular {:.6f} {:.6f} {:.6f}",
                                       m->shinStrength.value_or(0.0f), rgb(*m->specularColor),
                                       m->d3dSpecular[0], m->d3dSpecular[1], m->d3dSpecular[2])
                         : std::string(" (no specular)"));
    std::println("  shading      {} ({}){}", m->shading, shadingName(m->state.shading()),
                 m->correctShading ? std::format(", correct_shading {}", *m->correctShading) : "");
    std::println("  blending     {} ({}), opacity {} -> {}", m->blending, blendName(m->state.blend()),
                 m->opacityKey, m->state.opacity);
    std::println("  two-sided    {}, Z write {}, point filter {}", m->state.twoSided(), m->state.zWrite(),
                 m->state.pointFilter());
    std::println("  render state mask {:#x}, bits {:#x}, passes {}", m->state.mask, m->state.bits,
                 m->passCount);
    if (!m->base.empty())
        std::println("  base         {}", m->base);
    if (m->type == fmt::MaterialType::Base || m->type == fmt::MaterialType::Env ||
        m->type == fmt::MaterialType::Animated)
        std::println("  tiling       U {}, V {}{}", tilingName(m->tilingU), tilingName(m->tilingV),
                     m->hasTiling ? "" : " (no base_tiling)");
    if (m->type == fmt::MaterialType::Base || m->type == fmt::MaterialType::Animated)
        std::println("  mipmapping   {}, bias {}", m->mipmapping, m->mipmapBias);
    switch (m->type) {
    case fmt::MaterialType::Detail:
        std::println("  detail       {}, blend {}, level {} (factor {:#010x})", m->detail,
                     static_cast<int>(m->detailBlend), m->detailBlendLevel, m->detailFactor);
        break;
    case fmt::MaterialType::DetailBlended:
        std::println("  details      {}, {}, level {} (factor {:#010x})", m->detail1, m->detail2,
                     m->detailBlendLevel, m->detailFactor);
        break;
    case fmt::MaterialType::Bump:
        std::println("  bump         {}", m->bump);
        break;
    case fmt::MaterialType::Env:
        std::println("  environment  type {}, reflectivity {}", static_cast<int>(m->envMapType),
                     m->reflectivity);
        break;
    case fmt::MaterialType::Animated: {
        std::println("  animation    {} frames, loops {}, blend frames {}, playing {}", m->animMaxFrameNum,
                     m->animLoops, m->animBlendFrames, m->animPlaying);
        std::println("               rate {} - {}{}, random start {}{}", m->animRateMin, m->animRateMax,
                     m->animRateScanned ? "" : " (default)", m->animRandomStart,
                     m->animRandomStartScanned ? "" : " (default)");
        const auto frames = m->animFrames();
        if (!frames.empty())
            std::println("  frames       {} .. {}", frames.front(), frames.back());
        break;
    }
    default:
        break;
    }
    return 0;
}

const Registrar reg({"mat", "<file.mat>", "describe a material as the game loads it", &cmdMat});

} // namespace
} // namespace ma::tool
