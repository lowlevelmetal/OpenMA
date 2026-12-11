#include "game/ai/MAPathDB.h"

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "game/ai/MAPathGraph.h"
#include "game/world/Game.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"
#include "vfs/StreamIO.h"

#include <vector>

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

namespace {

// 0x00388e10: the MAPathDB constructed last. The constructor writes it and
// nothing reads it.
MAPathDB* g_lastConstructed = nullptr;

// A string key as LoadProperties assigns it: Variant::AsString's characters
// up to the first NUL (assign(first, first + strlen)).
std::string cString(const Variant& value) {
    std::string s = value.asString();
    const std::size_t nul = s.find('\0');
    if (nul != std::string::npos)
        s.resize(nul);
    return s;
}

// A graph's slot 2 (MA 0x0021ae50 MoePathGraph::Load) with the file read by
// IniFile::Load (MA 0x001ff510) through the game's file manager. OpenMA:
// the read is done here, through the World's file manager (FileManager::Get
// in the original), and the bytes handed to the graph (E17's
// MoePathGraph::loadBytes, the same load from the read on); without a file
// manager the graph's own Load runs, which cannot read yet (E17's pending
// IniFile::Load) and fails.
bool loadGraph(MAPathGraph& graph, const std::string& path) {
    World* world = World::instance();
    vfs::FileManager* files = world != nullptr && world->fileManager() != nullptr
                                  ? world->fileManager()
                                  : World::defaultFileManager();
    if (files == nullptr)
        return graph.load(path);
    vfs::StreamIO stream;
    if (!stream.open(files, path, vfs::StreamIO::kRead | vfs::StreamIO::kWholeFile)) {
        graph.clear(); // what Load leaves after a failed read
        return false;
    }
    std::vector<std::byte> bytes(stream.size());
    if (!bytes.empty() && stream.read(bytes) != bytes.size()) {
        graph.clear();
        return false;
    }
    stream.close();
    return graph.loadBytes(bytes);
}

} // namespace

// MA 0x00132c10 MAPathDB::MAPathDB
MAPathDB::MAPathDB() {
    m_flags |= engine::moe_flag::Group;
    g_lastConstructed = this;
}

// MA 0x00132de0 MAPathDB::Create
std::unique_ptr<MoeEntity> MAPathDB::create() {
    return std::make_unique<MAPathDB>();
}

// MA 0x00132e90 MAPathDB::ScalarDeletingDtor, MA 0x00132cc0. OpenMA: the
// graphs are owned, so a database destroyed without its removal (the
// original leaks them then) frees them as well, and the current database
// (0x00387ae8, which the original leaves dangling until the level unload
// clears it) and the static 0x00388e10 forget it.
MAPathDB::~MAPathDB() {
    if (g_lastConstructed == this)
        g_lastConstructed = nullptr;
    if (game_state::currentPathDb() == this)
        game_state::setCurrentPathDb(nullptr);
}

// MA 0x00132eb0 (named maybe_MAPathDB::PostLoad)
bool MAPathDB::validate(void* context, std::string& error) {
    if (!MAEntity::validate(context, error)) // MA 0x00103f50
        return false;
    // OpenMA: an entity outside a library passes (the original's always has one).
    if (library() == nullptr || library()->countOfClassName(classInfo()->name) < 2) // MA 0x0006cca0
        return true;
    error = "Only one MAPathDB can exist in the database";
    return false;
}

// MA 0x00132d40 MAPathDB::IsValidParent. The count is this entity's
// library's (+0x68). OpenMA: an entity outside a library counts none.
bool MAPathDB::isValidParent(MoeEntity* parent) {
    const bool none = library() == nullptr || library()->countOfClassName(classInfo()->name) < 1;
    if (!none)
        return false;
    return MoeEntity::isValidParent(parent); // MA 0x00070d30
}

// MA 0x00132a70
const char* MAPathDB::typeName() const {
    return "Pathfinding Data";
}

// MA 0x00132a80 (named maybe_MAPathDB::Activate). The graphs made before a
// failed load stay until the removal, as in the original.
bool MAPathDB::activate() {
    if (!MAEntity::activate()) // MA 0x00103500
        return false;
    m_mechGraph = std::make_unique<MAPathGraph>(); // MA 0x0018f000
    m_roadGraph = std::make_unique<MAPathGraph>();
    if (!m_mechMap.empty() && !loadGraph(*m_mechGraph, m_mechMap)) // slot 2, MA 0x0021ae50
        return false;
    if (!m_roadMap.empty() && !loadGraph(*m_roadGraph, m_roadMap))
        return false;
    game_state::setCurrentPathDb(this); // 0x00387ae8
    return true;
}

// MA 0x001329a0 (named maybe_MAPathDB::Deactivate)
void MAPathDB::onRemove() {
    MAEntity::onRemove(); // MA 0x00070d20
    if (m_mechGraph) {
        m_mechGraph->clear(); // MA 0x0021a720
        m_mechGraph.reset();  // slot 0
    }
    if (m_roadGraph) {
        m_roadGraph->clear();
        m_roadGraph.reset();
    }
}

// MA 0x00132990 MAPathDB::GetClassInfo
const moe::ClassInfo* MAPathDB::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAPathDB");
    return info;
}

// MA 0x00133020 MAPathDB::SaveProperties
bool MAPathDB::saveProperties(moe::PropertyBag& bag) {
    bag.set("Mech Map", Variant::makeString(m_mechMap));
    bag.set("Road Map", Variant::makeString(m_roadMap));
    return MAEntity::saveProperties(bag); // MA 0x00103ae0
}

// MA 0x00133150 MAPathDB::LoadProperties
bool MAPathDB::loadProperties(const moe::PropertyBag& bag) {
    m_mechMap = cString(bag.get("Mech Map", Variant::makeString(m_mechMap)));
    m_roadMap = cString(bag.get("Road Map", Variant::makeString(m_roadMap)));
    return MAEntity::loadProperties(bag); // MA 0x00103ff0
}

// MA 0x00132be0 MAPathDB::GetGraph
engine::MoePathGraph* MAPathDB::graph(std::int32_t index) const {
    if (index == kMechMap)
        return m_mechGraph.get();
    if (index == kRoadMap)
        return m_roadGraph.get();
    return nullptr;
}

MAPathDB* MAPathDB::current() {
    return static_cast<MAPathDB*>(game_state::currentPathDb());
}

} // namespace ma::game
