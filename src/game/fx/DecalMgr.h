#pragma once

// The decal manager (unit G09; local/re/maps/fx.md 10): a singleton
// (0x00387c30, 100 bytes, made on first use by MA 0x000cc060 DecalMgr::Get
// and deleted by Game::UnloadLevel) that stamps decals where a ray meets the
// terrain or a mesh, owns the plain ones in a first-in first-out list of at
// most 64 (the oldest deleted to make room) and holds the mesh pool the
// decals draw from. Conforming terrain decals belong to whoever asked for
// them (the blob shadows, the DecalStamp modifier).

#include "core/Math.h"
#include "game/fx/DecalMeshPool.h"

#include <cstdint>
#include <deque>

namespace ma::engine {
class MoeEntity;
class mgMaterialBase;
class Object3D;
class SceneNode;
class Terrain;
} // namespace ma::engine

namespace ma::game {

class Decal;

class DecalMgr {
public:
    // The most decals the list keeps (+0x04, set by the constructor).
    static constexpr std::int32_t kDefaultMax = 0x40;

    // MA 0x000cc060 DecalMgr::Get: the manager, made on first use.
    static DecalMgr* get();
    // OpenMA: the manager without making one (0x00387c30).
    static DecalMgr* instance();
    // MA 0x00182260 DecalMgr::ClearSingleton: forgets the manager.
    static void clearSingleton();

    // MA 0x00182620 DecalMgr::DecalMgr: the singleton set to this, at most 64
    // decals, the mesh pool made and published (MA 0x0018d860), enabled.
    DecalMgr();
    // MA 0x00182520 DecalMgr::~DecalMgr: every decal deleted, the list and
    // the pool destroyed, the singleton cleared.
    ~DecalMgr();
    DecalMgr(const DecalMgr&) = delete;
    DecalMgr& operator=(const DecalMgr&) = delete;

    // MA 0x00182470 DecalMgr::DeleteAll: each decal of the list deleted, from
    // the oldest; the list left empty.
    void deleteAll();
    // MA 0x00182580 DecalMgr::Add: when the list is full the oldest decal is
    // deleted and dropped first; the decal (null included) appended. True.
    bool add(Decal* decal);

    // MA 0x001826b0 DecalMgr::CreateSurfaceDecal(point, normal, node,
    // material, size, angle, conforming): none in conforming mode or on a
    // node that is not a mesh node (type 3); otherwise a SurfaceDecal 0.02
    // out along the normal, added to the list.
    Decal* createSurfaceDecal(const Vec3& point, const Vec3& normal, engine::Object3D* node,
                              engine::mgMaterialBase* material, float size, float angle, bool conforming);
    // MA 0x00182800 DecalMgr::CreateTerrainDecal(point, terrain, material,
    // size, angle, conforming): 0.02 above the point, in the World's scene: a
    // TerrainDecal added to the list, or (conforming) a
    // ConformingTerrainDecal that is not.
    Decal* createTerrainDecal(const Vec3& point, engine::Terrain* terrain, engine::mgMaterialBase* material,
                              float size, float angle, bool conforming);
    // MA 0x001829a0 DecalMgr::StampOnNode(ray, node, material, size, angle,
    // conforming): none in conforming mode; a ray of length 200 against the
    // node's tree (query type 3, with the hit's normal); a surface decal at
    // the hit when its node is a mesh node.
    Decal* stampOnNode(const Ray& ray, engine::SceneNode* node, engine::mgMaterialBase* material, float size,
                       float angle, bool conforming);
    // MA 0x00182a70 DecalMgr::StampOnTerrain(ray, terrain, material, size,
    // angle, conforming): the terrain's ray cast, at most 500 long; a terrain
    // decal at the hit.
    Decal* stampOnTerrain(const Ray& ray, engine::Terrain* terrain, engine::mgMaterialBase* material,
                          float size, float angle, bool conforming);
    // MA 0x00182ae0 DecalMgr::Stamp(ray, hitEntity, material, size, angle in
    // degrees, conforming): nothing while disabled or for a size above 1000;
    // on the terrain entity the terrain decal; on an executing road or
    // corporal the surface decal on its node.
    Decal* stamp(const Ray& ray, engine::MoeEntity* hit, engine::mgMaterialBase* material, float size,
                 float angleDegrees, bool conforming);
    // MA 0x00182be0 DecalMgr::StampManaged: Stamp, not conforming; whether a
    // decal was made.
    bool stampManaged(const Ray& ray, engine::MoeEntity* hit, engine::mgMaterialBase* material, float size,
                      float angleDegrees);
    // MA 0x00182c10 DecalMgr::StampConforming: Stamp, conforming.
    Decal* stampConforming(const Ray& ray, engine::MoeEntity* hit, engine::mgMaterialBase* material,
                           float size, float angleDegrees);

    bool enabled() const { return m_enabled; }
    void setEnabled(bool on) { m_enabled = on; }
    std::int32_t maxDecals() const { return m_max; }
    void setMaxDecals(std::int32_t max) { m_max = max; }
    std::size_t count() const { return m_decals.size(); }
    const std::deque<Decal*>& decals() const { return m_decals; }
    DecalMeshPool& meshPool() { return m_pool; }

private:
    bool m_enabled = false;           // +0x00
    std::int32_t m_max = kDefaultMax; // +0x04
    DecalMeshPool m_pool;             // +0x08 (0x34 bytes)
    std::deque<Decal*> m_decals;      // +0x3c the managed decals, oldest first (owned)
};

} // namespace ma::game
