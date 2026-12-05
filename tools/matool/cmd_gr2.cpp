// matool gr2: inspect a Granny 2 (.gr2) file with the model module's reader
// and sampler.
//
//   gr2 [info] <file>              header, art tool, exporter, skeletons,
//                                  models, animations with their tracks,
//                                  curve formats, knot counts and durations
//   gr2 tree <file>                the self-describing type tree and every
//                                  object reachable from the root
//   gr2 sample <file> <t> [--basis] [--loop]
//                                  every transform track's local transform at
//                                  local time t (seconds); --basis converts
//                                  the file to the game's basis first, as the
//                                  game does on load; --loop samples as if a
//                                  loop came before and after the current one
#include "Command.h"
#include "core/File.h"
#include "core/StringUtil.h"
#include "model/BasisConversion.h"
#include "model/Curve.h"
#include "model/FileInfo.h"
#include "model/Gr2File.h"

#include <charconv>
#include <cmath>
#include <format>
#include <map>
#include <print>
#include <string>
#include <system_error>

namespace ma::tool {
namespace {

using namespace ma::model;

std::optional<std::vector<std::byte>> readFile(const char* arg) {
    auto bytes = file::readBinary(str::toPath(arg));
    if (!bytes)
        std::println(stderr, "{}: cannot read", arg);
    return bytes;
}

std::string vec(std::span<const float> v) {
    std::string s = "(";
    for (std::size_t i = 0; i < v.size(); ++i)
        s += std::format("{}{:.6g}", i ? ", " : "", v[i]);
    return s + ")";
}

// "none", "constant", "degree 2, 31 knots"; "uncompressed, 12 controls".
std::string curveFormat(const Curve& c, int dimension) {
    if (c.knots.empty())
        return c.controls.empty() ? "none" : std::format("uncompressed, {} controls", c.controls.size());
    if (c.knots.size() == 1)
        return std::format("constant {}",
                           vec(std::span(c.controls).first(static_cast<std::size_t>(dimension))));
    return std::format("degree {}, {} knots [{:.6g} .. {:.6g}]", c.degree, c.knots.size(), c.knots.front(),
                       c.knots.back());
}

std::string curveKind(const Curve& c) {
    if (c.knots.empty())
        return c.controls.empty() ? "none" : "uncompressed";
    if (c.knots.size() == 1)
        return "constant";
    return std::format("degree {}", c.degree);
}

int cmdInfo(const char* path) {
    const auto bytes = readFile(path);
    if (!bytes)
        return 1;
    std::string error;
    const auto file = Gr2File::parse(*bytes, &error);
    if (!file) {
        std::println(stderr, "{}: {}", path, error);
        return 1;
    }
    const Gr2Header& h = file->header();
    std::println("{}: Granny file revision {}, {} bytes, type tag {:#010x}{}", path, h.version, h.totalSize,
                 h.typeTag, h.typeTag == kGr2TypeTag ? "" : " (not the runtime's 0x8000000f)");
    std::println("  CRC {:#010x} {}", h.crc,
                 file->crcMatches() ? "(matches)" : std::format("(computed {:#010x})", file->computedCrc()));
    std::println("  {} sections, {} relocations", h.sectionCount, file->relocationCount());
    for (std::size_t s = 0; s < file->sections().size(); ++s) {
        const Gr2Section& sec = file->sections()[s];
        std::println("    section {}: compression {}, {} bytes at {:#x}, alignment {}, {} relocations", s,
                     sec.compression, sec.expandedSize, sec.dataOffset, sec.alignment, sec.relocationCount);
    }
    const auto info = readFileInfo(*file, &error);
    if (!info) {
        std::println(stderr, "{}: {}", path, error);
        return 1;
    }
    if (info->artToolInfo) {
        const ArtToolInfo& a = *info->artToolInfo;
        std::println("  art tool: {} {}.{}, {} units per metre, origin {}, right {}, up {}, back {}", a.name,
                     a.majorRevision, a.minorRevision, a.unitsPerMeter, vec(a.origin), vec(a.rightVector),
                     vec(a.upVector), vec(a.backVector));
    }
    if (info->exporterInfo) {
        const ExporterInfo& e = *info->exporterInfo;
        std::println("  exporter: {} {}.{} (customization {}, build {})", e.name, e.majorRevision,
                     e.minorRevision, e.customization, e.buildNumber);
    }
    if (!info->fromFileName.empty())
        std::println("  from: {}", info->fromFileName);
    std::println("  textures {}, materials {}, vertex data {}, topologies {}, meshes {}", info->textureCount,
                 info->materialCount, info->vertexDataCount, info->triTopologyCount, info->meshCount);

    for (const Skeleton* s : info->skeletons) {
        if (!s)
            continue;
        std::println("  skeleton '{}': {} bones", s->name, s->bones.size());
        for (std::size_t i = 0; i < s->bones.size(); ++i) {
            const Bone& b = s->bones[i];
            std::println("    {:3} {:<28} parent {:3} flags {} position {} orientation {}", i, b.name,
                         b.parentIndex, b.transform.flags, vec(b.transform.position),
                         vec(b.transform.orientation));
        }
    }
    for (const Model* m : info->models)
        if (m)
            std::println("  model '{}': skeleton '{}'", m->name, m->skeleton ? m->skeleton->name : "(none)");

    std::map<std::string, int> formats;
    for (const Animation* a : info->animations) {
        if (!a)
            continue;
        std::println(
            "  animation '{}': duration {:.6g} s, time step {:.6g} s, oversampling {}, {} track groups",
            a->name, a->duration, a->timeStep, a->oversampling, a->trackGroups.size());
        for (const TrackGroup* g : a->trackGroups) {
            if (!g)
                continue;
            std::println("    track group '{}': {} transform tracks, {} scalar, {} text, accumulation {}{}",
                         g->name, g->transformTracks.size(), g->scalarTracks.size(), g->textTracks.size(),
                         g->accumulationFlags, g->periodicLoop ? ", periodic loop" : "");
            for (const TransformTrack& t : g->transformTracks) {
                std::println("      {:<28} position {}", t.name, curveFormat(t.position, kPositionDimension));
                std::println("      {:<28} orientation {}", "",
                             curveFormat(t.orientation, kOrientationDimension));
                std::println("      {:<28} scale/shear {}", "",
                             curveFormat(t.scaleShear, kScaleShearDimension));
                ++formats["position " + curveKind(t.position)];
                ++formats["orientation " + curveKind(t.orientation)];
                ++formats["scale/shear " + curveKind(t.scaleShear)];
            }
        }
    }
    if (!formats.empty()) {
        std::println("  curve formats:");
        for (const auto& [name, count] : formats)
            std::println("    {:<28} {}", name, count);
    }
    return 0;
}

class TreePrinter : public Gr2Visitor {
public:
    explicit TreePrinter(const Gr2File& file) : m_file(file) {}

