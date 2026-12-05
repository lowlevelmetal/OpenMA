// The engine math library's intersection tests (engine/spatial/Intersect.h,
// Circle.h, Frustum.h, Sphere.h; MA 0x001f8d40-0x001fadf2 and
// 0x0021ed50-0x0021efde) on shapes whose answers are exact in float.
#include "engine/spatial/Circle.h"
#include "engine/spatial/Frustum.h"
#include "engine/spatial/Intersect.h"
#include "engine/spatial/Sphere.h"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

Ray makeRay(Vec3 o, Vec3 d) {
    Ray r;
    r.set(o, d);
    return r;
}

Plane makePlane(Vec3 p, Vec3 n) {
    Plane pl;
    pl.set(p, n);
    return pl;
}

Obb unitBox(Vec3 c = {}) {
    Obb b;
    b.setAxisAligned(c, 1.0f, 1.0f, 1.0f);
    return b;
}

} // namespace

// MA 0x001fac70 Sphere::Set, 0x001face0 Sphere::Merge
TEST(SpatialSphere, MergeKeepsAContainedSphere) {
    Sphere a;
    a.set({0, 0, 0}, 10.0f);
    Sphere b;
    b.set({1, 0, 0}, 1.0f);
    EXPECT_TRUE(a.merge(b));
    EXPECT_EQ(a.center, Vec3(0, 0, 0));
    EXPECT_EQ(a.radius, 10.0f);
}

TEST(SpatialSphere, MergeTakesAContainingSphere) {
    Sphere a;
    a.set({0, 0, 0}, 1.0f);
    Sphere b;
    b.set({0.5f, 0, 0}, 5.0f);
    a.merge(b);
    EXPECT_EQ(a.center, Vec3(0.5f, 0, 0));
    EXPECT_EQ(a.radius, 5.0f);
}

TEST(SpatialSphere, MergeEnclosesTwoDisjointSpheres) {
    Sphere a;
    a.set({0, 0, 0}, 1.0f);
    Sphere b;
    b.set({10, 0, 0}, 1.0f);
    a.merge(b);
    // k = ((10 + 1) - 1) / 20 = 0.5: centre 5, radius ((1 + 1) + 10) * 0.5.
    EXPECT_EQ(a.center, Vec3(5, 0, 0));
    EXPECT_EQ(a.radius, 6.0f);
}

TEST(SpatialSphere, TransformCenterMovesOnlyTheCentre) {
    Sphere a;
    a.set({1, 2, 3}, 4.0f);
    Mat44 m;
    m.m[3][0] = 10.0f;
    EXPECT_TRUE(a.transformCenter(m));
    EXPECT_EQ(a.center, Vec3(11, 2, 3));
    EXPECT_EQ(a.radius, 4.0f);
}

// MA 0x001f8eb0: touching spheres overlap.
TEST(SpatialIntersect, SpheresOverlapWhenTouching) {
    Sphere a;
    a.set({0, 0, 0}, 1.0f);
    Sphere b;
    b.set({2, 0, 0}, 1.0f);
    EXPECT_TRUE(spheresOverlap(a, b));
    b.set({2.5f, 0, 0}, 1.0f);
    EXPECT_FALSE(spheresOverlap(a, b));
}

// MA 0x001f8f00: outside, inside, behind, beside, too small.
TEST(SpatialIntersect, RaySphere) {
    Sphere s;
    s.set({0, 0, 0}, 2.0f);
    float t = -1.0f;
    Vec3 n;
    EXPECT_EQ(raySphere(makeRay({0, 0, -10}, {0, 0, 1}), s, &t, &n), 1);
    EXPECT_EQ(t, 8.0f);
    EXPECT_EQ(n, Vec3(0, 0, -1));
    EXPECT_EQ(raySphere(makeRay({0, 0, 0}, {0, 0, 1}), s, &t, &n), 2);
    EXPECT_EQ(t, 2.0f);
    EXPECT_EQ(n, Vec3(0, 0, 1));
    EXPECT_EQ(raySphere(makeRay({0, 0, 10}, {0, 0, 1}), s, &t, nullptr), 0);
    EXPECT_EQ(raySphere(makeRay({5, 0, -10}, {0, 0, 1}), s, &t, nullptr), 0);
    s.set({0, 0, 0}, kVolumeMinRadius);
    EXPECT_EQ(raySphere(makeRay({0, 0, -10}, {0, 0, 1}), s, &t, nullptr), 0);
}

