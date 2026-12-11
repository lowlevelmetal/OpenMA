#pragma once

// The decal manager's mesh pool (unit G09; local/re/maps/fx.md 10): the
// meshes the decals draw, kept for reuse when a decal goes away. It sits in
// the DecalMgr at +0x08 (0x34 bytes; constructor MA 0x00195f00, destructor
// MA 0x00195b50) and the decals reach it through a global (MA 0x00389440,
// set by MA 0x0018d860 from the DecalMgr's constructor).
//
// Two kinds of mesh are pooled:
// - the surface decals' quad (four vertices of format 0x1003 - position,
//   normal, one UV set - and six indices, an indexed triangle list), in one
//   free list;
// - the terrain decals' patch grids (indexed triangle strips), in buckets of
//   at most 16/32, 32/64, 64/128 and 128/256 vertices/indices. A grid larger
//   than every bucket is made to measure and not pooled.
// A mesh goes back to its free list only when the decal held the last
// reference; the pool then keeps one reference of its own.
//
// The original's lists are STLport containers: a deque of meshes and a
// vector of 0x30-byte buckets {vertices, indices, deque of meshes}. Their
// instantiations (MA 0x00195410, 0x00195490, 0x001954d0, 0x00195580,
// 0x00195690, 0x00195860, 0x001958c0, 0x001958f0, 0x00195980, 0x00195a10,
// 0x00195ae0, 0x00195da0 and the unwind funclets 0x00195950, 0x001959e0,
// 0x00195ecd) are std::deque and std::vector here; the order meshes leave
// and come back (pushed at the front, taken from the back) is kept.

#include <cstdint>
#include <deque>
#include <vector>

namespace ma::engine {
class mgMesh;
} // namespace ma::engine

namespace ma::game {

class DecalMeshPool {
public:
    // The vertex format of both kinds (position, normal, one UV set).
    static constexpr std::uint32_t kVertexFormat = 0x1003;

    // MA 0x00195f00 (unnamed; OpenMA: DecalMeshPool::DecalMeshPool): no
    // quads; the four buckets 16/32, 32/64, 64/128, 128/256.
    DecalMeshPool();
    // MA 0x00195b50 (unnamed; OpenMA: DecalMeshPool::~DecalMeshPool): every
    // pooled mesh released (mesh slot 29), the quads first, then each bucket.
    ~DecalMeshPool();
    DecalMeshPool(const DecalMeshPool&) = delete;
    DecalMeshPool& operator=(const DecalMeshPool&) = delete;

    // MA 0x00195290 (unnamed; OpenMA: CreateQuad): a new quad mesh from the
    // renderer: an empty group of 4 vertices, the indices 0 1 2 3 2 1, an
    // indexed triangle list without material; the mesh holds the group and
    // the list. Null without a renderer that makes meshes (OpenMA).
    static engine::mgMesh* createQuad();
    // MA 0x00195330 (unnamed; OpenMA: CreateGrid)(format, vertices,
    // indices): a new mesh of an empty group and an empty index list, an
    // indexed triangle strip. Null as createQuad.
    static engine::mgMesh* createGrid(std::uint32_t format, std::int32_t vertices, std::int32_t indices);

    // MA 0x001953c0 (unnamed; OpenMA: FindBucket): the first bucket that
    // holds `vertices` and `indices`, or -1.
    std::int32_t findBucket(std::int32_t vertices, std::int32_t indices) const;
    // MA 0x00195590 (unnamed; OpenMA: AcquireQuad): a new quad when none is
    // free, else the last one of the free list.
    engine::mgMesh* acquireQuad();
    // MA 0x001955e0 (unnamed; OpenMA: AcquireGrid)(format, vertices,
    // indices): a mesh of the first bucket that fits (a pooled one, or a new
    // one of the bucket's size), or one made to measure; its drawn range is
    // set to `vertices` (mesh slot 18) and `indices` (slot 22) from 0.
    engine::mgMesh* acquireGrid(std::uint32_t format, std::int32_t vertices, std::int32_t indices);
    // MA 0x00195790 (unnamed; OpenMA: ReleaseQuad): a quad the caller holds
    // the only reference of goes to the front of the free list with a
    // reference of the pool's (slot 28). True.
    bool releaseQuad(engine::mgMesh* mesh);
    // MA 0x001957e0 (unnamed; OpenMA: ReleaseGrid): the same for a grid,
    // into the bucket its group's and list's sizes (slots 17, 21) find;
    // nothing when no bucket fits. True.
    bool releaseGrid(engine::mgMesh* mesh);

    // OpenMA: what the tests read.
    std::size_t freeQuads() const { return m_quads.size(); }
    std::size_t bucketCount() const { return m_buckets.size(); }
    std::int32_t bucketVertices(std::size_t i) const { return m_buckets[i].vertices; }
    std::int32_t bucketIndices(std::size_t i) const { return m_buckets[i].indices; }
    std::size_t freeGrids(std::size_t i) const { return m_buckets[i].free.size(); }

private:
    struct Bucket {
        std::int32_t vertices = 0;          // +0x00
        std::int32_t indices = 0;           // +0x04
        std::deque<engine::mgMesh*> free{}; // +0x08 (0x28 bytes)
    };

    std::deque<engine::mgMesh*> m_quads; // +0x00 (0x28 bytes)
    std::vector<Bucket> m_buckets;       // +0x28
};

// MA 0x00389440: the pool the decals use (MA 0x0018d860 sets it).
DecalMeshPool* decalMeshPool();
// MA 0x0018d860 (unnamed; in unit G11's address range, the decal family's;
// OpenMA: SetDecalMeshPool)
void setDecalMeshPool(DecalMeshPool* pool);

} // namespace ma::game