    bool member(int depth, const Gr2Field& f) override {
        std::string value;
        switch (f.member.type) {
        case MemberType::String:
            value = std::format(" = \"{}\"", m_file.string(f.at).value_or("(null)"));
            break;
        case MemberType::Int32:
            value = std::format(" = {}", m_file.i32(f.at).value_or(0));
            break;
        case MemberType::UInt32:
            value = std::format(" = {}", m_file.u32(f.at).value_or(0));
            break;
        case MemberType::Real32: {
            const int n = std::max(f.member.arrayWidth, 1);
            if (n <= 16) {
                std::vector<float> v;
                for (int i = 0; i < n; ++i)
                    v.push_back(m_file.f32(f.at + static_cast<std::uint32_t>(4 * i)).value_or(NAN));
                value = " = " + vec(v);
            }
            break;
        }
        case MemberType::ReferenceToArray:
        case MemberType::ArrayOfReferences:
            value = std::format(" [{}]", m_file.i32(f.at).value_or(0));
            break;
        case MemberType::ReferenceToVariantArray:
            value = std::format(" [{}]", m_file.i32(f.at + 4).value_or(0));
            break;
        default:
            break;
        }
        std::println("{:{}}{} {}{}{}", "", depth * 2, memberTypeName(f.member.type), f.member.name,
                     f.member.arrayWidth ? std::format("[{}]", f.member.arrayWidth) : "", value);
        if (m_array.size() <= static_cast<std::size_t>(depth))
            m_array.resize(static_cast<std::size_t>(depth) + 1);
        m_array[static_cast<std::size_t>(depth)] = f.member.type == MemberType::ReferenceToArray ||
                                                   f.member.type == MemberType::ArrayOfReferences ||
                                                   f.member.type == MemberType::ReferenceToVariantArray;
        // Arrays of plain values (knots, controls, string table characters)
        // are summarised, not walked.
        if (f.member.type == MemberType::ReferenceToArray && f.member.referenceType) {
            std::vector<Gr2Member> ms;
            if (m_file.members(*f.member.referenceType, ms) && ms.size() == 1 &&
                ms[0].type != MemberType::Inline && memberUnitSize(ms[0].type) <= 4 &&
                ms[0].type != MemberType::String && ms[0].type != MemberType::Reference)
                return false;
        }
        return true;
    }

