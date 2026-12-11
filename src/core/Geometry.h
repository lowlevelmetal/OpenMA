#pragma once

// The geometry of the engine's math library (MA 0x001f6f40-0x001f9cc0):
// oriented boxes, rays, planes and point distances. The collision volumes
// built on them (CompoundVolume, SphereVolume, OBBVolume, MA 0x001f8a80-
// 0x001fb440) belong to the scene and are not here.

#include "core/Matrix.h"
#include "core/Vector.h"
#include "core/X87.h"

namespace ma {

// An oriented box: centre, three unit axes and the half extents along them.
// The original object has a vtable at +0, the centre at +4, the axes at
// +0x10, +0x1c, +0x28 and the extents at +0x34.
struct Obb {
    Vec3 center;
    Vec3 axis[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    Vec3 extent;

    // MA 0x001f74e0 OBB::Set: everything as given.
    void set(const Vec3& c, const Vec3& a0, const Vec3& a1, const Vec3& a2, float e0, float e1, float e2);
    // MA 0x001f7560 OBB::SetFromAxes: the axes normalized; each extent is
    // its axis's length (Vector3::Normalize's result rounded to float).
    void setFromAxes(const Vec3& c, const Vec3& a0, const Vec3& a1, const Vec3& a2);
    // MA 0x001f8600 OBB::SetAxisAligned: the world axes with the given extents.
    void setAxisAligned(const Vec3& c, float e0, float e1, float e2);
    // MA 0x001f75f0 OBB::Transform: dst = src through m. The axes go through
    // the upper 3x3 and are normalized (Vector3::NormalizeCopy); the extents
    // are scaled by the axes' lengths. dst may be src.
    static void transform(const Obb& src, const Mat44& m, Obb& dst);
    // MA 0x001f76c0 OBB::Intersects: the separating-axis test over the 15
    // axes (the 3 + 3 face normals, then the 9 edge cross products), each
    // projection summed in the original's order. True when no axis separates
    // the boxes (touching counts as intersecting).
    bool intersects(const Obb& b) const;
    // MA 0x001f71e0 (slot 0 of the box vtables 0x2eba04, 0x2eba0c, 0x2eba14):
    // the eight corners, centre + (+-A +-B +-C) with A, B, C the axes scaled
    // by their extents, in the order (A+B)-C, (A+B)+C, (A-B)+C, (A-B)-C,
    // (-A+B)-C, (-A+B)+C, (-A-B)+C, (-A-B)-C.
    void corners(Vec3 (&out)[8]) const;
};

// A ray: origin and unit direction.
struct Ray {
    Vec3 origin;
    Vec3 dir;

    // MA 0x001f7d20 Ray::Set: the direction normalized (Vec3::SetNormalized).
    void set(const Vec3& o, const Vec3& d);
    // MA 0x001f7d50 Ray::PointAt: origin + t * dir; the z product is
    // spilled as a float before its sum.
    Vec3 pointAt(float t) const;
};

// A plane through a point: point, unit normal and d = -(normal . point).
struct Plane {
    Vec3 point;
    Vec3 normal;
    float d = 0.0f;

    // MA 0x001f6f40 Plane::Set: the normal normalized, then d =
    // -((nz pz + ny py) + nx px).
    void set(const Vec3& p, const Vec3& n);
};

// MA 0x001f9bb0 Math::PointSegmentDistSq: the squared distance from p to
// the segment [a, b]; *t (when given) receives the parameter of the closest
// point (0 at a, 1 at b), rounded to float.
X87 pointSegmentDistSq(const Vec3& p, const Vec3& a, const Vec3& b, float* t = nullptr);
// MA 0x001f9cc0 Math::PointSegmentDist: SqrtClamped of the squared distance
// rounded to float.
X87 pointSegmentDist(const Vec3& p, const Vec3& a, const Vec3& b, float* t = nullptr);

} // namespace ma