// MA 0x001f9080 and 0x001f90e0: the line test returns negative parameters,
// the forward test refuses them but still reports them.
TEST(SpatialIntersect, RayPlane) {
    const Plane ground = makePlane({0, 0, 0}, {0, 1, 0});
    float t = 0.0f;
    EXPECT_TRUE(rayPlane(makeRay({0, 5, 0}, {0, -1, 0}), ground, &t));
    EXPECT_EQ(t, 5.0f);
    EXPECT_TRUE(rayPlane(makeRay({0, 5, 0}, {0, 1, 0}), ground, &t));
    EXPECT_EQ(t, -5.0f);
    EXPECT_FALSE(rayPlane(makeRay({0, 5, 0}, {1, 0, 0}), ground, &t));
    t = 0.0f;
    EXPECT_FALSE(rayPlaneForward(makeRay({0, 5, 0}, {0, 1, 0}), ground, &t));
    EXPECT_EQ(t, -5.0f);
    EXPECT_TRUE(rayPlaneForward(makeRay({0, 5, 0}, {0, -1, 0}), ground, &t));
    EXPECT_EQ(t, 5.0f);
}

// MA 0x001f8d40: two planes meet in a line through c1 n1 + c2 n2.
TEST(SpatialIntersect, PlanePlaneIntersection) {
    Ray line;
    EXPECT_TRUE(
        planePlaneIntersection(makePlane({2, 0, 0}, {1, 0, 0}), makePlane({0, 3, 0}, {0, 1, 0}), line));
    EXPECT_EQ(line.origin, Vec3(2, 3, 0));
    EXPECT_EQ(line.dir, Vec3(0, 0, 1));
    EXPECT_FALSE(
        planePlaneIntersection(makePlane({0, 0, 0}, {1, 0, 0}), makePlane({4, 0, 0}, {1, 0, 0}), line));
}

// MA 0x001f9170: Moller-Trumbore.
TEST(SpatialIntersect, RayTriangle) {
    const Vec3 v0{0, 0, 0}, v1{1, 0, 0}, v2{0, 1, 0};
    float t = 0.0f;
    EXPECT_TRUE(rayTriangle(makeRay({0.25f, 0.25f, -1}, {0, 0, 1}), v0, v1, v2, &t));
    EXPECT_EQ(t, 1.0f);
    EXPECT_FALSE(rayTriangle(makeRay({1, 1, -1}, {0, 0, 1}), v0, v1, v2, &t));
    EXPECT_FALSE(rayTriangle(makeRay({0.25f, 0.25f, 1}, {0, 0, 1}), v0, v1, v2, &t));  // behind
    EXPECT_FALSE(rayTriangle(makeRay({0.25f, 0.25f, -1}, {1, 0, 0}), v0, v1, v2, &t)); // parallel
}

// MA 0x001f9380: the summed squared excess against r².
TEST(SpatialIntersect, SphereObbOverlap) {
    const Obb box = unitBox();
    Sphere s;
    s.set({2, 0, 0}, 1.0f);
    EXPECT_TRUE(sphereObbOverlap(s, box)); // touching
    s.set({2, 0, 0}, 0.99f);
    EXPECT_FALSE(sphereObbOverlap(s, box));
    s.set({2, 2, 0}, 1.5f); // excess 1 on two axes: 2 <= 2.25
    EXPECT_TRUE(sphereObbOverlap(s, box));
}

