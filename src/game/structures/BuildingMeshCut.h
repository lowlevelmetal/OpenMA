#pragma once

// One mesh of a building model being cut (0xb0 bytes, unit G20; the
// BuildingHoleCutter makes one per mesh its hole's sphere touches,
// local/re/maps/subobj.md 6.2, _critic2.md 2.5 #3). It runs in six steps, one
// per call of step() (MA 0x001a4fb0):
//
//   1. nothing;
//   2. the hole's centre in the node's space, then the mesh's triangles
//      sorted into those within the radius (cut) and the others (kept);
//      nothing within it ends the work (MA 0x001a2ee0, 0x001a43a0);
//   3. the cut triangles subdivided until small (area below 12 in the node's
//      scale) into a pieces mesh (MA 0x001a4450);
//   4. the mesh rebuilt from the kept triangles alone (MA 0x001a42a0);
//   5. the pieces sorted again, the kept ones and the shards for the cut ones
//      made into one more mesh of the node (MA 0x001a43a0, 0x001a4e90);
//   6. the effects: glass, concrete and fire along the new vertices.
//
// Vertices are handled as 0x30-byte records (CutVertex): a position, a normal
// when the format has one (FVF bit 0x2), one or two texture coordinates
// (0x1000 / 0x2000).

#include "core/Math.h"

#include <cstdint>
#include <vector>

namespace ma::engine {
class MoeEntityLibrary;
class SceneNode;
class mgMesh;
} // namespace ma::engine

namespace ma::game {

class MABuilding;

// A vertex as the cutter keeps it (0x30 bytes).
struct CutVertex {
    Vec3 position;   // +0x00
    Vec3 normal;     // +0x0c (FVF 0x2)
    Vec2 uv0;        // +0x18 (FVF 0x1000 or 0x2000)
    Vec2 uv1;        // +0x20 (FVF 0x2000)
    float pad[2]{};  // +0x28 (never written)
};

// MA 0x001a2d90 (unnamed; filed under unit G42 by the plan, only the cutter
// calls it): a vertex read from vertex memory in the format's layout.
CutVertex unpackVertex(const std::uint8_t* memory, std::uint32_t fvf);
// MA 0x001a3130 (unnamed): a - b component by component, the parts the
// format has. True.
bool vertexDifference(const CutVertex& a, const CutVertex& b, CutVertex& out, std::uint32_t fvf);

class BuildingMeshCut {
public:
    // MA 0x001a3cb0 (unnamed; OpenMA: BuildingMeshCut::BuildingMeshCut): the
    // centre (world), radius, node and mesh (its reference kept), the shard
    // mesh, the library, the node's owner, the glass, fire and concrete
    // flags; the node's scale along its x axis (MA 0x001a3200) and the
    // radius in the node's units; its local scale.
    BuildingMeshCut(const Vec3& centre, float radius, engine::SceneNode* node, engine::mgMesh* mesh,
                    engine::mgMesh* shardMesh, engine::MoeEntityLibrary* library, void* owner, bool glass,
                    bool fire, bool concrete);
    // MA 0x001a3de0 (unnamed): the mesh's reference released.
    ~BuildingMeshCut();
    BuildingMeshCut(const BuildingMeshCut&) = delete;
    BuildingMeshCut& operator=(const BuildingMeshCut&) = delete;

    // MA 0x001a4fb0 (unnamed): the next step (after the 6th the count starts
    // over at 0 and nothing runs). True.
    bool step();
    // MA 0x001a4ee0 (unnamed): step `m_step`, unless the work is done.
    void runStep();

