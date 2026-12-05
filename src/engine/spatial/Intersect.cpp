#include "engine/spatial/Intersect.h"

#include "core/Scalar.h"

#include <array>
#include <bit>
#include <cstring>
#include <vector>

namespace ma::engine {

namespace {

constexpr X87 mul(float a, float b) {
    return static_cast<X87>(a) * b;
}

// 1e38f (0x7e967699) and -1e38f (0xfe967699), the slab test's starting far
// and near distances and the mesh test's starting best distance.
constexpr float kFar = std::bit_cast<float>(0x7e967699u);
constexpr float kNear = std::bit_cast<float>(0xfe967699u);

// MA 0x0004c6d0 Vector3::NearlyEqual (core's math library, not in core/ yet):
// every component's |a - b| (the difference stored as a float) below eps.
bool nearlyEqual(const Vec3& a, const Vec3& b, float eps) {
    return math::abs(a.x - b.x) < eps && math::abs(a.y - b.y) < eps && math::abs(a.z - b.z) < eps;
}

Vec3 readVertex(const IndexedMesh& mesh, int index) {
    Vec3 v;
    std::memcpy(&v, mesh.vertices + static_cast<std::ptrdiff_t>(index) * mesh.vertexStride, sizeof v);
    return v;
}

} // namespace

// MA 0x001f8d40 (unnamed): plane-plane intersection
bool planePlaneIntersection(const Plane& a, const Plane& b, Ray& line) {
    const Vec3& n1 = a.normal;
    const Vec3& n2 = b.normal;
    const float aa = static_cast<float>((mul(n1.x, n1.x) + mul(n1.y, n1.y)) + mul(n1.z, n1.z));
    const float ab = static_cast<float>((mul(n2.z, n1.z) + mul(n2.y, n1.y)) + mul(n2.x, n1.x));
    const float bb = static_cast<float>((mul(n2.x, n2.x) + mul(n2.y, n2.y)) + mul(n2.z, n2.z));
    const float det = static_cast<float>(mul(bb, aa) - mul(ab, ab));
    if (math::abs(det) < kNormalizeEpsilon)
        return false;
    const X87 inv = 1.0 / static_cast<X87>(det);
    const float c1 = static_cast<float>(-((mul(bb, a.d) - mul(ab, b.d)) * inv));
    const float c2 = static_cast<float>(-((mul(aa, b.d) - mul(ab, a.d)) * inv));
    const Vec3 dir = n1.cross(n2); // MA 0x000610d0 Vec3::Cross
    // The point c1 n1 + c2 n2: the second plane's products are formed first
    // (z spilled), the first plane's y and z are spilled before the sums.
    const X87 bx = mul(c2, n2.x);
    const X87 by = mul(c2, n2.y);
    const float bz = static_cast<float>(mul(c2, n2.z));
    const X87 ax = mul(c1, n1.x);
    const float ay = static_cast<float>(mul(c1, n1.y));
    const float az = static_cast<float>(mul(c1, n1.z));
    const Vec3 point{static_cast<float>(ax + bx), static_cast<float>(static_cast<X87>(ay) + by),
                     static_cast<float>(static_cast<X87>(az) + bz)};
    line.set(point, dir);
    return true;
}

// MA 0x001f8eb0 (unnamed): sphere-sphere overlap
bool spheresOverlap(const Sphere& a, const Sphere& b) {
    const X87 dx = static_cast<X87>(b.center.x) - a.center.x;
    const X87 dy = static_cast<X87>(b.center.y) - a.center.y;
    const X87 dz = static_cast<X87>(b.center.z) - a.center.z;
    const X87 sum = static_cast<X87>(a.radius) + b.radius;
    const X87 distSq = (dz * dz + dx * dx) + dy * dy;
    return !(sum * sum < distSq);
}

// MA 0x001f8f00 (unnamed): ray-sphere
int raySphere(const Ray& ray, const Sphere& sphere, float* t, Vec3* normal) {
    if (sphere.radius <= kVolumeMinRadius) // ordered: a NaN radius goes on
        return 0;
    const X87 mx = static_cast<X87>(sphere.center.x) - ray.origin.x;
    const X87 my = static_cast<X87>(sphere.center.y) - ray.origin.y;
    const X87 mz = static_cast<X87>(sphere.center.z) - ray.origin.z;
    const float proj = static_cast<float>((mz * ray.dir.z + my * ray.dir.y) + mx * ray.dir.x);
    const float distSq = static_cast<float>((mz * mz + my * my) + mx * mx);
    const float rSq = static_cast<float>(mul(sphere.radius, sphere.radius));
    if (proj < 0.0f && distSq > rSq)
        return 0; // behind the origin, which is outside
    const X87 h = static_cast<X87>(distSq) - mul(proj, proj);
    if (h > rSq)
        return 0; // the line passes outside
    const X87 q = math::sqrt(static_cast<float>(static_cast<X87>(rSq) - h));
    int result;
    float hit;
    if (distSq > rSq) {
        hit = static_cast<float>(static_cast<X87>(proj) - q);
        result = 1;
    } else {
        hit = static_cast<float>(q + proj);
        result = 2;
    }
    if (t)
        *t = hit;
    if (normal) {
        const Vec3 p = ray.pointAt(hit);
        const X87 nx = static_cast<X87>(p.x) - sphere.center.x;
        const X87 ny = static_cast<X87>(p.y) - sphere.center.y;
        const float nz = p.z - sphere.center.z;
        // FST keeps the reciprocal on the stack for x and stores it for y, z.
        const X87 inv = 1.0 / static_cast<X87>(sphere.radius);
        const float invF = static_cast<float>(inv);
        normal->x = static_cast<float>(inv * nx);
        normal->y = static_cast<float>(ny * invF);
        normal->z = static_cast<float>(mul(nz, invF));
    }
    return result;
}

// MA 0x001f9080 (unnamed): ray-plane
bool rayPlane(const Ray& ray, const Plane& plane, float* t) {
    const X87 denom =
        -((mul(ray.dir.z, plane.normal.z) + mul(ray.dir.y, plane.normal.y)) + mul(plane.normal.x, ray.dir.x));
    const float denomF = static_cast<float>(denom); // FST, then the compare pops the unrounded value
    if (denom == 0.0)
        return false;
    if (t) {
        const X87 num = ((mul(plane.normal.z, ray.origin.z) + mul(plane.normal.y, ray.origin.y)) +
                         mul(ray.origin.x, plane.normal.x)) +
                        plane.d;
        *t = static_cast<float>(num / denomF);
    }
    return true;
}

// MA 0x001f90e0 (unnamed): ray-plane, forward only
bool rayPlaneForward(const Ray& ray, const Plane& plane, float* t) {
    const X87 denom =
        -((mul(ray.dir.z, plane.normal.z) + mul(ray.dir.y, plane.normal.y)) + mul(plane.normal.x, ray.dir.x));
    if (denom == 0.0)
        return false;
    const X87 num = ((mul(plane.normal.z, ray.origin.z) + mul(plane.normal.y, ray.origin.y)) +
                     mul(ray.origin.x, plane.normal.x)) +
                    plane.d;
    const X87 hit = num / denom;
    if (t)
        *t = static_cast<float>(hit);
    return hit >= 0.0;
}

// MA 0x001f9150 (unnamed): the box's slot 1
bool obbRayTest(const Ray& ray, const Obb& box, float* t) {
    return rayHitsObb(ray, box, t);
}

// MA 0x001f9170 (unnamed): ray-triangle (Moller-Trumbore)
bool rayTriangle(const Ray& ray, const Vec3& v0, const Vec3& v1, const Vec3& v2, float* t) {
    const Vec3& d = ray.dir;
    const Vec3 e1 = v1 - v0;
    const Vec3 e2 = v2 - v0;
    const float px = static_cast<float>(mul(e2.z, d.y) - mul(e2.y, d.z));
    const float py = static_cast<float>(mul(e2.x, d.z) - mul(e2.z, d.x));
    const float pz = static_cast<float>(mul(e2.y, d.x) - mul(e2.x, d.y));
    const float det = static_cast<float>((mul(py, e1.y) + mul(pz, e1.z)) + mul(px, e1.x));
    if (math::abs(det) < kVolumeMinRadius)
        return false; // parallel (a NaN goes on)
    const float inv = static_cast<float>(1.0 / static_cast<X87>(det));
    const float sx = ray.origin.x - v0.x;
    const float sy = ray.origin.y - v0.y;
    const X87 szWide = static_cast<X87>(ray.origin.z) - v0.z; // FST: used once before the stored copy
    const float sz = static_cast<float>(szWide);
    const X87 u = ((szWide * pz + mul(sy, py)) + mul(sx, px)) * inv;
    const float uF = static_cast<float>(u);
    if (u < 0.0)
        return false;
    if (uF > 1.0f)
        return false;
    const float qx = static_cast<float>(mul(sy, e1.z) - mul(sz, e1.y));
    const float qy = static_cast<float>(mul(sz, e1.x) - mul(sx, e1.z));
    const X87 qzWide = mul(e1.y, sx) - mul(sy, e1.x);
    const float qz = static_cast<float>(qzWide);
    const X87 v = ((qzWide * d.z + mul(qy, d.y)) + mul(qx, d.x)) * inv;
    if (v < 0.0)
        return false;
    if (static_cast<X87>(uF) + v > 1.0)
        return false;
    const X87 dist = ((mul(qz, e2.z) + mul(qy, e2.y)) + mul(qx, e2.x)) * inv;
    if (dist < 0.0)
        return false;
    if (t)
        *t = static_cast<float>(dist);
    return true;
}

// MA 0x001f9380 (unnamed): sphere-OBB
bool sphereObbOverlap(const Sphere& sphere, const Obb& box) {
    const float dx = sphere.center.x - box.center.x;
    const float dy = sphere.center.y - box.center.y;
    const float dz = sphere.center.z - box.center.z;
    float excessSq = 0.0f;
    for (int i = 0; i < 3; ++i) {
        const Vec3& a = box.axis[i];
        const float proj = static_cast<float>((mul(dz, a.z) + mul(dx, a.x)) + mul(dy, a.y));
        const X87 excess = math::abs(proj) - box.extent[i];
        if (excess > 0.0)
            excessSq = static_cast<float>(excess * excess + excessSq);
    }
    return excessSq <= mul(sphere.radius, sphere.radius);
}

// MA 0x001f95b0 Math::PointTriangleDistSq
X87 pointTriangleDistSq(const Vec3& p, const Vec3& v0, const Vec3& v1, const Vec3& v2, float* sOut,
                        float* tOut) {
    // E0 on the x87 stack, E1 and D stored.
    const X87 e0x = static_cast<X87>(v1.x) - v0.x;
    const X87 e0y = static_cast<X87>(v1.y) - v0.y;
    const X87 e0z = static_cast<X87>(v1.z) - v0.z;
    const Vec3 e1 = v2 - v0;
    const Vec3 dv = v0 - p;
    const float a = static_cast<float>((e0x * e0x + e0z * e0z) + e0y * e0y);
    const float b = static_cast<float>((e1.x * e0x + e1.z * e0z) + e1.y * e0y);
    const float c = static_cast<float>((mul(e1.z, e1.z) + mul(e1.y, e1.y)) + mul(e1.x, e1.x));
    const float d = static_cast<float>((dv.x * e0x + dv.z * e0z) + dv.y * e0y);
    const float e = static_cast<float>((mul(dv.z, e1.z) + mul(dv.y, e1.y)) + mul(dv.x, e1.x));
    const float f = static_cast<float>((mul(dv.z, dv.z) + mul(dv.y, dv.y)) + mul(dv.x, dv.x));
    const float det = static_cast<float>(math::abs(static_cast<float>(mul(c, a) - mul(b, b))));
    const float s0 = static_cast<float>(mul(e, b) - mul(d, c));
    X87 t = mul(d, b) - mul(e, a); // stays on the stack

    // The distance in the common form and the region ends' forms.
    const auto general = [&](X87 s, X87 tt) {
        return ((tt * c + s * b) + (static_cast<X87>(e) + e)) * tt +
               ((tt * b + s * a) + (static_cast<X87>(d) + d)) * s + f;
    };
    const X87 atS1 = ((static_cast<X87>(d) + d) + f) + a; // s = 1, t = 0
    const X87 atT1 = ((static_cast<X87>(e) + e) + f) + c; // s = 0, t = 1
    const auto denomOf = [&] { return (static_cast<X87>(a) - (static_cast<X87>(b) + b)) + c; };

    X87 s = 0.0;
    X87 dist = 0.0;
    // s = -d/a on the edge t = 0, t = -e/c on the edge s = 0.
    const auto alongS = [&] {
        s = -(static_cast<X87>(d) / a);
        dist = d * s + f;
    };
    const auto alongT = [&] {
        t = -(static_cast<X87>(e) / c);
        dist = e * t + f;
    };
    // The edge s = 0 from the e test (regions 3 and 4).
    const auto edgeS0 = [&] {
        s = 0.0;
        if (e >= 0.0f) {
            t = 0.0;
            dist = f;
        } else if (-e >= c) {
            t = 1.0;
            dist = atT1;
        } else {
            alongT();
        }
    };
    // The edge t = 0 from the -d test (regions 4 and 5).
    const auto edgeT0FromMinusD = [&] {
        t = 0.0;
        if (-d >= a) {
            s = 1.0;
            dist = atS1;
        } else {
            alongS();
        }
    };

    if (static_cast<X87>(s0) + t <= det) {
        if (s0 < 0.0f) {
            if (t < 0.0) {
                // Region 4.
                if (d < 0.0f)
                    edgeT0FromMinusD();
                else
                    edgeS0();
            } else {
                // Region 3.
                edgeS0();
            }
        } else if (t < 0.0) {
            // Region 5.
            if (d >= 0.0f) {
                s = 0.0;
                t = 0.0;
                dist = f;
            } else {
                edgeT0FromMinusD();
            }
        } else {
            // Region 0: inside the triangle.
            const X87 inv = 1.0 / static_cast<X87>(det);
            s = static_cast<float>(s0 * inv);
            t = t * inv;
            dist = general(s, t);
        }
    } else if (s0 < 0.0f) {
        // Region 2.
        const float tmp0 = static_cast<float>(static_cast<X87>(d) + b);
        const X87 tmp1 = static_cast<X87>(e) + c;
        if (tmp1 > tmp0) {
            const X87 numer = tmp1 - tmp0;
            const X87 denom = denomOf();
            if (numer >= denom) {
                s = 1.0;
                t = 0.0;
                dist = atS1;
            } else {
                s = static_cast<float>(numer / denom);
                t = 1.0 - s;
                dist = general(s, t);
            }
        } else {
            s = 0.0;
            if (tmp1 <= 0.0) {
                t = 1.0;
                dist = atT1;
            } else if (e >= 0.0f) {
                t = 0.0;
                dist = f;
            } else {
                alongT();
            }
        }
    } else if (t < 0.0) {
        // Region 6.
        const X87 tmp0 = static_cast<X87>(e) + b;
        const X87 tmp1 = static_cast<X87>(d) + a;
        const float tmp1F = static_cast<float>(tmp1);
        if (tmp1 > tmp0) {
            const X87 numer = tmp1F - tmp0;
            const X87 denom = denomOf();
            if (numer >= denom) {
                s = 0.0;
                t = 1.0;
                dist = atT1;
            } else {
                t = numer / denom;
                s = 1.0 - t;
                dist = general(s, t);
            }
        } else {
            t = 0.0;
            if (tmp1F <= 0.0f) {
                s = 1.0;
                dist = atS1;
            } else if (d >= 0.0f) {
                s = 0.0;
                dist = f;
            } else {
                alongS();
            }
        }
    } else {
        // Region 1.
        const X87 numer = ((static_cast<X87>(e) + c) - b) - d;
        const float numerF = static_cast<float>(numer);
        if (numer <= 0.0) {
            s = 0.0;
            t = 1.0;
            dist = atT1;
        } else {
            const X87 denom = denomOf();
            if (numerF >= denom) {
                s = 1.0;
                t = 0.0;
                dist = atS1;
            } else {
                s = static_cast<float>(numerF / denom);
                t = 1.0 - s;
                dist = general(s, t);
            }
        }
    }
    if (sOut)
        *sOut = static_cast<float>(s);
    if (tOut)
        *tOut = static_cast<float>(t);
    return math::abs(static_cast<float>(dist));
}

// MA 0x001f9cf0 (unnamed): ray-OBB slabs
int rayObb(const Ray& ray, const Obb& box, float* t, Vec3* normal) {
    if (nearlyEqual(ray.dir, Vec3{}, kVolumeMinRadius))
        return 0;
    float tNear = kNear;
    float tFar = kFar;
    int nearAxis = 10; // the original's "none", never read on a hit
    int farAxis = 10;
    std::array<float, 3> proj{};
    for (int i = 0; i < 3; ++i) {
        const Vec3& a = box.axis[i];
        const float extent = box.extent[i];
        // The axis plane through the centre.
        Plane slab;
        slab.point = box.center;
        slab.normal = a;
        slab.d =
            static_cast<float>(-((mul(box.center.z, a.z) + mul(box.center.y, a.y)) + mul(a.x, box.center.x)));
        proj[i] = static_cast<float>((mul(a.z, ray.dir.z) + mul(a.y, ray.dir.y)) + mul(a.x, ray.dir.x));
        if (math::abs(proj[i]) > kVolumeMinRadius) {
            float centre = 0.0f;
            rayPlaneForward(ray, slab, &centre); // its result is not used
            const X87 half = static_cast<X87>(extent) / proj[i];
            const float t1 = static_cast<float>(static_cast<X87>(centre) - half);
            const X87 t2 = half + centre;
            if (!(t1 > 0.0f) && !(t2 > 0.0))
                return 0; // both slab faces behind the origin
            if (t1 > t2) {
                if (t1 < tFar) {
                    tFar = t1;
                    farAxis = i;
                }
                if (t2 > tNear) {
                    tNear = static_cast<float>(t2);
                    nearAxis = i;
                }
            } else {
                if (t2 < tFar) {
                    tFar = static_cast<float>(t2);
                    farAxis = i;
                }
                if (t1 > tNear) {
                    tNear = t1;
                    nearAxis = i;
                }
            }
        } else {
            // Parallel to the slab: miss when the origin is outside either
            // face. The faces' centres: + extent axis (x with the unrounded
            // product, y and z spilled), then - extent axis.
            const float plusY = static_cast<float>(mul(extent, a.y));
            const float plusZ = static_cast<float>(mul(extent, a.z));
            const Vec3 plus{static_cast<float>(mul(extent, a.x) + box.center.x),
                            static_cast<float>(static_cast<X87>(plusY) + box.center.y),
                            static_cast<float>(static_cast<X87>(plusZ) + box.center.z)};
            Plane face;
            face.set(plus, a);
            const auto outside = [&](const Plane& pl) {
                return ((mul(pl.normal.x, ray.origin.x) + mul(pl.normal.z, ray.origin.z)) +
                        mul(pl.normal.y, ray.origin.y)) +
                           pl.d >
                       0.0;
            };
            if (outside(face))
                return 0;
            const Vec3 back{-a.x, -a.y, -a.z};
            const float minusY = static_cast<float>(mul(extent, a.y));
            const float minusZ = static_cast<float>(mul(extent, a.z));
            const Vec3 minus{static_cast<float>(static_cast<X87>(box.center.x) - mul(extent, a.x)),
                             box.center.y - minusY, box.center.z - minusZ};
            face.set(minus, back);
            if (outside(face))
                return 0;
        }
        if (tNear > tFar)
            return 0;
        if (tFar < 0.0f)
            return 0;
    }
    if (t)
        *t = tNear > 0.0f ? tNear : tFar;
    if (normal) {
        const int axis = tNear > 0.0f ? nearAxis : farAxis;
        // The original indexes its arrays with the "none" index 10 if no
        // slab ever set the axis, which cannot happen with unit axes and a
        // non-zero direction; OpenMA leaves the normal unwritten then.
        if (axis < 3) {
            *normal = box.axis[axis];
            if (proj[axis] > 0.0f)
                *normal = {normal->x * -1.0f, normal->y * -1.0f, normal->z * -1.0f};
        }
    }
    return tNear > 0.0f ? 1 : 2;
}

// MA 0x001fa130 (unnamed): ray-OBB, any hit
bool rayHitsObb(const Ray& ray, const Obb& box, float* t) {
    return rayObb(ray, box, t, nullptr) != 0;
}

// MA 0x001fa320 Math::RayMeshIntersect
bool rayMesh(const Ray& ray, const IndexedMesh& mesh, bool firstHit, MeshHit* hit) {
    const Vec3& d = ray.dir;
    Vec3 up{1.0f, 0.0f, 0.0f};
    const float alongUp = static_cast<float>((mul(d.z, up.z) + mul(d.y, up.y)) + mul(up.x, d.x));
    if (math::abs(alongUp) < 0.001) // a double constant, MA 0x2eca58
        up = {0.0f, 1.0f, 0.0f};
    Vec3 side = up.cross(d);
    side.normalize(); // MA 0x00037c50 Vector3::Normalize
    Plane split;
    split.set(ray.origin, d.cross(side));

    // Which side of the plane each vertex lies on. The original keeps this in
    // a static vector (MA 0x4f7fe4, freed at exit by 0x00238420).
    std::vector<std::uint8_t> sides(static_cast<std::size_t>(mesh.vertexCount > 0 ? mesh.vertexCount : 0));
    for (int i = 0; i < mesh.vertexCount; ++i) {
        const Vec3 v = readVertex(mesh, i);
        const X87 dist =
            ((mul(split.normal.x, v.x) + mul(split.normal.z, v.z)) + mul(split.normal.y, v.y)) + split.d;
        sides[static_cast<std::size_t>(i)] = dist > 0.0 ? 1 : 0;
    }

    float best = kFar;
    bool found = false;
    int bestIndex = -1;
    for (int k = 0; k < mesh.triangleCount; ++k) {
        const std::uint16_t* tri = mesh.indices + static_cast<std::ptrdiff_t>(k) * mesh.indexStride;
        const std::uint8_t s1 = sides[tri[1]];
        if (sides[tri[0]] == s1 && s1 == sides[tri[2]])
            continue; // the whole triangle on one side
        float t = kFar;
        if (rayTriangle(ray, readVertex(mesh, tri[0]), readVertex(mesh, tri[1]), readVertex(mesh, tri[2]),
                        &t) &&
            t < best) {
            best = t;
            found = true;
            bestIndex = k;
            if (firstHit)
                break;
        }
    }
    if (!found)
        return false;
    if (hit) {
        const std::uint16_t* tri = mesh.indices + static_cast<std::ptrdiff_t>(bestIndex) * mesh.indexStride;
        hit->t = best;
        hit->v0 = readVertex(mesh, tri[0]);
        hit->v1 = readVertex(mesh, tri[1]);
        hit->v2 = readVertex(mesh, tri[2]);
        // The normal from the vertices just written: e1 on the stack, e2's
        // x and y stored, its z not.
        const X87 e1x = static_cast<X87>(hit->v1.x) - hit->v0.x;
        const X87 e1y = static_cast<X87>(hit->v1.y) - hit->v0.y;
        const X87 e1z = static_cast<X87>(hit->v1.z) - hit->v0.z;
        const float e2x = hit->v2.x - hit->v0.x;
        const float e2y = hit->v2.y - hit->v0.y;
        const X87 e2z = static_cast<X87>(hit->v2.z) - hit->v0.z;
        hit->normal = {static_cast<float>(e2z * e1y - e2y * e1z), static_cast<float>(e1z * e2x - e2z * e1x),
                       static_cast<float>(e2y * e1x - e1y * e2x)};
    }
    return true;
}

} // namespace ma::engine