// MA 0x001f9cf0 and 0x001fa130: slabs.
TEST(SpatialIntersect, RayObb) {
    const Obb box = unitBox();
    float t = 0.0f;
    Vec3 n;
    EXPECT_EQ(rayObb(makeRay({-5, 0, 0}, {1, 0, 0}), box, &t, &n), 1);
    EXPECT_EQ(t, 4.0f);
    EXPECT_EQ(n, Vec3(-1, 0, 0)); // the axis, negated as the ray runs along it
    // From inside: leaving at the far slab; the normal is that slab's axis
    // negated in the same way.
    EXPECT_EQ(rayObb(makeRay({0, 0, 0}, {1, 0, 0}), box, &t, &n), 2);
    EXPECT_EQ(t, 1.0f);
    EXPECT_EQ(n, Vec3(-1, 0, 0));
    // Running parallel to the y slab, outside it.
    EXPECT_EQ(rayObb(makeRay({-5, 3, 0}, {1, 0, 0}), box, &t, &n), 0);
    // Behind the origin.
    EXPECT_EQ(rayObb(makeRay({5, 0, 0}, {1, 0, 0}), box, &t, &n), 0);
    // A zero direction never hits.
    Ray still;
    still.origin = {-5, 0, 0};
    EXPECT_EQ(rayObb(still, box, &t, &n), 0);
    // MA 0x0004c6d0 Vector3::NearlyEqual: a component exactly 0.0002f from
    // zero still counts as zero (at or below the tolerance), so a ray that
    // slow from inside the box misses rather than leaving at 1e38.
    Ray slow;
    slow.dir = {kVolumeMinRadius, 0, 0};
    EXPECT_EQ(rayObb(slow, box, &t, &n), 0);
    EXPECT_TRUE(rayHitsObb(makeRay({-5, 0.5f, 0.5f}, {1, 0, 0}), box, &t));
    EXPECT_TRUE(obbRayTest(makeRay({-5, 0.5f, 0.5f}, {1, 0, 0}), box, &t));
    EXPECT_EQ(t, 4.0f);
}

// MA 0x001f95b0: one point in each of Eberly's seven regions of the triangle
// (0,0,0) (1,0,0) (0,1,0); s runs along x, t along y.
TEST(SpatialIntersect, PointTriangleDistSqRegions) {
    const Vec3 v0{0, 0, 0}, v1{1, 0, 0}, v2{0, 1, 0};
    struct Case {
        Vec3 p;
        float distSq, s, t;
    };
    const std::array<Case, 7> cases{{
        {{0.25f, 0.25f, 1}, 1.0f, 0.25f, 0.25f}, // region 0: above the face
        {{1, 1, 0}, 0.5f, 0.5f, 0.5f},           // region 1: beyond the hypotenuse
        {{-0.5f, 2, 0}, 1.25f, 0.0f, 1.0f},      // region 2: past v2
        {{-1, 0.5f, 0}, 1.0f, 0.0f, 0.5f},       // region 3: left of the t edge
        {{-1, -1, 0}, 2.0f, 0.0f, 0.0f},         // region 4: past v0
        {{0.5f, -1, 0}, 1.0f, 0.5f, 0.0f},       // region 5: below the s edge
        {{2, -0.5f, 0}, 1.25f, 1.0f, 0.0f},      // region 6: past v1
    }};
    for (const Case& c : cases) {
        float s = -1.0f, t = -1.0f;
        const X87 d = pointTriangleDistSq(c.p, v0, v1, v2, &s, &t);
        EXPECT_EQ(d, c.distSq) << c.p.x << " " << c.p.y << " " << c.p.z;
        EXPECT_EQ(s, c.s) << c.p.x << " " << c.p.y;
        EXPECT_EQ(t, c.t) << c.p.x << " " << c.p.y;
    }
}

// MA 0x001fa320: a unit quad of two triangles.
TEST(SpatialIntersect, RayMesh) {
    const std::array<float, 12> verts{0, 0, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0};
    const std::array<std::uint16_t, 6> idx{0, 1, 2, 0, 2, 3};
    IndexedMesh mesh;
    mesh.triangleCount = 2;
    mesh.indices = idx.data();
    mesh.vertexCount = 4;
    mesh.vertices = reinterpret_cast<const std::byte*>(verts.data());
    MeshHit hit;
    EXPECT_TRUE(rayMesh(makeRay({0.25f, 0.75f, -1}, {0, 0, 1}), mesh, false, &hit));
    EXPECT_EQ(hit.t, 1.0f);
    EXPECT_EQ(hit.v0, Vec3(0, 0, 0));
    EXPECT_EQ(hit.v1, Vec3(1, 1, 0));
    EXPECT_EQ(hit.v2, Vec3(0, 1, 0));
    EXPECT_EQ(hit.normal, Vec3(0, 0, 1));
    EXPECT_FALSE(rayMesh(makeRay({2, 2, -1}, {0, 0, 1}), mesh, false, &hit));
    EXPECT_TRUE(rayMesh(makeRay({0.75f, 0.25f, -1}, {0, 0, 1}), mesh, true, nullptr));
}

