#pragma once

// The loose quadtree spatial database (vtable 0x31aaa0, 0x24 bytes,
// MA 0x002034f0-0x00204560; scene map section 8): the world's (origin (0,0),
// side 4096, 8 levels) and the AI path graphs' (7 levels). It works in XZ
// only: an object is the circle of its sphere's centre and radius. The
// parity record is docs/parity/E18-spatial.md.

#include "engine/spatial/Circle.h"
#include "engine/spatial/LooseQuadTree.h"
#include "engine/spatial/SDS.h"

#include <memory>
#include <string>
#include <vector>

namespace ma::engine {

class LQTSDS final : public SDS {
public:
    // MA 0x00203820 LQTSDS::LQTSDS: origin (x, z of `origin`), side and
    // levels; the tree (MA 0x00205930); the root circle at origin + side *
    // 0.5f with radius float(SqrtClamped(float(side² + side²))).
    LQTSDS(const Vec3& origin, float side, int levels);
    // MA 0x00203660 LQTSDS::~LQTSDS, 0x00203900 the scalar deleting dtor:
    // deletes the tree, whose cells free the handles still filed.
    ~LQTSDS() override;

    // MA 0x00203620 LQTSDS::operator new: on "SDS\SDSLooseQuadTree".
    static std::unique_ptr<LQTSDS> create(const Vec3& origin, float side, int levels);

    // slot 1 MA 0x00203920 LQTSDS::Insert: a radius of exactly 0 becomes
    // 1e-6f; the handle records the object and (x, z, radius); kSdsStatic
    // places it with the side as its radius (at the root). Null when filing
    // fails.
    SdsHandle* insert(void* object, const Vec3& center, float radius, std::uint32_t flags) override;
    // slot 2 MA 0x00203590 LQTSDS::Remove: unfiles and frees the handle.
    bool remove(SdsHandle* handle) override;
    // slot 3 MA 0x002039e0 LQTSDS::Update: records the new (x, z, radius)
    // (0 becomes 1e-6f) and moves the handle when its cell changes (a static
    // handle then leaves the root).
    bool update(SdsHandle* handle, const Vec3& center, float radius) override;
    // slot 4 MA 0x00203fc0 LQTSDS::QueryFrustum: the circle around the
    // frustum's corners (MA 0x0021ed50, 0x00203cf0) through the circle
    // query. Precise culling is the caller's (SceneNode::CullTest).
    int queryFrustum(const Frustum& frustum, std::vector<void*>& out) const override;
    // slot 5 MA 0x00203720 LQTSDS::QuerySphere: the circle (x, z, radius;
    // 0 becomes 1e-6f) through the circle query.
    int querySphere(const Vec3& center, float radius, std::vector<void*>& out) const override;
    // slot 6 MA 0x002037a0 LQTSDS::QueryRay: the XZ ray, its direction
    // normalized in 2D (MA 0x00196aa0) and the length scaled by the XZ
    // length, through the ray query (every object of every cell the ray
    // crosses).
    int queryRay(const Ray& ray, float length, std::vector<void*>& out) const override;
    // slot 7 MA 0x002036c0 LQTSDS::QueryHandle: the handle's circle through
    // the circle query, excluding its own object (except in cells wholly
    // inside the circle, where the original passes no exclusion).
    int queryHandle(const SdsHandle* handle, std::vector<void*>& out) const override;
    // slot 8 MA 0x002035c0 LQTSDS::QueryAll: the whole tree in pre-order.
    int queryAll(std::vector<void*>& out) const override;
    // slot 9 MA 0x00203610 LQTSDS::GetMemoryUsage: the tree's + 0x24.
    int memoryUsage() const override;
    // slot 10 MA 0x00204070 LQTSDS::DumpStats: origin, side, levels, size,
    // then per level the cells, objects, average, maximum and minimum per
    // cell, the load distribution and the radii.
    std::string stats() const override;

    // MA 0x00203cf0 SDS::BoundingCircleXZ: the centroid of the points' XZ
    // (each sum spilled as a float, times the unrounded 1/n) and the largest
    // distance to it (each distance² compared unrounded, the maximum kept as
    // a float, then SqrtClamped). An empty set gives radius 0 and leaves the
    // centre.
    static void boundingCircleXZ(const std::vector<Vec3>& points, Circle& out);

    const LooseQuadTree& tree() const { return *m_tree; }
    const Circle& rootCircle() const { return m_root; }

private:
    int m_levels = 0;                      // +0x04
    Vec2 m_origin;                         // +0x08 (x, z)
    float m_side = 0.0f;                   // +0x10
    std::unique_ptr<LooseQuadTree> m_tree; // +0x14
    Circle m_root;                         // +0x18
};

} // namespace ma::engine
