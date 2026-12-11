#include "game/fx/DecalMgr.h"

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntity.h"
#include "engine/scene/Object3D.h"
#include "engine/scene/SceneQuery.h"
#include "engine/terrain/Terrain.h"
#include "game/entity/MACorporal.h"
#include "game/fx/Decal.h"
#include "game/world/World.h"
#include "game/world/roads/MARoad.h"
#include "game/world/terrain/MATerrain.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
namespace {

DecalMgr* g_decalMgr = nullptr; // 0x00387c30

// MA 0x00311068: how far a decal sits off the surface it is stamped on.
constexpr float kSurfaceOffset = 0.02f;
// MA 0x002ecebc: the largest decal Stamp makes.
constexpr float kMaxSize = 1000.0f;
// MA 0x002ea128: degrees to radians.
constexpr float kDegreesToRadians = 0.017453292f;
// The ray lengths of StampOnNode (an immediate) and StampOnTerrain.
constexpr float kNodeRayLength = 200.0f;
constexpr float kTerrainRayLength = 500.0f;

} // namespace

// MA 0x000cc060 DecalMgr::Get (a 100-byte block of the default heap)
DecalMgr* DecalMgr::get() {
    if (g_decalMgr == nullptr)
        g_decalMgr = new DecalMgr();
    return g_decalMgr;
}

DecalMgr* DecalMgr::instance() {
    return g_decalMgr;
}

// MA 0x00182260 DecalMgr::ClearSingleton
void DecalMgr::clearSingleton() {
    g_decalMgr = nullptr;
}

// MA 0x00182620 DecalMgr::DecalMgr. The list's STLport set-up (MA
// 0x001822f0, 0x00182270 and the unwind funclet 0x001823d2) is std::deque's.
DecalMgr::DecalMgr() {
    g_decalMgr = this;
    m_max = kDefaultMax;
    m_enabled = true;
    setDecalMeshPool(&m_pool); // MA 0x0018d860
}

// MA 0x00182520 DecalMgr::~DecalMgr. The original clears the singleton after
// the list (MA 0x0006f040, the deque's destructor) and the pool (MA
// 0x00195b50) are destroyed; nothing reads it in between.
DecalMgr::~DecalMgr() {
    deleteAll();
    g_decalMgr = nullptr;
    // OpenMA: the original leaves 0x00389440 pointing at the destroyed pool
    // until the next manager is made; a decal outliving the manager would
    // use it. The port forgets it instead.
    if (decalMeshPool() == &m_pool)
        setDecalMeshPool(nullptr);
}

// MA 0x00182470 DecalMgr::DeleteAll
void DecalMgr::deleteAll() {
    std::size_t count = m_decals.size();
    while (count != 0) {
        delete m_decals.front(); // slot 0 (deleting), when not null
        m_decals.pop_front();
        --count;
    }
}

// MA 0x00182580 DecalMgr::Add
bool DecalMgr::add(Decal* decal) {
    // OpenMA: an empty list has no oldest decal (only a maximum of 0 or less
    // could ask for one).
    if (m_max <= static_cast<std::int32_t>(m_decals.size()) && !m_decals.empty()) {
        delete m_decals.front();
        m_decals.pop_front(); // MA 0x00045f10 (the deque's pop_front)
    }
    m_decals.push_back(decal); // MA 0x00182400 when a block is full
    return true;
}

// MA 0x001826b0 DecalMgr::CreateSurfaceDecal
Decal* DecalMgr::createSurfaceDecal(const Vec3& point, const Vec3& normal, engine::Object3D* node,
                                    engine::mgMaterialBase* material, float size, float angle,
                                    bool conforming) {
    if (conforming)
        return nullptr;
    if (node == nullptr || node->type() != engine::SceneNodeType::Object3D) // +0x1c == 3
        return nullptr;
    // z's product stays unrounded; y's and x's are stored first.
    const X87 offsetZ = static_cast<X87>(normal.z) * kSurfaceOffset;
    const auto offsetY = static_cast<float>(static_cast<X87>(normal.y) * kSurfaceOffset);
    const auto offsetX = static_cast<float>(static_cast<X87>(normal.x) * kSurfaceOffset);
    const Vec3 at{offsetX + point.x, offsetY + point.y, static_cast<float>(offsetZ + point.z)};
    // A 0xc-byte block of the "MA\Decals" heap.
    Decal* decal = new SurfaceDecal(node, material, at, normal, size, angle); // MA 0x001964a0
    add(decal);
    return decal;
}

