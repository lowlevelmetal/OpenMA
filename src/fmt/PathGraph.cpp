#include "fmt/PathGraph.h"

#include "fmt/Scan.h"

#include <format>
#include <utility>

namespace ma::fmt {
namespace {

std::optional<PathGraph> fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
    return std::nullopt;
}

// MA 0x21b820 MoePathNode::Read: the node line needs at least seven fields;
// each neighbour line is scanned with "%d" and refused only when nothing
// matches (an empty value gives -1 and keeps the previous id).
bool readNode(IniFile& ini, PathNode& node) {
    const auto line = ini.nextKey(std::nullopt);
    if (!line)
        return false;
    std::int32_t count = 0;
    node.fields = fmt::scan(*line, "%d %d %d %f %f %f %d %d", &node.id, &node.type, &node.flags,
                            &node.position[0], &node.position[1], &node.position[2], &count, &node.group);
    if (node.fields < 7)
        return false;
    std::int32_t id = 0;
    for (std::int32_t i = 0; i < count; ++i) {
        const auto value = ini.nextKey(std::nullopt);
        if (!value || fmt::scan(*value, "%d", &id) == 0)
            return false;
        node.neighbours.push_back(id);
    }
    return true;
}

// MA 0x21c5b0 (MoePathQuadrant vtable slot 1)
bool readQuadrant(IniFile& ini, PathQuadrant& quadrant) {
    if (!readNode(ini, quadrant.node))
        return false;
    const auto line = ini.nextKey(std::nullopt);
    std::int32_t count = 0;
    auto& lo = quadrant.boundsMin;
    auto& hi = quadrant.boundsMax;
    if (!line ||
        fmt::scan(*line, "%f %f %f %f %f %f %d", &lo[0], &lo[1], &lo[2], &hi[0], &hi[1], &hi[2], &count) != 7)
        return false;
    std::int32_t id = 0;
    for (std::int32_t i = 0; i < count; ++i) {
        const auto value = ini.nextKey(std::nullopt);
        if (!value || fmt::scan(*value, "%d", &id) == 0)
            return false;
        quadrant.entries.push_back(id);
    }
    return true;
}

} // namespace

// MA 0x21ae50 MoePathGraph::Load
std::optional<PathGraph> readPathGraph(IniFile& ini, std::string* error) {
    PathGraph graph;
    // MA 0x21a990 MoePathGraph::ReadQuadrants
    if (!ini.findSection("[Params]"))
        return fail(error, "map: no [Params] section");
    if (ini.scan("Quadrants:", "%d", &graph.quadrantCount) == 0)
        return fail(error, "map: no Quadrants: key");
    if (!ini.findSection("[Quadrants]"))
        return fail(error, "map: no [Quadrants] section");
    for (std::int32_t i = 0; i < graph.quadrantCount; ++i) {
        PathQuadrant quadrant;
        if (!readQuadrant(ini, quadrant))
            return fail(error, std::format("map: quadrant {} does not read", i));
        graph.quadrants.push_back(std::move(quadrant));
    }
    // MA 0x21aca0 MoePathGraph::ReadNodes
    if (!ini.findSection("[Params]"))
        return fail(error, "map: no [Params] section");
    if (ini.scan("Nodes:", "%d", &graph.nodeCount) == 0)
        return fail(error, "map: no Nodes: key");
    if (!ini.findSection("[Nodes]"))
        return fail(error, "map: no [Nodes] section");
    for (std::int32_t i = 0; i < graph.nodeCount; ++i) {
        PathNode node;
        if (!readNode(ini, node))
            return fail(error, std::format("map: node {} does not read", i));
        graph.nodes.push_back(std::move(node));
    }
    return graph;
}

std::optional<PathGraph> readPathGraph(std::span<const std::byte> file, std::string* error) {
    IniFile ini;
    ini.parse(file);
    return readPathGraph(ini, error);
}

} // namespace ma::fmt
