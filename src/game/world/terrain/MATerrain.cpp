#include "game/world/terrain/MATerrain.h"

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/scene/SceneMgr.h"
#include "engine/terrain/Terrain.h"
#include "engine/terrain/TerrainSceneNode.h"
#include "game/world/World.h"
#include "game/world/terrain/G17Pending.h"
#include "moe/ClassTables.h"
#include "moe/PropertyBag.h"
#include "moe/Variant.h"
#include "vfs/FileManager.h"

#include <cstddef>
#include <format>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

namespace {

// MA 0x00387d28: a terrain is active (Activate made one, OnRemove clears it).
bool g_terrainActive = false;
// MA 0x00387d38: the terrain Activate made.
engine::Terrain* g_terrain = nullptr;
// MA 0x00387d34: the MATerrain that made it.
MATerrain* g_terrainEntity = nullptr;

// A string key as the loaders assign it: Variant::AsString's characters up to
// the first NUL (assign(first, first + strlen)).
std::string cString(const Variant& value) {
    std::string s = value.asString();
    const std::size_t nul = s.find('\0');
    if (nul != std::string::npos)
        s.resize(nul);
    return s;
}

// MA 0x00024920 File::Exists on the game's file manager (the original's
// FileManager singleton; OpenMA: the World's default one, which the
// application sets). Nothing exists without one.
bool fileExists(const std::string& path) {
    const vfs::FileManager* files = World::defaultFileManager();
    return files != nullptr && files->exists(path);
}

} // namespace

// MA 0x000debc0 MATerrain::MATerrain
MATerrain::MATerrain() {
    m_byte80 = 1;
    m_flags =
        (m_flags & ~(engine::moe_flag::Templated | engine::moe_flag::SetLike)) | engine::moe_flag::Group;
    MoeEntity::setCollidable(true); // MA 0x0006d820, called directly
}

// MA 0x000deda0 MATerrain::Create
std::unique_ptr<MoeEntity> MATerrain::create() {
    return std::make_unique<MATerrain>();
}

// MA 0x000dee50 (scalar deleting), MA 0x000decd0 MATerrain::~MATerrain
MATerrain::~MATerrain() {
    m_heightBitmap.reset();
    // OpenMA: see the header. In the original the library always runs
    // OnRemove first, which leaves nothing here.
    if (m_terrain != nullptr) {
        if (g_terrain == m_terrain.get()) {
            g_terrain = nullptr;
            g_terrainActive = false;
        }
        if (m_node != nullptr)
            m_node->destroyTree();
        m_node = nullptr;
        m_terrain.reset();
    }
    if (g_terrainEntity == this)
        g_terrainEntity = nullptr;
}

// MA 0x000dee70 MATerrain::Validate (assembly read)
bool MATerrain::validate(void* context, std::string& error) {
    if (!MAEntity::validate(context, error)) // MA 0x00103f50
        return false;
    // MA 0x00071640: the library's root. OpenMA: without a library there is
    // no root (the original reads through a null pointer).
    MoeEntity* root = m_library != nullptr ? m_library->root() : nullptr;
    if (parent() != root) {
        error = "MATerrain parent must be the root node";
        return false;
    }
    // Slot 20's class info's name, counted in the library (MA 0x0006cca0).
    if (m_library != nullptr && m_library->countOfClassName(classInfo()->name) > 1) {
        error = "Only one MATerrain can exist in the database";
        return false;
    }
    if (!m_baseMapName.empty() && !fileExists(m_baseMapName)) {
        error = std::format("'Base Texture' file is not found '{}'", m_baseMapName);
        return false;
    }
    if (!m_detailMapName.empty() && !fileExists(m_detailMapName)) {
        error = std::format("'Detail Texture' file is not found '{}'", m_detailMapName);
        return false;
    }
    if (!m_detailMap1Name.empty() && !fileExists(m_detailMap1Name)) {
        error = std::format("'Detail Texture 1' file is not found '{}'", m_detailMap1Name);
        return false;
    }
    return true;
}

// MA 0x000de5e0 (named maybe_MATerrain::CanParent; assembly read)
bool MATerrain::isValidParent(MoeEntity* parent) {
    if (parent == nullptr)
        return false;
    // MA 0x00071640 on the parent's library (+0x68): its root. OpenMA: a
    // parent without a library is no root.
    const engine::MoeEntityLibrary* library = parent->library();
    if (library == nullptr || parent != library->root())
        return false;
    for (const MoeEntity* c = parent->child(); c != nullptr; c = c->sibling())
        if (c->isKindOf(classId("MATerrain")))
            return false;
    return MAEntity::isValidParent(parent); // MA 0x00070d30 (true)
}

// MA 0x000de5d0
const char* MATerrain::typeName() const {
    return "Terrain";
}

