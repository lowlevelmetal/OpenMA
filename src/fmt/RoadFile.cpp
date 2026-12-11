#include "fmt/RoadFile.h"

#include "fmt/EnginePath.h"

#include <format>
#include <utility>

namespace ma::fmt {
namespace {

constexpr std::string_view kVector3 = " %f, %f, %f";

// MA 0x11d590 RoadNode::ParseType
RoadNodeType parseType(std::string_view text) {
    if (text.find("PATHNODE_ROAD") != std::string_view::npos)
        return RoadNodeType::Road;
    if (text.find("PATHNODE_SIDEWALK") != std::string_view::npos)
        return RoadNodeType::Sidewalk;
    if (text.find("PATHNODE_CENTERLINE") != std::string_view::npos)
        return RoadNodeType::Centerline;
    return RoadNodeType::None;
}

// MA 0x11d1e0 RoadNode::ParseFlags
std::uint8_t parseFlags(std::string_view text) {
    std::uint8_t flags = text.find("PATHNODE_ENTRANCE") != std::string_view::npos ? kRoadEntrance : 0;
    if (text.find("PATHNODE_EXIT") != std::string_view::npos)
        flags |= kRoadExit;
    return flags;
}

} // namespace

// MA 0x11faa0 RoadDef::ParseRoadsSection: every line is taken in turn with
// NextKey, so the order point, type, flags, nConnects, connect... matters
// and a blank or comment line between them stops the read.
bool readRoadsSection(IniFile& ini, std::vector<RoadNode>& nodes, std::string& why) {
    if (!ini.findSection("[Roads]")) {
        why = "no [Roads] section";
        return false;
    }
    std::int32_t count = 0;
    if (ini.scan("nPoints", "%d", &count) == 0) {
        why = "no nPoints in [Roads]";
        return false;
    }
    std::array<float, 3> point{};
    std::int32_t connects = 0;
    std::int32_t connect = 0; // the original's variable: an empty value keeps the last one
    for (std::int32_t i = 0; i < count; ++i) {
        RoadNode node;
        if (!ini.nextKey(std::string_view("point")) ||
            ini.scanCurrent("point", "%f, %f, %f", &point[0], &point[1], &point[2]) != 3) {
            why = std::format("point {}: no point line with three values", i);
            return false;
        }
        node.point = point;
        const auto type = ini.nextKey(std::string_view("type"));
        if (!type) {
            why = std::format("point {}: no type line", i);
            return false;
        }
        node.type = parseType(*type);
        const auto flags = ini.nextKey(std::string_view("flags"));
        if (!flags) {
            why = std::format("point {}: no flags line", i);
            return false;
        }
        node.flags = parseFlags(*flags);
        if (!ini.nextKey(std::nullopt) || ini.scanCurrent("nConnects", "%d", &connects) == 0) {
            why = std::format("point {}: the line after flags is not nConnects", i);
            return false;
        }
        for (std::int32_t j = 0; j < connects; ++j) {
            if (!ini.nextKey(std::nullopt) || ini.scanCurrent("connect", "%d", &connect) == 0) {
                why = std::format("point {}: connect {} missing", i, j);
                return false;
            }
            if (count <= connect) {
                why = std::format("point {}: connect {} out of range ({} points)", i, connect, count);
                return false;
            }
            node.connects.push_back(connect);
        }
        nodes.push_back(std::move(node));
    }
    return true;
}

std::string RoadFile::modelPath(std::string_view roadPath, bool rainy) const {
    // MA 0x11e890: an empty value (blanks only) gives an empty path.
    if (model.empty())
        return {};
    return std::format("{}{}{}", rainy ? "Rainy_" : "", directoryOf(roadPath), model);
}

// MA 0x11ff30 RoadDef::Load
std::optional<RoadFile> readRoadFile(IniFile& ini, std::string* error) {
    RoadFile road;
    if (ini.findSection("[params]")) {
        float v = 0.0f;
        if (ini.scan("fLength", " %f", &v) != 0)
            road.length = v;
        if (ini.scan("fWidth", " %f", &v) != 0)
            road.width = v;
    }
    // Neither [attachments] nor [boundary] is checked: without the section
    // the keys are looked for in the first section. (Without an nPoints key
    // the original's count is uninitialised; OpenMA reads none.)
    ini.findSection("[attachments]");
    std::int32_t count = 0;
    ini.scan("nPoints", " %d", &count);
    // OpenMA: a count above the file's line count is refused. The original
    // pushes that many rays whatever the file holds (the rays past the last
    // point line repeat it), so a corrupt count would allocate without bound.
    if (count > 0 && static_cast<std::size_t>(count) > ini.lineCount()) {
        if (error)
            *error = std::format("road: [attachments] nPoints {} with {} lines in the file", count,
                                 ini.lineCount());
        return std::nullopt;
    }
    RoadAttachment ray; // the original's locals: a line that does not scan keeps the last values
    for (std::int32_t i = 0; i < count; ++i) {
        ini.nextKey(std::string_view("point"));
        ini.scanCurrent("point", kVector3, &ray.point[0], &ray.point[1], &ray.point[2]);
        ini.nextKey(std::string_view("vector"));
        ini.scanCurrent("vector", kVector3, &ray.vector[0], &ray.vector[1], &ray.vector[2]);
        road.attachments.push_back(ray);
    }
    // MA 0x11e890 RoadDef::ReadModelPath
    ini.findSection("[model]");
    const auto model = ini.findKey("model");
    if (!model) {
        if (error)
            *error = "road: no model key";
        return std::nullopt;
    }
    std::string_view m = *model; // strspn(" \t") skipped
    const auto first = m.find_first_not_of(" \t");
    m.remove_prefix(first == std::string_view::npos ? m.size() : first);
    road.model = std::string(m);
    ini.findSection("[boundary]");
    ini.scan("point1", "%f, %f, %f", &road.boundaryMin[0], &road.boundaryMin[1], &road.boundaryMin[2]);
    ini.scan("point2", "%f, %f, %f", &road.boundaryMax[0], &road.boundaryMax[1], &road.boundaryMax[2]);
    std::string why;
    if (!readRoadsSection(ini, road.nodes, why)) {
        road.nodes.clear();
        road.roadsError = true;
        road.roadsErrorText = why;
    }
    return road;
}

std::optional<RoadFile> readRoadFile(std::span<const std::byte> file, std::string* error) {
    IniFile ini;
    ini.parse(file);
    return readRoadFile(ini, error);
}

} // namespace ma::fmt
