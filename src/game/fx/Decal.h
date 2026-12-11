#pragma once

// The decals (unit G09; local/re/maps/fx.md 10): marks laid on the scene,
// footprints, scorch marks, cracks and the blob shadows. All are made from
// the "MA\Decals" heap in the original.
//
// - Decal, the base (vtable 0x0031185c, 7 slots, 0xc bytes; constructor MA
//   0x0018d8b0, which only sets the vtable): a scene observer of its node
//   (+0x04), with the mesh it draws (+0x08).
// - SurfaceDecal (vtable 0x00311e2c, 0xc bytes): a quad on the mesh node a
//   ray hit, added to that node.
// - TerrainDecal (vtable 0x00311e64, 0xc bytes): a patch of the terrain's
//   grid under a square, in its own scene node.
// - ConformingTerrainDecal (vtable 0x00311e48, 0x34 bytes): a TerrainDecal
//   that can move and resize, its patch rebuilt when the covered cells
//   change (the blob shadows, the DecalStamp modifier).
//
// The decal base's own functions sit at the end of unit G11's address range
// (MA 0x0018d840, 0x0018d860, 0x0018d870, 0x0018d890, 0x0018d8b0); the
// class is this unit's, so they are ported here with it (the hand-off report
// asks to move them).
//
// Decals are drawn state that never changes between game frames on its own
// (PLAN.md 4.11: "decals (static)"), so nothing here is blended.

#include "core/Math.h"
#include "engine/scene/Subject.h"

#include <cstdint>

namespace ma::engine {
class mgMaterialBase;
class mgMesh;
class Object3D;
class SceneMgr;
class Terrain;
} // namespace ma::engine

namespace ma::game {

class Decal : public engine::SceneObserver {
public:
    Decal(const Decal&) = delete;
    Decal& operator=(const Decal&) = delete;

    // slot 0: the destructor (_purecall in the base's vtable; MA 0x0018d8c0
    // restores the observer's vtable).
    ~Decal() override = default;
    // slot 1 MA 0x0018d840 (unnamed; OpenMA: Decal::Notify): the node
    // destroyed (event 2) is forgotten. True.
    bool notify(engine::Subject* subject, std::int32_t event) override;
    // slot 2 (+0x08) MA 0x0021cca0 (an /OPT:ICF "return false"): moves the
    // decal (ConformingTerrainDecal only).
    virtual bool setPosition(const Vec3& /*position*/) { return false; }
    // slot 3 (+0x0c) MA 0x0021cca0: resizes it (ConformingTerrainDecal only).
    virtual bool setSize(float /*size*/) { return false; }
    // slot 4 (+0x10) MA 0x0018d8d0 (unnamed; OpenMA: Decal::Position): the
    // node's position, or a zero vector (a function-local static,
    // 0x00389444) without a node.
    virtual const Vec3& position() const;
    // slot 5 (+0x14) MA 0x0018d830 (an /OPT:ICF "return 0.0", PlayerController.h)
    virtual X87 size() const { return 0.0; }
    // slot 6 (+0x18) MA 0x001a9fa0 (an /OPT:ICF "return false"): rebuilds the
    // decal for its position and size; true when it did.
    virtual bool update() { return false; }

    // MA 0x0018d870 (unnamed; OpenMA: Decal::SetVisible): the node shown or
    // hidden (SceneNode::SetVisible(visible, 1)) when there is one.
    void setVisible(bool visible);
    // MA 0x0018d890 (unnamed; OpenMA: Decal::Draw): the node drawn now
    // (its render item's slot 1) when there is one.
    void draw();

    engine::Object3D* node() const { return m_node; }
    engine::mgMesh* mesh() const { return m_mesh; }

protected:
    // MA 0x0018d8b0 (unnamed; OpenMA: Decal::Decal): the vtable only.
    Decal() = default;

    engine::Object3D* m_node = nullptr; // +0x04
    engine::mgMesh* m_mesh = nullptr;   // +0x08
};

class SurfaceDecal final : public Decal {
public:
    // MA 0x001964a0 SurfaceDecal::SurfaceDecal(node, material, point, normal,
    // size, angle): the hit point and normal go into the node's space (its
    // inverse world matrix); the quad's orientation (BuildOrientation) is
    // rolled by (angle - the node's world yaw) - pi; the quad (BuildMesh) is
    // added to the node, which the decal observes.
    SurfaceDecal(engine::Object3D* node, engine::mgMaterialBase* material, const Vec3& point,
                 const Vec3& normal, float size, float angle);
    // slot 0 MA 0x00196140 (scalar deleting), MA 0x001960c0 (unnamed; OpenMA:
    // SurfaceDecal::~SurfaceDecal): with a node, no longer its observer and
    // the quad taken off it (Object3D's MA 0x00054bf0); the quad back to the
    // pool and released.
    ~SurfaceDecal() override;

