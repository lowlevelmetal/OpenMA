#pragma once

// The engine math library's intersection tests (MA 0x001f8d40-0x001fa740):
// planes, rays, spheres, triangles, oriented boxes and indexed meshes, used
// by the bounding volumes, the scene queries, the terrain ray casts and the
// building cutter. 32-bit floats with the x87 model of core/X87.h: values
// the original keeps on the x87 stack are X87 here and are rounded to float
// exactly where it stores them. The parity record is
// docs/parity/E18-spatial.md.

#include "core/Geometry.h"
#include "core/Vector.h"
#include "core/X87.h"
#include "engine/spatial/Sphere.h"

#include <cstddef>
#include <cstdint>

namespace ma::engine {

// MA 0x001f8d40 (unnamed): the line where two planes meet. With n1, n2 the
// normals, aa = float(|n1|²), ab = float(n1 . n2), bb = float(|n2|²) and
// det = float(bb aa - ab ab): |det| < 1e-6 (parallel planes) fails;
// otherwise c1 = float(-((bb d1 - ab d2) / det)), c2 = float(-((aa d2 -
// ab d1) / det)) (through the unrounded reciprocal), and `line` is set
// (Ray::Set) to the point c1 n1 + c2 n2 and the direction n1 x n2.
bool planePlaneIntersection(const Plane& a, const Plane& b, Ray& line);

// MA 0x001f8eb0 (unnamed): two spheres overlap (touching counts) unless
// (ra + rb)² < |cb - ca|², all unrounded; a NaN counts as overlapping.
bool spheresOverlap(const Sphere& a, const Sphere& b);

// MA 0x001f8f00 (unnamed): a ray against a sphere. A radius at or below
// 0.0002f misses (0). With m = centre - origin unrounded, p = float(m . dir),
// s = float(|m|²) and rr = float(r r): p < 0 with s > rr misses; h = s - p p
// > rr misses; otherwise q = Math::Sqrt(float(rr - h)) and the origin is
// outside (s > rr: t = float(p - q), result 1) or inside (t = float(q + p),
// result 2). *t receives t; *normal the unit normal at Ray::PointAt(t):
// (point - centre) times 1/r, x with the unrounded reciprocal, y and z with
// it rounded to float.
int raySphere(const Ray& ray, const Sphere& sphere, float* t, Vec3* normal);

// MA 0x001f9080 (unnamed): a ray (as a line) against a plane. denom =
// -((dz nz + dy ny) + nx dx); exactly 0 fails. *t = float((((nz oz + ny oy)
// + ox nx) + d) / float(denom)), which can be negative.
bool rayPlane(const Ray& ray, const Plane& plane, float* t);

// MA 0x001f90e0 (unnamed): the same with the unrounded denominator, and only
// hits in front of the origin: *t receives the parameter whenever denom is
// not 0, and the result is t >= 0 (a NaN fails).
bool rayPlaneForward(const Ray& ray, const Plane& plane, float* t);

// MA 0x001f9150 (unnamed): calls slot 1 of the box's vtable, which for both
// box classes that fill it (0x2eba0c: MA 0x001f76a0, 0x2eba14: MA 0x001f8660
// via 0x001fa130) is the ray and box test without a normal. OpenMA's Obb has
// no vtable, so this is rayHitsObb.
bool obbRayTest(const Ray& ray, const Obb& box, float* t);

// MA 0x001f9170 (unnamed): Moller-Trumbore ray and triangle test. The
// edges e1 = v1 - v0, e2 = v2 - v0 and p = dir x e2 are stored as floats;
// det = float(p . e1), |det| < 0.0002f misses; inv = float(1 / det). The
// barycentric u (from s = origin - v0, with s.z unrounded in its first
// product) fails when u < 0 or float(u) > 1, v (from q = s x e1, q.z
// unrounded in its first product) when v < 0 or float(u) + v > 1, and the
// distance t when t < 0. *t receives float(t).
bool rayTriangle(const Ray& ray, const Vec3& v0, const Vec3& v1, const Vec3& v2, float* t);

// MA 0x001f9380 (unnamed): a sphere against an oriented box: for each axis
// the excess e = |float(d . axis)| - extent of the centre offset d (stored as
// floats) adds e e to a float sum when e > 0; the result is sum <= r r
// (unrounded; a NaN fails).
bool sphereObbOverlap(const Sphere& sphere, const Obb& box);

// MA 0x001f95b0 Math::PointTriangleDistSq (named SegmentTriangleIntersect
// before; the port shows it is Eberly's point to triangle distance): the
// squared distance from p to the triangle v0 v1 v2 by the seven regions of
// the (s, t) parameter plane. E0 = v1 - v0 stays on the x87 stack, E1 =
// v2 - v0 and D = v0 - p are stored, so are a = E0.E0, b = E0.E1, c =
// E1.E1, d = E0.D, e = E1.D, f = D.D and det = |float(c a - b b)|. Returns
// Math::Abs of the float distance; *s and *t (when given) receive the
// closest point's parameters (point = v0 + s E0 + t E1).
X87 pointTriangleDistSq(const Vec3& p, const Vec3& v0, const Vec3& v1, const Vec3& v2, float* s, float* t);

// MA 0x001f9cf0 (unnamed): a ray against an oriented box by slabs. A
// direction within 0.0002f of zero in every component (at or below it) misses
// (MA 0x0004c6d0 Vector3::NearlyEqual, core's Vec3::nearlyEqual). For each axis: when |float(axis . dir)| >
// 0.0002f the two slab distances come from the axis plane through the centre (MA 0x001f90e0) plus and minus
// extent / projection, the near and far candidates update the running maximum near (from -1e38) and minimum
// far (from 1e38) and the axes that gave them; otherwise the ray is parallel and misses if its origin is
// outside either face plane (MA 0x001f6f40 Plane::Set through the face centre). A near beyond far or a far
// behind the origin misses. Result 1 (entering at near) when near > 0, else 2 (the origin inside, leaving at
// far); *t receives that distance and *normal the hit face's axis, negated when the ray runs along it.
int rayObb(const Ray& ray, const Obb& box, float* t, Vec3* normal);

// MA 0x001fa130 (unnamed): rayObb without a normal, true on any hit. The
// original copies the box into a temporary of class 0x2eba0c first.
bool rayHitsObb(const Ray& ray, const Obb& box, float* t);

// An indexed triangle mesh as the original passes it: 16-bit indices,
// `indexStride` indices from one triangle to the next, and vertex positions
// (three floats at offset 0) `vertexStride` bytes apart.
struct IndexedMesh {
    int triangleCount = 0;
    const std::uint16_t* indices = nullptr;
    int indexStride = 3;
    int vertexCount = 0;
    const std::byte* vertices = nullptr;
    int vertexStride = 12;
};

// What rayMesh reports about the nearest triangle it hits.
struct MeshHit {
    float t = 0.0f;
    Vec3 v0, v1, v2;
    Vec3 normal; // (v1 - v0) x (v2 - v0), not normalized
};

// MA 0x001fa320 Math::RayMeshIntersect (named OBB::FitPoints before; the
// port shows it intersects a ray with an indexed mesh): a plane through the
// ray (normal dir x normalize(up x dir), up = +X, or +Y when |up . dir| <
// 0.001, a double constant) sorts the vertices into two sides; only triangles
// with vertices on both sides are tested (MA 0x001f9170). The nearest hit
// wins, or the first when `firstHit`. Fills the hit fields the original
// writes and returns whether any triangle was hit.
bool rayMesh(const Ray& ray, const IndexedMesh& mesh, bool firstHit, MeshHit* hit);

} // namespace ma::engine