    void object(int depth, const Gr2Object& o, std::size_t index, bool seen) override {
        if (seen)
            std::println("{:{}}[{}] {}:{:#x} (seen above)", "", depth * 2 + 2, index, o.at.section,
                         o.at.offset);
        else if (static_cast<std::size_t>(depth) < m_array.size() && m_array[static_cast<std::size_t>(depth)])
            std::println("{:{}}[{}]", "", depth * 2 + 1, index);
    }

private:
    const Gr2File& m_file;
    std::vector<bool> m_array; // per depth: the member last reported there is an array
};

int cmdTree(const char* path) {
    const auto bytes = readFile(path);
    if (!bytes)
        return 1;
    std::string error;
    const auto file = Gr2File::parse(*bytes, &error);
    if (!file) {
        std::println(stderr, "{}: {}", path, error);
        return 1;
    }
    TreePrinter printer(*file);
    if (!walk(*file, {file->rootObject(), file->rootType()}, printer, &error)) {
        std::println(stderr, "{}: {}", path, error);
        return 1;
    }
    return 0;
}

int cmdSample(std::span<char* const> args) {
    if (args.size() < 2) {
        std::println(stderr, "usage: matool gr2 sample <file> <t> [--basis] [--loop]");
        return 2;
    }
    float t = 0.0f;
    const std::string_view ts = args[1];
    if (std::from_chars(ts.data(), ts.data() + ts.size(), t).ec != std::errc{}) {
        std::println(stderr, "'{}' is not a time in seconds", ts);
        return 2;
    }
    bool basis = false;
    bool loop = false;
    for (std::size_t i = 2; i < args.size(); ++i) {
        const std::string_view a = args[i];
        if (a == "--basis") {
            basis = true;
        } else if (a == "--loop") {
            loop = true;
        } else {
            std::println(stderr, "unknown option '{}'", a);
            return 2;
        }
    }
    const auto bytes = readFile(args[0]);
    if (!bytes)
        return 1;
    std::string error;
    auto info = loadFileInfo(*bytes, &error);
    if (!info) {
        std::println(stderr, "{}: {}", args[0], error);
        return 1;
    }
    if (basis) {
        BasisConversion conversion;
        if (!computeMechAssaultBasisConversion(*info, conversion)) {
            std::println(stderr, "{}: no art tool info to convert from", args[0]);
            return 1;
        }
        transformFile(*info, conversion);
    }
    for (const Animation* a : info->animations) {
        if (!a)
            continue;
        std::println("animation '{}' at t = {:.6g} of {:.6g} s{}", a->name, t, a->duration,
                     loop ? " (looping)" : "");
        for (const TrackGroup* g : a->trackGroups) {
            if (!g)
                continue;
            std::println("  track group '{}'", g->name);
            for (const TransformTrack& track : g->transformTracks) {
                Transform x;
                x.flags = 0;
                if (!track.position.knots.empty() &&
                    sampleCurve(track.position, kPositionDimension, loop, loop, t, x.position))
                    x.flags |= kHasPosition;
                if (!track.orientation.knots.empty() &&
                    sampleCurve(track.orientation, kOrientationDimension, loop, loop, t, x.orientation))
                    x.flags |= kHasOrientation;
                if (!track.scaleShear.knots.empty() &&
                    sampleCurve(track.scaleShear, kScaleShearDimension, loop, loop, t, x.scaleShear))
                    x.flags |= kHasScaleShear;
                std::println("    {:<28} flags {} position {} orientation {}", track.name, x.flags,
                             vec(x.position), vec(x.orientation));
                if (x.flags & kHasScaleShear)
                    std::println("    {:<28} scale/shear {}", "", vec(x.scaleShear));
            }
        }
    }
    return 0;
}

int cmdGr2(std::span<char* const> args) {
    if (args.size() == 1)
        return cmdInfo(args[0]);
    if (args.size() == 2 && std::string_view(args[0]) == "info")
        return cmdInfo(args[1]);
    if (args.size() == 2 && std::string_view(args[0]) == "tree")
        return cmdTree(args[1]);
    if (!args.empty() && std::string_view(args[0]) == "sample")
        return cmdSample(args.subspan(1));
    std::println(stderr, "usage: matool gr2 [info] <file>\n"
                         "       matool gr2 tree <file>\n"
                         "       matool gr2 sample <file> <t> [--basis] [--loop]");
    return 2;
}

const Registrar reg({"gr2", "[info|tree] <file> | sample <file> <t> [--basis] [--loop]",
                     "describe a Granny 2 animation file, or sample its tracks at a time", &cmdGr2});

} // namespace
} // namespace ma::tool
