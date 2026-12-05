#include "engine/ai/MoePathGraph.h"

#include "engine/ai/E17Pending.h"
#include "fmt/IniFile.h"

#include <algorithm>
#include <format>
#include <optional>
#include <utility>

namespace ma::engine {
namespace {

// MA 0x005254b0: how many graphs exist; the last one destroyed destroys the
// "Pathfinding" heap.
int s_graphCount = 0;

// MA 0x005254b4: a byte nothing in the executable writes (zero in retail),
// read here and by MACorporal::LoadRoadNodes (0x000eea30). Set, a load keeps
// its node list and roads load their .road files: the tools' build.
constexpr bool kToolsBuild = false;

// The spatial database's size and depth (MoePathGraph::Load, ::Reset and
// ::AddNode construct it alike) and the radius a node goes in with.
constexpr float kSdsSize = 4096.0f; // 0x45800000
constexpr int kSdsDepth = 7;
constexpr float kNodeRadius = 10.0f; // 0x41200000

// FindNearestNode's starting best distance (0x47c35000).
constexpr float kFarAway = 100000.0f;

// MA 0x005254b8 (slot 376): the scratch vector the spatial queries fill.
std::vector<void*>& queryScratch() {
    static std::vector<void*> scratch;
    return scratch;
}

} // namespace

void MoePathGraph::constructQueryScratch() {
    queryScratch() = std::vector<void*>();
}

// MA 0x0021af80 MoePathGraph::MoePathGraph
MoePathGraph::MoePathGraph() {
    if (!pendingE17::Mem_FindHeap("Pathfinding", &m_heap))
        pendingE17::Mem_CreateHeap(0x4000000, "Pathfinding", &m_heap);
    ++s_graphCount;
}

// MA 0x0021ae30 MoePathGraph::`scalar deleting destructor'
// MA 0x0021abf0 MoePathGraph::~MoePathGraph
MoePathGraph::~MoePathGraph() {
    clear();
    --s_graphCount;
    if (s_graphCount == 0 && pendingE17::Mem_FindHeap("Pathfinding", nullptr))
        pendingE17::Mem_DestroyHeap(m_heap);
}

// The `new LQTSDS(origin, 4096, 7)` of Load, Reset and AddNode: null when
// the allocation gives nothing.
void MoePathGraph::makeSpatialDatabase() {
    void* memory = pendingE17::LQTSDS_operatorNew(0x24);
    m_sds = memory != nullptr ? pendingE17::LQTSDS_LQTSDS(memory, Vec3(0.0f, 0.0f, 0.0f), kSdsSize, kSdsDepth)
                              : nullptr;
}

// MA 0x0021ab00 (MoePathGraph vtable slot 1)
bool MoePathGraph::reset() {
    clear();
    makeSpatialDatabase();
    return true;
}

// MA 0x0021ae50 MoePathGraph::Load
bool MoePathGraph::load(std::string_view path) {
    fmt::IniFile ini;
    clear();
    makeSpatialDatabase();
    const bool loaded = pendingE17::IniFile_Load(ini, path);
    return finishLoad(ini, loaded);
}

bool MoePathGraph::loadBytes(std::span<const std::byte> file) {
    fmt::IniFile ini;
    clear();
    makeSpatialDatabase();
    ini.parse(file);
    return finishLoad(ini, true);
}

// MA 0x0021ae50 MoePathGraph::Load, from the file's load on.
bool MoePathGraph::finishLoad(fmt::IniFile& ini, bool loaded) {
    if (loaded && readQuadrants(ini) && readNodes(ini)) {
        computeMaxId();
        (void)memoryUsage(); // computed and discarded, as in the original
        if (!kToolsBuild)
            m_nodes.clear();
        m_byId.clear();
        return true;
    }
    clear();
    return false;
}

// MA 0x00219e70 MoePathGraph::Save
bool MoePathGraph::save(std::string_view path) {
    fmt::IniFile ini;
    const auto nodeCount = static_cast<std::int32_t>(m_nodes.size());
    const auto quadrantCount = static_cast<std::int32_t>(m_quadrants.size());
    pendingE17::IniFile_AddSection(ini, "[Params]");
    pendingE17::IniFile_AddLine(ini, "Nodes:", "Number of nodes", std::format("{}", nodeCount));
    pendingE17::IniFile_AddLine(ini, "Quadrants:", "Number of quadrants", std::format("{}", quadrantCount));
    pendingE17::IniFile_AddSection(ini, "[Nodes]");
    for (std::int32_t i = 0; i < nodeCount; ++i)
        if (!m_nodes[static_cast<std::size_t>(i)]->write(ini))
            return false;
    pendingE17::IniFile_AddSection(ini, "[Quadrants]");
    for (std::int32_t i = 0; i < quadrantCount; ++i)
        if (!m_quadrants[static_cast<std::size_t>(i)]->write(ini))
            return false;
    return pendingE17::IniFile_Save(ini, path);
}

// MA 0x0021a720
void MoePathGraph::clear() {
    // The original deletes what its spatial database holds (QueryAll, slot
    // 8), every node added, with a bare operator delete; the graph's own
    // storage stands in for it.
    m_storage.clear();
    m_quadrants.clear();
    if (m_sds != nullptr)
        pendingE17::LQTSDS_delete(m_sds);
    m_sds = nullptr;
    m_nodes.clear();
    m_byId.clear();
    m_maxId = 0;
}

// MA 0x0021a890
MoePathNode* MoePathGraph::addNode(std::unique_ptr<MoePathNode> owned) {
    MoePathNode* node = owned.get();
    m_storage.push_back(std::move(owned));
    if (node->m_id == 0)
        node->m_id = ++m_maxId;
    m_nodes.push_back(node);
    if (m_sds == nullptr)
        makeSpatialDatabase();
    if (m_sds != nullptr) {
        const Vec3 position = node->m_position;
        node->m_sdsHandle = pendingE17::LQTSDS_Insert(m_sds, node, position, kNodeRadius, 0);
    }
    return node;
}

void MoePathGraph::destroyNode(MoePathNode* node) {
    const auto it = std::ranges::find_if(m_storage, [node](const auto& p) { return p.get() == node; });
    if (it != m_storage.end())
        m_storage.erase(it);
}

// MA 0x0021a070
void MoePathGraph::removeNode(MoePathNode* node) {
    if (m_sds != nullptr)
        pendingE17::LQTSDS_Remove(m_sds, node->m_sdsHandle);
    const std::size_t nodeCount = m_nodes.size();
    for (std::size_t i = 0; i < nodeCount; ++i)
        m_nodes[i]->removeNeighbour(node);
    const std::size_t quadrantCount = m_quadrants.size();
    for (std::size_t i = 0; i < quadrantCount; ++i)
        m_quadrants[i]->removeEntry(node);
    const auto it = std::ranges::find(m_nodes, node);
    if (it == m_nodes.end())
        return;
    destroyNode(node);
    m_nodes.erase(it);
}

// MA 0x00219fb0
void MoePathGraph::forEachNode(NodeVisitor visit, void* context) const {
    for (MoePathNode* node : m_nodes)
        if (!visit(node, context))
            return;
}

// MA 0x0021a130
MoePathNode* MoePathGraph::nodeById(std::int32_t id) const {
    const auto it = m_byId.find(id);
    return it != m_byId.end() ? it->second : nullptr;
}

// MA 0x0021a340
MoePathNode* MoePathGraph::nodeOrQuadrantById(std::int32_t id) const {
    const auto it = m_byId.find(id);
    if (it != m_byId.end() && it->second != nullptr)
        return it->second;
    return quadrantById(id);
}

// MA 0x00219dd0
MoePathQuadrant* MoePathGraph::quadrantById(std::int32_t id) const {
    for (const auto& quadrant : m_quadrants)
        if (quadrant->m_id == id)
            return quadrant.get();
    return nullptr;
}

// MA 0x00219e10
std::int32_t MoePathGraph::computeMaxId() {
    m_maxId = 0;
    for (const MoePathNode* node : m_nodes)
        if (m_maxId < node->m_id)
            m_maxId = node->m_id;
    for (const auto& quadrant : m_quadrants)
        if (m_maxId < quadrant->m_id)
            m_maxId = quadrant->m_id;
    return m_maxId;
}

// MA 0x0021a170 MoePathGraph::FindNearestNode
MoePathNode* MoePathGraph::findNearestNode(const Vec3& position, std::int32_t type, float radius) const {
    if (m_sds == nullptr)
        return nullptr;
    std::vector<void*>& found = queryScratch();
    found.clear();
    pendingE17::LQTSDS_QuerySphere(m_sds, position, radius, found);
    MoePathNode* best = nullptr;
    float bestDistance = kFarAway;
    for (void* object : found) {
        auto* node = static_cast<MoePathNode*>(object);
        if (node == nullptr || (type != 0 && node->m_type != type))
            continue;
        const X87 d = pathDistance(node->m_position, position);
        if (d < static_cast<X87>(bestDistance)) {
            bestDistance = static_cast<float>(d);
            best = node;
        }
    }
    // A radius of 0 (an ordered compare: NaN checks) takes the nearest at
    // any distance.
    if (!(radius == 0.0f) && best != nullptr) {
        const X87 d = pathDistance(best->m_position, position);
        if (!(d < static_cast<X87>(radius) || d == static_cast<X87>(radius)))
            return nullptr;
    }
    return best;
}

// MA 0x0021a2e0
void MoePathGraph::setTypeOfOwnedNodes(std::int32_t ownerUid, const Vec3& position, float radius,
                                       std::int32_t type) {
    if (m_sds == nullptr)
        return;
    std::vector<void*>& found = queryScratch();
    found.clear();
    pendingE17::LQTSDS_QuerySphere(m_sds, position, radius, found);
    for (void* object : found) {
        auto* node = static_cast<MoePathNode*>(object);
        if (node != nullptr && node->m_ownerUid == ownerUid)
            node->m_type = type;
    }
}

// MA 0x00219ff0
std::int32_t MoePathGraph::memoryUsage() const {
    std::int32_t total = 0x3c;
    if (m_sds != nullptr)
        total = pendingE17::LQTSDS_GetMemoryUsage(m_sds) + 0x3c;
    for (const auto& quadrant : m_quadrants)
        if (quadrant != nullptr)
            total += quadrant->memoryUsage();
    for (const MoePathNode* node : m_nodes)
        if (node != nullptr)
            total += node->memoryUsage();
    return total + static_cast<std::int32_t>(m_quadrants.size()) * 4;
}

// MA 0x0021a990 MoePathGraph::ReadQuadrants
bool MoePathGraph::readQuadrants(fmt::IniFile& ini) {
    if (!ini.findSection("[Params]"))
        return false;
    // The original's count is uninitialised when the value is empty (-1).
    std::int32_t count = 0;
    if (ini.scan("Quadrants:", "%d", &count) == 0 || !ini.findSection("[Quadrants]"))
        return false;
    for (std::int32_t i = 0; i < count; ++i) {
        auto quadrant = std::make_unique<MoePathQuadrant>();
        if (!quadrant->read(ini))
            return false;
        m_quadrants.push_back(std::move(quadrant));
    }
    for (std::int32_t i = 0; i < count; ++i) {
        MoePathQuadrant& quadrant = *m_quadrants[static_cast<std::size_t>(i)];
        quadrant.linkNeighbours(*this);
        quadrant.linkEntries(*this);
    }
    return true;
}

// MA 0x0021aca0 MoePathGraph::ReadNodes
bool MoePathGraph::readNodes(fmt::IniFile& ini) {
    if (!ini.findSection("[Params]"))
        return false;
    // The original scans the count into its argument's slot, so an empty
    // value (-1) leaves the IniFile's address there.
    std::int32_t count = 0;
    if (ini.scan("Nodes:", "%d", &count) == 0 || !ini.findSection("[Nodes]"))
        return false;
    for (std::int32_t i = 0; i < count; ++i) {
        auto owned = std::make_unique<MoePathNode>();
        if (!owned->read(ini))
            return false;
        MoePathNode* node = addNode(std::move(owned));
        m_byId[node->m_id] = node; // MA 0x0021ab80, the id hash's operator[]
    }
    for (std::int32_t i = 0; i < count; ++i)
        m_nodes[static_cast<std::size_t>(i)]->linkNeighbours(*this);
    return true;
}

} // namespace ma::engine