// MA 0x000dea40 MATerrain::Activate (assembly read)
bool MATerrain::activate() {
    if (!MAEntity::activate()) // MA 0x00103500
        return false;
    if (g_terrainActive)
        return true;
    g_terrainActive = true;
    m_terrain = std::make_unique<engine::Terrain>();    // operator new 0x51dc, MA 0x000662b0
    World& world = World::get();                        // MA 0x000cb000
    engine::mgD3DRenderer* renderer = world.renderer(); // MA 0x000c6eb0 (+0x28)
    engine::SceneMgr* scene = world.sceneMgr();         // MA 0x0002fba0 (+0x14)
    // The "SceneMgr\SceneNode" heap (MA 0x003683ac, made on first use), 0x180
    // bytes, MA 0x002136b0 TerrainSceneNode::TerrainSceneNode(scene, renderer,
    // terrain). The scene owns the node once added; OnRemove's DestroyTree
    // deletes it.
    m_node = new engine::TerrainSceneNode(scene, renderer, m_terrain.get());
    if (scene != nullptr)                            // OpenMA: the original has a scene manager here
        scene->addToScene(m_node, 0, false);         // MA 0x0004b670
    m_node->setOwner(static_cast<MoeEntity*>(this)); // MA 0x0004c160
    g_terrain = m_terrain.get();
    g_terrainEntity = this;
    m_terrain->setLighting(true); // MA 0x00066ed0
    applySettings();              // MA 0x000de8a0
    m_terrain->initialize();      // MA 0x00064cf0
    return true;
}

// MA 0x000de640 (named MATerrain::Deactivate; assembly read)
void MATerrain::onRemove() {
    MAEntity::onRemove(); // MA 0x00070d20
    if (m_terrain == nullptr || !g_terrainActive)
        return;
    g_terrainActive = false;
    m_terrain->shutdown();         // MA 0x00066a90
    m_terrain.reset();             // MA 0x00067900, operator delete
    (void)World::get().sceneMgr(); // MA 0x0002fba0, the answer not used
    if (m_node != nullptr)         // OpenMA: the original calls through it
        m_node->destroyTree();     // slot 4 (+0x10)
    m_node = nullptr;
    g_terrain = nullptr;
}

// MA 0x000de340 MATerrain::GetClassInfo
const moe::ClassInfo* MATerrain::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MATerrain");
    return info;
}

// MA 0x000df550 MATerrain::SaveProperties
bool MATerrain::saveProperties(moe::PropertyBag& bag) {
    bag.set("TerrainWorldScale", Variant::makeFloat(m_spacing));
    bag.set("TerrainCellSize", Variant::makeInt32(m_cellVerts));
    bag.set("TerrainMinHeight", Variant::makeFloat(m_minHeight));
    bag.set("TerrainMaxHeight", Variant::makeFloat(m_maxHeight));
    bag.set("TerrainDetailMult", Variant::makeFloat(m_detailMultiplier));
    bag.set("TerrainDetailBlend", Variant::makeFloat(m_detailBlend));
    bag.set("TerrainDetailModulate", Variant::makeInt32(m_detailModulate ? 1 : 0));
    bag.set("TerrainHeightMap", Variant::makeString(m_heightMapName));
    bag.set("TerrainBaseMap", Variant::makeString(m_baseMapName));
    bag.set("TerrainDetailMap", Variant::makeString(m_detailMapName));
    bag.set("TerrainDetailMap 1", Variant::makeString(m_detailMap1Name));
    bag.set("TerrainCurve", Variant::makeString(m_curveName));
    if (g_terrain != nullptr) // the terrain's bitmap (+0x8f0), MA 0x001fd710
        bag.set("TerrainHeight Field", g17_pending::mgBitmap_saveToVariant(g_terrain->heightBitmap()));
    return MAEntity::saveProperties(bag); // MA 0x00103ae0
}