    // MA 0x001a2ee0 (unnamed): the centre through the inverse of the node's
    // world matrix. True.
    bool computeLocalCentre();
    // MA 0x001a43a0 (unnamed): MA 0x001a3e90 on the mesh; every triangle
    // kept means there is nothing to cut (done). False then.
    bool classify();
    // MA 0x001a3e90 (unnamed): each triangle of `mesh` (in the node's scale)
    // within the radius of the local centre (Math::PointTriangleDistSq at or
    // below radius², and NaN) goes to `cut`, the others to `kept`, by index.
    // `cleared` is emptied first (the original's third argument; the rim
    // passes +0x60 as both it and `cut`). The original's second (+0x54) and
    // sixth arguments are not used.
    bool classifyTriangles(engine::mgMesh* mesh, std::vector<std::uint16_t>& cleared,
                           std::vector<std::uint16_t>& cut, std::vector<std::uint16_t>& kept);
    // MA 0x001a42a0 (unnamed): the mesh rebuilt from the kept triangles (MA
    // 0x001a4120) replaces it in the node.
    bool rebuildKept();
    // MA 0x001a4e90 (unnamed): the pieces' kept triangles and the shards
    // (MA 0x001a4ae0) as one more mesh of the node.
    bool addShards();
    // MA 0x001a4450 (unnamed): the cut triangles subdivided into a new mesh
    // (`out`; the mesh itself, AddRef'd, when nothing was made).
    bool subdivideCut(engine::mgMesh* mesh, const std::vector<std::uint16_t>& cut, engine::mgMesh** out);
    // MA 0x001a4ae0 (unnamed): the rim: the pieces' kept triangles and a
    // shard on each large cut one, less what lies within the radius.
    bool buildShards(engine::mgMesh* mesh, const std::vector<std::uint16_t>& kept,
                     const std::vector<std::uint16_t>& cut, engine::mgMesh* shardMesh, engine::mgMesh** out);
    // MA 0x001a4a20 (unnamed): a shard on one triangle (raw vertex memory).
    bool shardTriangle(const std::uint8_t* v0, const std::uint8_t* v1, const std::uint8_t* v2, std::uint32_t fvf,
                       engine::mgMesh* shardMesh);
    // MA 0x001a4950 (unnamed): the shard mesh's vertices mapped onto a
    // triangle.
    void instanceShard(engine::mgMesh* shardMesh, const CutVertex& base, const CutVertex& a, const CutVertex& b);
    // MA 0x001a4310 (unnamed): the shard mesh's indices appended, offset.
    void appendShardIndices(engine::mgMesh* shardMesh, std::uint32_t offset);

    // MA 0x001a3310 (named Building::PlayGlassHit), 0x001a33b0
    // (Building::PlayConcreteHit), 0x001a3470 (BuildingMeshCut::SpawnFires):
    // the step-6 effects at the node.
    void playGlassHit(engine::SceneNode* node);
    void playConcreteHit(engine::SceneNode* node);
    void spawnFires(engine::SceneNode* node);

    // MA 0x001a3030 (unnamed): the triangle's area in the node's scale
    // (half the FastLength3 of the edges' cross product) above 1.81.
    bool isLargeTriangle(const Vec3& a, const Vec3& b, const Vec3& c) const;

    std::int32_t stepCount() const { return m_step; }
    bool done() const { return m_done; }
    engine::mgMesh* mesh() const { return m_mesh; }
    const Vec3& localCentre() const { return m_localCentre; }
    float nodeScale() const { return m_nodeScale; }
    float localRadius() const { return m_localRadius; }
    const std::vector<std::uint16_t>& cutTriangles() const { return m_cut; }
    const std::vector<std::uint16_t>& keptTriangles() const { return m_kept; }
    const std::vector<CutVertex>& newVertices() const { return m_newVertices; }
    engine::MoeEntityLibrary* library() const { return m_library; }
    engine::mgMesh* shards() const { return m_shards; }

private:
    float m_radius = 0.0f;                    // +0x00
    Vec3 m_centre;                            // +0x04 (world)
    engine::SceneNode* m_node = nullptr;      // +0x10
    engine::mgMesh* m_mesh = nullptr;         // +0x14 (a reference held)
    engine::mgMesh* m_shardMesh = nullptr;    // +0x18
    Vec3 m_localCentre;                       // +0x1c
    std::int32_t m_step = 0;                  // +0x28
    std::vector<CutVertex> m_newVertices;     // +0x2c the rim's vertices (step 5; the effects')
    std::vector<std::uint16_t> m_newIndices;  // +0x38
    engine::MoeEntityLibrary* m_library;      // +0x44
    engine::mgMesh* m_shards = nullptr;       // +0x48 (step 5's mesh)
    engine::mgMesh* m_pieces = nullptr;       // +0x4c (step 3's mesh)
    std::vector<std::uint16_t> m_unused;      // +0x54
    std::vector<std::uint16_t> m_unused2;     // +0x60 emptied by each classification; the rim's cut triangles
    std::vector<std::uint16_t> m_cut;         // +0x6c the triangles within the radius
    std::vector<std::uint16_t> m_kept;        // +0x78 the others
    // +0x84..+0x8c: zeroed, no reader found.
    void* m_owner;                            // +0x90 the node's owner (the building)
    bool m_glass;                             // +0x94
    bool m_fire;                              // +0x95
    bool m_concrete;                          // +0x96
    float m_nodeScale = 0.0f;                 // +0x98
    Vec3 m_scale;                             // +0x9c the node's local scale
    float m_localRadius = 0.0f;               // +0xa8 radius / node scale
    bool m_done = false;                      // +0xac
};

} // namespace ma::game
