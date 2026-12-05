#include "engine/ai/MoePathNode.h"

#include "core/Scalar.h"
#include "engine/ai/E17Pending.h"
#include "engine/ai/MoePathGraph.h"
#include "fmt/IniFile.h"

#include <algorithm>
#include <format>
#include <optional>
#include <string>

namespace ma::engine {
namespace {

// The value of a "%d" line.
std::string intLine(std::int32_t v) {
    return std::format("{}", v);
}

// A link or entry as the writers give it: its id, 0 for none.
std::int32_t idOf(const MoePathNode* node) {
    return node != nullptr ? node->m_id : 0;
}

// Appends `node` unless the vector holds it already (the original's find
// then push_back).
void addUnique(std::vector<MoePathNode*>& list, MoePathNode* node) {
    if (std::ranges::find(list, node) == list.end())
        list.push_back(node);
}

// Removes the first `node`, moving the rest up.
void removeFirst(std::vector<MoePathNode*>& list, const MoePathNode* node) {
    const auto it = std::ranges::find(list, node);
    if (it != list.end())
        list.erase(it);
}

} // namespace

X87 pathDistance(const Vec3& a, const Vec3& b) {
    const X87 dx = static_cast<X87>(a.x) - static_cast<X87>(b.x);
    const X87 dy = static_cast<X87>(a.y) - static_cast<X87>(b.y);
    const X87 dz = static_cast<X87>(a.z) - static_cast<X87>(b.z);
    return math::sqrtClamped(static_cast<float>((dz * dz + dy * dy) + dx * dx));
}

// MA 0x0021b5d0 MoePathNode::`scalar deleting destructor'
// MA 0x0021b590 MoePathNode::~MoePathNode
MoePathNode::~MoePathNode() = default;

// MA 0x0021b820 MoePathNode::Read
bool MoePathNode::read(fmt::IniFile& ini) {
    const auto line = ini.nextKey(std::nullopt);
    std::int32_t count = 0;
    if (!line || fmt::scan(*line, "%d %d %d %f %f %f %d %d", &m_id, &m_type, &m_flags, &m_position.x,
                           &m_position.y, &m_position.z, &count, &m_ownerUid) < 7)
        return false;
    // The original's id is an uninitialised local until a line matches.
    std::int32_t id = 0;
    for (std::int32_t i = 0; i < count; ++i) {
        const auto value = ini.nextKey(std::nullopt);
        if (!value)
            return false;
        if (fmt::scan(*value, "%d", &id) == 0)
            return false;
        m_neighbourIds.push_back(id);
    }
    return true;
}

// MA 0x0021b3d0 MoePathNode::Write
bool MoePathNode::write(fmt::IniFile& ini) const {
    // printf's "%d %d %d %f %f %f %d %d", the floats widened to double.
    const std::string line =
        std::format("{} {} {} {:f} {:f} {:f} {} {}", m_id, m_type, m_flags, static_cast<double>(m_position.x),
                    static_cast<double>(m_position.y), static_cast<double>(m_position.z),
                    static_cast<std::int32_t>(m_neighbours.size()), m_ownerUid);
    if (!pendingE17::IniFile_AddLine(ini, nullptr, nullptr, line))
        return false;
    for (const MoePathNode* n : m_neighbours)
        pendingE17::IniFile_AddLine(ini, nullptr, nullptr, intLine(idOf(n)));
    return true;
}

// MA 0x0021b5f0 (MAWaypoint::CopyFrom 0x00176820 calls it)
void MoePathNode::copyFrom(const MoePathNode& other) {
    m_type = other.m_type;
    m_id = other.m_id;
    m_position = other.m_position;
    m_flags = other.m_flags;
    m_userData = other.m_userData;
    for (MoePathNode* n : other.m_neighbours)
        m_neighbours.push_back(n);
}

// MA 0x0021b670
void MoePathNode::addNeighbour(MoePathNode* node) {
    addUnique(m_neighbours, node);
}

// MA 0x0021b490
void MoePathNode::removeNeighbour(const MoePathNode* node) {
    removeFirst(m_neighbours, node);
}

// MA 0x0021b6d0
void MoePathNode::linkNeighbours(const MoePathGraph& graph) {
    const std::vector<std::int32_t> ids = std::move(m_neighbourIds);
    m_neighbourIds.clear();
    m_neighbours.clear();
    for (const std::int32_t id : ids) {
        MoePathNode* node = graph.nodeOrQuadrantById(id);
        if (node != nullptr)
            addUnique(m_neighbours, node);
    }
}

// MA 0x0021b470
std::int32_t MoePathNode::memoryUsage() const {
    return static_cast<std::int32_t>(m_neighbours.size()) * 4 + 0x34;
}

// MA 0x0021c4f0 MoePathQuadrant::`scalar deleting destructor'
// MA 0x0021c460 MoePathQuadrant::~MoePathQuadrant
MoePathQuadrant::~MoePathQuadrant() = default;

// MA 0x0021c5b0 MoePathQuadrant::Read
bool MoePathQuadrant::read(fmt::IniFile& ini) {
    if (!MoePathNode::read(ini))
        return false;
    const auto line = ini.nextKey(std::nullopt);
    Vec3 centre;
    float ex = 0.0f;
    float ey = 0.0f;
    float ez = 0.0f;
    std::int32_t count = 0;
    if (!line ||
        fmt::scan(*line, "%f %f %f %f %f %f %d", &centre.x, &centre.y, &centre.z, &ex, &ey, &ez, &count) != 7)
        return false;
    m_box.setAxisAligned(centre, ex, ey, ez);
    std::int32_t id = 0;
    for (std::int32_t i = 0; i < count; ++i) {
        const auto value = ini.nextKey(std::nullopt);
        if (!value || fmt::scan(*value, "%d", &id) == 0)
            return false;
        m_entryIds.push_back(id);
    }
    return true;
}

// MA 0x0021c300 MoePathQuadrant::Write
bool MoePathQuadrant::write(fmt::IniFile& ini) const {
    if (!MoePathNode::write(ini))
        return false;
    // printf's "%f %f %f %f %f %f %d".
    const std::string line =
        std::format("{:f} {:f} {:f} {:f} {:f} {:f} {}", static_cast<double>(m_box.center.x),
                    static_cast<double>(m_box.center.y), static_cast<double>(m_box.center.z),
                    static_cast<double>(m_box.extent.x), static_cast<double>(m_box.extent.y),
                    static_cast<double>(m_box.extent.z), static_cast<std::int32_t>(m_entries.size()));
    if (!pendingE17::IniFile_AddLine(ini, nullptr, "Number of entry nodes", line))
        return false;
    for (const MoePathNode* n : m_entries)
        pendingE17::IniFile_AddLine(ini, nullptr, nullptr, intLine(idOf(n)));
    return true;
}

// MA 0x0021c290
bool MoePathQuadrant::contains(const Vec3& p) const {
    const X87 dx = static_cast<X87>(p.x) - static_cast<X87>(m_box.center.x);
    const float dz = static_cast<float>(static_cast<X87>(p.z) - static_cast<X87>(m_box.center.z));
    const X87 ex = m_box.extent.x;
    const X87 ez = m_box.extent.z;
    // Each comparison as the listing branches, so that NaN fails all four.
    if (!(dx >= -ex))
        return false;
    if (!(dx < ex))
        return false;
    if (!(-ez < dz || -ez == dz))
        return false;
    return dz < ez;
}

// MA 0x0021c510
void MoePathQuadrant::linkEntries(const MoePathGraph& graph) {
    for (const std::int32_t id : m_entryIds) {
        MoePathNode* node = graph.nodeById(id);
        if (node != nullptr)
            addUnique(m_entries, node);
    }
    m_entryIds.clear();
}

// MA 0x0021c3e0
void MoePathQuadrant::removeEntry(const MoePathNode* node) {
    removeFirst(m_entries, node);
}

// MA 0x0021c3c0
std::int32_t MoePathQuadrant::memoryUsage() const {
    return static_cast<std::int32_t>(m_entryIds.size() + m_entries.size()) * 4 + 0x8c;
}

} // namespace ma::engine