// MA 0x000dfc90 MATerrain::LoadProperties (assembly read). AsFloat's x87
// result is stored as a float.
bool MATerrain::loadProperties(const moe::PropertyBag& bag) {
    m_spacing = bag.get("TerrainWorldScale", Variant::makeFloat(m_spacing)).asFloat();
    m_cellVerts = bag.get("TerrainCellSize", Variant::makeInt32(m_cellVerts)).asInt32();
    m_minHeight = bag.get("TerrainMinHeight", Variant::makeFloat(m_minHeight)).asFloat();
    m_maxHeight = bag.get("TerrainMaxHeight", Variant::makeFloat(m_maxHeight)).asFloat();
    m_detailMultiplier = bag.get("TerrainDetailMult", Variant::makeFloat(m_detailMultiplier)).asFloat();
    m_detailBlend = bag.get("TerrainDetailBlend", Variant::makeFloat(m_detailBlend)).asFloat();
    m_detailModulate =
        bag.get("TerrainDetailModulate", Variant::makeInt32(m_detailModulate ? 1 : 0)).asUInt32() != 0;
    m_heightMapName = cString(bag.get("TerrainHeightMap", Variant::makeString(m_heightMapName)));
    m_baseMapName = cString(bag.get("TerrainBaseMap", Variant::makeString(m_baseMapName)));
    m_detailMapName = cString(bag.get("TerrainDetailMap", Variant::makeString(m_detailMapName)));
    m_detailMap1Name = cString(bag.get("TerrainDetailMap 1", Variant::makeString(m_detailMap1Name)));
    m_curveName = cString(bag.get("TerrainCurve", Variant::makeString(m_curveName)));
    // (The original copies the value, MA 0x00023b70 Variant::Assign.)
    const Variant none;
    const Variant& field = bag.get("TerrainHeight Field", none);
    if (field.type() == moe::VariantType::Blob) {
        m_heightBitmap.reset();
        // MA 0x001fd8b0 mgBitmap::LoadFromVariant(field, 0): an empty blob
        // fails (MA 0x001fd780), else MA 0x001fd2c0 ReadMGP.
        std::optional<fmt::PicImage> bitmap;
        if (!field.blob().empty())
            bitmap = fmt::readPic(field.blob(), 0);
        if (bitmap) {
            m_heightBitmap = std::make_unique<fmt::PicImage>(std::move(*bitmap));
            applyHeightBitmap(); // MA 0x000de500
        }
    }
    applySettings(); // MA 0x000de8a0
    return true;
}

// MA 0x000de500 MATerrain::ApplyHeightBitmap
void MATerrain::applyHeightBitmap() {
    if (m_terrain != nullptr && m_heightBitmap != nullptr) {
        m_terrain->setHeightBitmap(*m_heightBitmap); // MA 0x00066f10
        m_heightBitmap.reset();                      // its slot 0 (deleting)
    }
    if (m_terrain != nullptr) {
        std::int32_t width = 0;
        std::int32_t depth = 0;
        m_terrain->vertexDims(&width, &depth); // MA 0x000611f0
        // MA 0x000612c0 Terrain::GetCellVerts, read for each division.
        const std::int32_t cellVerts = m_terrain->cellVerts();
        m_cellsX = cellVerts != 0 ? width / cellVerts : 0;
        m_cellsZ = cellVerts != 0 ? depth / cellVerts : 0;
    }
}

// MA 0x000de8a0 MATerrain::ApplySettings
void MATerrain::applySettings() {
    if (m_terrain == nullptr)
        return;
    m_terrain->setSampleSpacing(m_spacing);             // MA 0x00066dc0
    m_terrain->setCellVerts(m_cellVerts);               // MA 0x00066e80
    m_terrain->setMinHeight(m_minHeight);               // MA 0x00066e00
    m_terrain->setMaxHeight(m_maxHeight);               // MA 0x00066e40
    m_terrain->setDetailMultiplier(m_detailMultiplier); // +0x888
    m_terrain->setDetailBlend(m_detailBlend);           // +0x88c
    m_terrain->setDetailModulate(m_detailModulate);     // MA 0x00064560
    m_terrain->setBaseTexture(m_baseMapName);           // MA 0x000670e0
    m_terrain->setDetailTexture(m_detailMapName);       // MA 0x000671a0
    m_terrain->setDetailTexture1(m_detailMap1Name);     // MA 0x00067260
    applyHeightBitmap();
}

// MA 0x000de590 MATerrain::GetHeight
X87 MATerrain::getHeight(const Vec3& position) {
    if (g_terrain == nullptr)
        return 0.0;
    Vec3 p = position;
    return g_terrain->getHeight(p); // MA 0x000628a0
}

// MA 0x000de970 MATerrain::GetHeightXZ
X87 MATerrain::getHeightXZ(float x, float z) {
    if (g_terrain == nullptr)
        return 0.0;
    Vec3 p{x, 0.0f, z};
    return g_terrain->getHeight(p);
}

// MA 0x000de9d0 MATerrain::GetNormal
void MATerrain::getNormal(Vec3& out, const Vec3& position) {
    if (g_terrain == nullptr) {
        out = Vec3{0.0f, 0.0f, 0.0f};
        return;
    }
    Vec3 p = position;
    Vec3 normal{0.0f, 0.0f, 0.0f};            // OpenMA: see the header
    g_terrain->getHeightAndNormal(p, normal); // MA 0x00062ad0
    out = normal;
}

engine::Terrain* MATerrain::terrain() {
    return g_terrain;
}

MATerrain* MATerrain::instance() {
    return g_terrainEntity;
}

} // namespace ma::game