// MA 0x00182800 DecalMgr::CreateTerrainDecal
Decal* DecalMgr::createTerrainDecal(const Vec3& point, engine::Terrain* terrain,
                                    engine::mgMaterialBase* material, float size, float angle,
                                    bool conforming) {
    const Vec3 at{point.x, point.y + kSurfaceOffset, point.z};
    engine::SceneMgr* sceneMgr = World::get().sceneMgr(); // MA 0x0002fba0 (+0x14)
    if (!conforming) {
        // A 0xc-byte block of the "MA\Decals" heap.
        Decal* decal = new TerrainDecal(terrain, sceneMgr, material, at, size, angle); // MA 0x00197300
        add(decal);
        return decal;
    }
    // A 0x34-byte block; the caller owns it.
    return new ConformingTerrainDecal(terrain, sceneMgr, material, at, size, angle); // MA 0x001966f0
}

// MA 0x001829a0 DecalMgr::StampOnNode
Decal* DecalMgr::stampOnNode(const Ray& ray, engine::SceneNode* node, engine::mgMaterialBase* material,
                             float size, float angle, bool conforming) {
    if (conforming)
        return nullptr;
    if (node == nullptr) // OpenMA: no road node while unit G13 is pending
        return nullptr;
    engine::SceneQuery query;
    query.initRay(ray, kNodeRayLength); // MA 0x00051f70
    query.type = static_cast<std::int32_t>(engine::SceneQueryType::Type3);
    query.wantDetails = true;
    engine::SceneQueryResult result;
    if (!node->intersect(query, result)) // slot 26
        return nullptr;
    engine::SceneNode* hit = result.leaf;
    if (hit == nullptr || hit->type() != engine::SceneNodeType::Object3D)
        return nullptr;
    const Vec3 point = ray.pointAt(result.distance); // MA 0x001f7d50
    return createSurfaceDecal(point, result.point, static_cast<engine::Object3D*>(hit), material, size, angle,
                              false);
}

// MA 0x00182a70 DecalMgr::StampOnTerrain
Decal* DecalMgr::stampOnTerrain(const Ray& ray, engine::Terrain* terrain, engine::mgMaterialBase* material,
                                float size, float angle, bool conforming) {
    float length = kTerrainRayLength;
    if (terrain == nullptr || !terrain->rayIntersect(ray, &length)) // MA 0x00064d50
        return nullptr;
    const Vec3 point = ray.pointAt(length); // MA 0x001f7d50
    return createTerrainDecal(point, terrain, material, size, angle, conforming);
}

// MA 0x00182ae0 DecalMgr::Stamp
Decal* DecalMgr::stamp(const Ray& ray, MoeEntity* hit, engine::mgMaterialBase* material, float size,
                       float angleDegrees, bool conforming) {
    if (!m_enabled)
        return nullptr;
    if (size > kMaxSize) // an ordered compare: a NaN size goes on
        return nullptr;
    const auto angle = static_cast<float>(static_cast<X87>(angleDegrees) * kDegreesToRadians);
    if (hit == nullptr) // OpenMA: the original assumes an entity
        return nullptr;
    if (hit->isKindOf(classId("MATerrain"))) // 0x00387d30
        return stampOnTerrain(ray, MATerrain::terrain(), material, size, angle,
                              conforming); // 0x00387d38
    if (!hit->hasFlag(engine::moe_flag::ExecuteEnabled))
        return nullptr;
    if (hit->isKindOf(classId("MARoad"))) // 0x00388c18
        return stampOnNode(ray, static_cast<MARoad*>(hit)->modelNode(), material, size, angle,
                           conforming);         // MA 0x0011d1c0
    if (hit->isKindOf(classId("MACorporal"))) { // 0x00387df4
        const MACorporal* corporal = asCorporal(hit);
        return stampOnNode(ray, corporal != nullptr ? corporal->sceneNode() : nullptr, material, size, angle,
                           conforming); // +0xa8
    }
    return nullptr;
}

// MA 0x00182be0 DecalMgr::StampManaged
bool DecalMgr::stampManaged(const Ray& ray, MoeEntity* hit, engine::mgMaterialBase* material, float size,
                            float angleDegrees) {
    return stamp(ray, hit, material, size, angleDegrees, false) != nullptr;
}

// MA 0x00182c10 DecalMgr::StampConforming
Decal* DecalMgr::stampConforming(const Ray& ray, MoeEntity* hit, engine::mgMaterialBase* material, float size,
                                 float angleDegrees) {
    return stamp(ray, hit, material, size, angleDegrees, true);
}

} // namespace ma::game