    // MA 0x00196350 SurfaceDecal::BuildOrientation(point, normal, angle):
    // the rotation turning -Z onto the normal (normalized), at `point`, then
    // rolled: RotationZ(-angle) * that.
    static Mat44 buildOrientation(const Vec3& point, const Vec3& normal, float angle);
    // MA 0x00196160 (unnamed; OpenMA: BuildQuad)(m, halfWidth, halfHeight): a
    // pooled quad whose vertices are (-w, h), (w, h), (-w, -h), (w, -h)
    // through m with UVs (0, 1), (1, 1), (0, 0), (1, 0), all with the normal
    // (0, 0, -1) through m's rotation.
    static engine::mgMesh* buildQuad(const Mat44& m, float halfWidth, float halfHeight);

private:
    // MA 0x00196430 SurfaceDecal::BuildMesh(m, size, material): the quad
    // (size by size) with the material, which no longer writes depth.
    void buildMesh(const Mat44& m, float size, engine::mgMaterialBase* material);
};

class TerrainDecal : public Decal {
public:
    // MA 0x00197300 TerrainDecal::TerrainDecal(terrain, sceneMgr, material,
    // position, size, angle): the patch mesh (BuildMesh) in a new decal
    // node (MA 0x001a8850, a 0x190-byte Object3D of unit G20) at the
    // position, not collidable, observed; a sphere volume of radius `size`;
    // added to the scene, dynamic.
    TerrainDecal(engine::Terrain* terrain, engine::SceneMgr* sceneMgr, engine::mgMaterialBase* material,
                 const Vec3& position, float size, float angle);
    // slot 0 MA 0x001971b0 (scalar deleting), MA 0x00197060 (unnamed;
    // OpenMA: TerrainDecal::~TerrainDecal): with a node, no longer its
    // observer, the mesh taken off it, and the node deleted when it has no
    // other mesh (its slot 4); the mesh back to the pool and released.
    ~TerrainDecal() override;

    // MA 0x00196b00 TerrainDecal::ComputeCorners(size, angle, out): the
    // square (-s, 0, s), (s, 0, s), (s, 0, -s), (-s, 0, -s) turned about Y:
    // x' = c x + s z, z' = c z - s x (Math::SinCos, each product exact, one
    // rounding).
    static void computeCorners(float size, float angle, Vec3 (&out)[4]);
    // MA 0x00196c70 TerrainDecal::ComputeBounds(position, corners, min, max):
    // the corners at the position; y from the first corner only.
    static void computeBounds(const Vec3& position, const Vec3 (&corners)[4], Vec3& min, Vec3& max);
    // MA 0x00196e70 (unnamed; OpenMA: ProjectUVs)(origin, u, v, count,
    // stride, positions, uvs): each vertex's (x, z) from the origin
    // projected on the normalized axes, divided by their lengths.
    static void projectUVs(const Vec2& origin, const Vec2& u, const Vec2& v, std::int32_t count,
                           std::int32_t stride, const std::byte* positions, std::byte* uvs);
    // MA 0x00197100 (unnamed; OpenMA: MapUVs)(c0, c1, c3, mesh): the mesh's
    // vertices get the UVs of the square c0 (0, 0), c1 (u = 1), c3 (v = 1).
    static void mapUVs(const Vec3& c0, const Vec3& c1, const Vec3& c3, engine::mgMesh* mesh);

protected:
    // MA 0x001971d0 TerrainDecal::BuildMesh(terrain, position, size, angle,
    // material): the patch under the turned square, from the pool, raised
    // 0.3 (0x0034e174) over the terrain, its UVs mapped, the material not
    // writing depth. Returns the mesh.
    static engine::mgMesh* buildMesh(engine::Terrain* terrain, const Vec3& position, float size, float angle,
                                     engine::mgMaterialBase* material);
};

class ConformingTerrainDecal final : public TerrainDecal {
public:
    // MA 0x001966f0 ConformingTerrainDecal::ConformingTerrainDecal: the
    // TerrainDecal, then the terrain, position, size and angle kept, and the
    // patch's extent and first sample.
    ConformingTerrainDecal(engine::Terrain* terrain, engine::SceneMgr* sceneMgr,
                           engine::mgMaterialBase* material, const Vec3& position, float size, float angle);
    // slot 0 MA 0x001967f0 (scalar deleting), MA 0x00196600 (unnamed): the
    // TerrainDecal's.
    ~ConformingTerrainDecal() override = default;

    // slot 2 MA 0x00196610 (unnamed; OpenMA: SetPosition): the position
    // (+0x10), the node marked dirty. True.
    bool setPosition(const Vec3& position) override;
    // slot 3 MA 0x00196640 (unnamed; OpenMA: SetSize): the size (+0x1c), the
    // node marked dirty. True.
    bool setSize(float size) override;
    // slot 4 MA 0x00196660 (an /OPT:ICF getter, D3DLight.h): +0x10.
    const Vec3& position() const override { return m_position; }
    // slot 5 MA 0x00196670 (an /OPT:ICF getter, D3DLight.h): +0x1c.
    X87 size() const override { return m_size; }
    // slot 6 MA 0x00196810 ConformingTerrainDecal::Update: see the definition.
    bool update() override;

    float angle() const { return m_angle; }
    std::int32_t patchWidth() const { return m_patchWidth; }
    std::int32_t patchDepth() const { return m_patchDepth; }

private:
    // MA 0x00196680 (unnamed; OpenMA: ReplaceMesh): the old mesh's material
    // moves to `mesh`, which takes the old one's place on the node.
    void replaceMesh(engine::mgMesh* mesh);

    engine::Terrain* m_terrain = nullptr; // +0x0c
    Vec3 m_position;                      // +0x10
    float m_size = 0.0f;                  // +0x1c
    float m_angle = 0.0f;                 // +0x20
    std::int32_t m_sampleX = 0;           // +0x24 the patch's first sample (Terrain::SampleIndexAt)
    std::int32_t m_sampleZ = 0;           // +0x28
    std::int32_t m_patchWidth = 0;        // +0x2c (Terrain::GetPatchExtent)
    std::int32_t m_patchDepth = 0;        // +0x30
};

} // namespace ma::game
