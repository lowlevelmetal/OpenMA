#pragma once

// Road definitions (.road, MARoad's RoadDefinition): an engine INI file that
// names the road's model and lists its attachment rays, its bounding box and
// its AI path points. Format notes: docs/formats/road-map.md.
//
//   [Comments About File]  FileName, TimeAndDate, FileVersion (not read)
//   [params]       fLength, fWidth (optional)
//   [attachments]  nPoints, then nPoints pairs of point = x,y,z / vector = x,y,z
//   [model]        RWmodel (not read), model = Models\...\X_rw.node
//   [boundary]     point1, point2 (local box corners)
//   [Roads]        nPoints, then per point: point, type, flags, nConnects and
//                  nConnects connect lines, read line after line in that order

#include "fmt/IniFile.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ma::fmt {

// MA 0x11d590 RoadNode::ParseType: strstr in the order ROAD, SIDEWALK,
// CENTERLINE.
enum class RoadNodeType : std::uint8_t { None = 0, Road = 1, Sidewalk = 2, Centerline = 3 };
// MA 0x11d1e0 RoadNode::ParseFlags
inline constexpr std::uint8_t kRoadEntrance = 0x1;
inline constexpr std::uint8_t kRoadExit = 0x2;

struct RoadAttachment {
    std::array<float, 3> point{};
    std::array<float, 3> vector{};
};

struct RoadNode {
    std::array<float, 3> point{};
    RoadNodeType type = RoadNodeType::None;
    std::uint8_t flags = 0;
    std::vector<std::int32_t> connects; // indices into the [Roads] points
};

struct RoadFile {
    std::optional<float> length; // [params] fLength
    std::optional<float> width;  // [params] fWidth
    std::vector<RoadAttachment> attachments;
    std::string model; // [model] model, leading blanks removed, as written
    std::array<float, 3> boundaryMin{};
    std::array<float, 3> boundaryMax{};
    std::vector<RoadNode> nodes;
    // MA 0x11faa0 fails on a missing line, a bad point or a connect index
    // out of range; RoadDef::Load then keeps the definition with no path
    // points at all.
    bool roadsError = false;
    std::string roadsErrorText;

    // MA 0x11e890 RoadDef::ReadModelPath: "Rainy_" (when the road's
    // environment rains) + the .road's folder + the model value; empty when
    // the value is.
    std::string modelPath(std::string_view roadPath, bool rainy = false) const;
};

// MA 0x11faa0 RoadDef::ParseRoadsSection, the format part: the [Roads]
// points appended to `nodes`. False, with the reason in `why`, when the
// section or its nPoints is missing, a line is missing or malformed, or a
// connect index is out of range (`nodes` then holds the points read so
// far). MACorporal::LoadRoadNodes (unit G04) reads a model's .road with it.
bool readRoadsSection(IniFile& ini, std::vector<RoadNode>& nodes, std::string& why);

// MA 0x11ff30 RoadDef::Load. Fails when the [model] section has no model key
// (the original would read through a null pointer there) and, OpenMA, when
// [attachments] nPoints is larger than the file's line count.
std::optional<RoadFile> readRoadFile(IniFile& ini, std::string* error = nullptr);
std::optional<RoadFile> readRoadFile(std::span<const std::byte> file, std::string* error = nullptr);

} // namespace ma::fmt