// MA 0x0021ee90 Circle::Classify
TEST(SpatialCircle, Classify) {
    const Circle cell{0, 0, 1};
    EXPECT_EQ(classify(cell, {5, 0, 1}), CircleOverlap::Outside);
    EXPECT_EQ(classify(cell, {1.5f, 0, 1}), CircleOverlap::Overlaps);
    EXPECT_EQ(classify(cell, {0, 0, 0.5f}), CircleOverlap::Overlaps); // the cell holds the query
    EXPECT_EQ(classify(cell, {0.5f, 0, 3}), CircleOverlap::Inside);   // the query holds the cell
}

// MA 0x0021ef00: the 2D ray and circle test.
TEST(SpatialCircle, RayCircle) {
    Ray2 ray;
    ray.origin = {-10, 0};
    ray.dir = {1, 0};
    float t = 0.0f;
    EXPECT_EQ(rayCircle(ray, {0, 0, 2}, &t), 1);
    EXPECT_EQ(t, 8.0f);
    ray.origin = {0, 0};
    EXPECT_EQ(rayCircle(ray, {0, 0, 2}, &t), 2);
    EXPECT_EQ(t, 2.0f);
    ray.origin = {10, 0};
    EXPECT_EQ(rayCircle(ray, {0, 0, 2}, &t), 0);
    ray.origin = {-10, 5};
    EXPECT_EQ(rayCircle(ray, {0, 0, 2}, &t), 0);
}

namespace {

// A box frustum: near z = 1, far z = 10, sides at x and y = +-5, normals out.
Frustum boxFrustum() {
    Frustum f;
    f.planes[0] = makePlane({0, 0, 1}, {0, 0, -1});
    f.planes[1] = makePlane({0, 0, 10}, {0, 0, 1});
    f.planes[2] = makePlane({-5, 0, 0}, {-1, 0, 0});
    f.planes[3] = makePlane({5, 0, 0}, {1, 0, 0});
    f.planes[4] = makePlane({0, -5, 0}, {0, -1, 0});
    f.planes[5] = makePlane({0, 5, 0}, {0, 1, 0});
    return f;
}

} // namespace

// MA 0x001f9440, 0x001f9490: the planes in order, the culling plane counted.
TEST(SpatialFrustum, ClassifySphere) {
    const Frustum f = boxFrustum();
    Sphere s;
    s.set({0, 0, 5}, 1.0f);
    EXPECT_EQ(classifySphere(s, f), Containment::Inside);
    s.set({0, 0, 1}, 1.0f);
    EXPECT_EQ(classifySphere(s, f), Containment::Intersects);
    const auto before = frustumCullCounters();
    s.set({0, 0, 20}, 1.0f);
    EXPECT_EQ(classifySphere(s, f), Containment::Outside);
    EXPECT_EQ(frustumCullCounters()[1], before[1] + 1);
    EXPECT_EQ(frustumCullCounters()[0], before[0]);
    EXPECT_EQ(classifySpherePlane(s, f.planes[0]), Containment::Inside);
}

// MA 0x001f9490: only the first five planes' results are ORed; a sphere cut
// by the last plane (planes[5], y = 5) alone is Inside, one cut by planes[4]
// (y = -5) alone Intersects.
TEST(SpatialFrustum, ClassifySphereDropsLastPlaneCut) {
    const Frustum f = boxFrustum();
    Sphere s;
    s.set({0, 5, 5}, 1.0f);
    EXPECT_EQ(classifySpherePlane(s, f.planes[5]), Containment::Intersects);
    EXPECT_EQ(classifySphere(s, f), Containment::Inside);
    s.set({0, -5, 5}, 1.0f);
    EXPECT_EQ(classifySpherePlane(s, f.planes[4]), Containment::Intersects);
    EXPECT_EQ(classifySphere(s, f), Containment::Intersects);
}

// MA 0x0021ed50: the four edges cut by the near plane, then by the far plane.
TEST(SpatialFrustum, CornerPoints) {
    std::vector<Vec3> corners;
    boxFrustum().cornerPoints(corners);
    const std::vector<Vec3> expected{{-5, -5, 1},  {-5, 5, 1},  {5, 5, 1},  {5, -5, 1},
                                     {-5, -5, 10}, {-5, 5, 10}, {5, 5, 10}, {5, -5, 10}};
    EXPECT_EQ(corners, expected);
}
