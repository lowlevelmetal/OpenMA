#include "core/Geometry.h"

#include "core/Scalar.h"

namespace ma {

namespace {

// The product of two floats as the x87 forms it: exact at 53 bits.
constexpr X87 mul(float a, float b) {
    return static_cast<X87>(a) * b;
}

// Math::Abs of a float that the original stores as a float again (exact).
float absf(float x) {
    return static_cast<float>(math::abs(x));
}

} // namespace

// MA 0x001f74e0 OBB::Set
void Obb::set(const Vec3& c, const Vec3& a0, const Vec3& a1, const Vec3& a2, float e0, float e1, float e2) {
    center = c;
    extent = {e0, e1, e2};
    axis[0] = a0;
    axis[1] = a1;
    axis[2] = a2;
}

// MA 0x001f7560 OBB::SetFromAxes
void Obb::setFromAxes(const Vec3& c, const Vec3& a0, const Vec3& a1, const Vec3& a2) {
    center = c;
    axis[0] = a0;
    axis[1] = a1;
    axis[2] = a2;
    extent.x = static_cast<float>(axis[0].normalize());
    extent.y = static_cast<float>(axis[1].normalize());
    extent.z = static_cast<float>(axis[2].normalize());
}

// MA 0x001f8600 OBB::SetAxisAligned
void Obb::setAxisAligned(const Vec3& c, float e0, float e1, float e2) {
    center = c;
    extent = {e0, e1, e2};
    axis[0] = {1.0f, 0.0f, 0.0f};
    axis[1] = {0.0f, 1.0f, 0.0f};
    axis[2] = {0.0f, 0.0f, 1.0f};
}

// MA 0x001f75f0 OBB::Transform
void Obb::transform(const Obb& src, const Mat44& m, Obb& dst) {
    dst.center = m.transformPoint(src.center);
    // Matrix4::TransformVector writes each component as it goes, so with
    // dst == src a later component reads the new earlier ones, as in the
    // original.
    m.transformVector(src.axis[0], dst.axis[0]);
    m.transformVector(src.axis[1], dst.axis[1]);
    m.transformVector(src.axis[2], dst.axis[2]);
    // The first two lengths are spilled as floats; the third stays on the
    // x87 stack.
    const float len0 = static_cast<float>(dst.axis[0].normalizeUnclamped());
    const float len1 = static_cast<float>(dst.axis[1].normalizeUnclamped());
    const X87 len2 = dst.axis[2].normalizeUnclamped();
    dst.extent.x = static_cast<float>(static_cast<X87>(len0) * src.extent.x);
    dst.extent.y = static_cast<float>(static_cast<X87>(len1) * src.extent.y);
    dst.extent.z = static_cast<float>(len2 * src.extent.z);
}

// MA 0x001f71e0 (the boxes' slot 0, unnamed): assembly read. Every scaled
// axis component is spilled as a float but the z components of B and C,
// which stay on the x87 stack; of the partial sums A +- B, the x and y of
// the first two stay unrounded and their z is spilled, the last two the
// other way round. The centre is added to each stored corner.
void Obb::corners(Vec3 (&out)[8]) const {
    const auto f = [](X87 v) { return static_cast<float>(v); };
    const float ax = f(static_cast<X87>(extent.x) * axis[0].x);
    const float ay = f(static_cast<X87>(extent.x) * axis[0].y);
    const float az = f(static_cast<X87>(extent.x) * axis[0].z);
    const float bx = f(static_cast<X87>(extent.y) * axis[1].x);
    const float by = f(static_cast<X87>(extent.y) * axis[1].y);
    const X87 bz = static_cast<X87>(extent.y) * axis[1].z;
    const float cx = f(static_cast<X87>(extent.z) * axis[2].x);
    const float cy = f(static_cast<X87>(extent.z) * axis[2].y);
    const X87 cz = static_cast<X87>(extent.z) * axis[2].z;

    // A + B: x and y unrounded, z spilled.
    const X87 px = static_cast<X87>(bx) + ax;
    const X87 py = static_cast<X87>(by) + ay;
    const float pz = f(bz + az);
    out[0] = {f(px - cx), f(py - cy), f(pz - cz)};
    out[1] = {f(px + cx), f(py + cy), f(pz + cz)};
    // A - B: x and y unrounded, z spilled.
    const X87 qx = static_cast<X87>(ax) - bx;
    const X87 qy = static_cast<X87>(ay) - by;
    const float qz = f(static_cast<X87>(az) - bz);
    out[2] = {f(qx + cx), f(qy + cy), f(qz + cz)};
    out[3] = {f(qx - cx), f(qy - cy), f(qz - cz)};
    // -A + B: x and y spilled, z unrounded.
    const float rx = f(static_cast<X87>(-ax) + bx);
    const float ry = f(static_cast<X87>(-ay) + by);
    const X87 rz = static_cast<X87>(-az) + bz;
    out[4] = {f(static_cast<X87>(rx) - cx), f(static_cast<X87>(ry) - cy), f(rz - cz)};
    out[5] = {f(static_cast<X87>(rx) + cx), f(static_cast<X87>(ry) + cy), f(rz + cz)};
    // -A - B: x and y spilled, z unrounded.
    const float sx = f(static_cast<X87>(-ax) - bx);
    const float sy = f(static_cast<X87>(-ay) - by);
    const X87 sz = static_cast<X87>(-az) - bz;
    out[6] = {f(static_cast<X87>(sx) + cx), f(static_cast<X87>(sy) + cy), f(sz + cz)};
    out[7] = {f(static_cast<X87>(sx) - cx), f(static_cast<X87>(sy) - cy), f(sz - cz)};
    for (Vec3& c : out)
        c = {f(static_cast<X87>(c.x) + center.x), f(static_cast<X87>(center.y) + c.y),
             f(static_cast<X87>(center.z) + c.z)};
}

// MA 0x001f76c0 OBB::Intersects
bool Obb::intersects(const Obb& b) const {
    const Obb& a = *this;
    const Vec3* A = a.axis;
    const Vec3* B = b.axis;
    const Vec3& ea = a.extent;
    const Vec3& eb = b.extent;

    // The centre offset, stored as floats.
    const float dx = b.center.x - a.center.x;
    const float dy = b.center.y - a.center.y;
    const float dz = b.center.z - a.center.z;

    // r[i][j] = A[i] . B[j] and t[i] = d . A[i], each summed in its own order
    // and stored as a float.
    const float r00 = static_cast<float>((mul(B[0].z, A[0].z) + mul(A[0].y, B[0].y)) + mul(B[0].x, A[0].x));
    const float r01 = static_cast<float>((mul(B[1].y, A[0].y) + mul(B[1].z, A[0].z)) + mul(B[1].x, A[0].x));
    const float r02 = static_cast<float>((mul(B[2].y, A[0].y) + mul(B[2].z, A[0].z)) + mul(B[2].x, A[0].x));
    const float t0 = static_cast<float>((mul(dy, A[0].y) + mul(dx, A[0].x)) + mul(dz, A[0].z));
    const float q00 = absf(r00), q01 = absf(r01), q02 = absf(r02);
    // Axis A0.
    if (math::abs(t0) > ((mul(q00, eb.x) + mul(q02, eb.z)) + mul(q01, eb.y)) + ea.x)
        return false;

    const float r10 = static_cast<float>((mul(A[1].z, B[0].z) + mul(A[1].y, B[0].y)) + mul(A[1].x, B[0].x));
    const float r11 = static_cast<float>((mul(B[1].z, A[1].z) + mul(B[1].y, A[1].y)) + mul(B[1].x, A[1].x));
    const float r12 = static_cast<float>((mul(B[2].z, A[1].z) + mul(B[2].y, A[1].y)) + mul(A[1].x, B[2].x));
    const float t1 = static_cast<float>((mul(dz, A[1].z) + mul(dy, A[1].y)) + mul(dx, A[1].x));
    const float q10 = absf(r10), q11 = absf(r11), q12 = absf(r12);
    // Axis A1.
    if (math::abs(t1) > ((mul(q10, eb.x) + mul(q12, eb.z)) + mul(q11, eb.y)) + ea.y)
        return false;

    const float r20 = static_cast<float>((mul(A[2].z, B[0].z) + mul(A[2].y, B[0].y)) + mul(B[0].x, A[2].x));
    const float r21 = static_cast<float>((mul(B[1].z, A[2].z) + mul(B[1].y, A[2].y)) + mul(B[1].x, A[2].x));
    const float r22 = static_cast<float>((mul(B[2].z, A[2].z) + mul(B[2].y, A[2].y)) + mul(B[2].x, A[2].x));
    const float t2 = static_cast<float>((mul(dz, A[2].z) + mul(dy, A[2].y)) + mul(dx, A[2].x));
    const float q20 = absf(r20), q21 = absf(r21), q22 = absf(r22);
    // Axis A2.
    if (math::abs(t2) > ((mul(q20, eb.x) + mul(q22, eb.z)) + mul(q21, eb.y)) + ea.z)
        return false;

    // Axes B0, B1, B2: the offset projected on B[j], stored as a float.
    const auto onB = [&](const Vec3& axisB) {
        return static_cast<float>((mul(dz, axisB.z) + mul(dy, axisB.y)) + mul(dx, axisB.x));
    };
    if (math::abs(onB(B[0])) > ((mul(q10, ea.y) + mul(q00, ea.x)) + mul(q20, ea.z)) + eb.x)
        return false;
    if (math::abs(onB(B[1])) > ((mul(q11, ea.y) + mul(q01, ea.x)) + mul(q21, ea.z)) + eb.y)
        return false;
    if (math::abs(onB(B[2])) > ((mul(q12, ea.y) + mul(q02, ea.x)) + mul(q22, ea.z)) + eb.z)
        return false;

    // The nine edge axes A[i] x B[j]: |p*q - r*s| (rounded to float) against
    // two sums of two products added together.
    const auto edge = [](float p, float q, float r, float s) {
        return math::abs(static_cast<float>(mul(p, q) - mul(r, s)));
    };
    if (edge(t2, r10, r20, t1) > (mul(q20, ea.y) + mul(q10, ea.z)) + (mul(q02, eb.y) + mul(q01, eb.z)))
        return false;
    if (edge(t2, r11, r21, t1) > (mul(q21, ea.y) + mul(q11, ea.z)) + (mul(q02, eb.x) + mul(q00, eb.z)))
        return false;
    if (edge(t2, r12, r22, t1) > (mul(q01, eb.x) + mul(q00, eb.y)) + (mul(q22, ea.y) + mul(q12, ea.z)))
        return false;
    if (edge(r20, t0, t2, r00) > (mul(q20, ea.x) + mul(q00, ea.z)) + (mul(q12, eb.y) + mul(q11, eb.z)))
        return false;
    if (edge(r21, t0, t2, r01) > (mul(q21, ea.x) + mul(q01, ea.z)) + (mul(q12, eb.x) + mul(q10, eb.z)))
        return false;
    if (edge(r22, t0, t2, r02) > (mul(q22, ea.x) + mul(q02, ea.z)) + (mul(q11, eb.x) + mul(q10, eb.y)))
        return false;
    if (edge(t1, r00, r10, t0) > (mul(q22, eb.y) + mul(q21, eb.z)) + (mul(q00, ea.y) + mul(q10, ea.x)))
        return false;
    if (edge(t1, r01, r11, t0) > (mul(q22, eb.x) + mul(q20, eb.z)) + (mul(q01, ea.y) + mul(q11, ea.x)))
        return false;
    if (edge(t1, r02, r12, t0) > (mul(q21, eb.x) + mul(q20, eb.y)) + (mul(q02, ea.y) + mul(q12, ea.x)))
        return false;
    return true;
}

// MA 0x001f7d20 Ray::Set
void Ray::set(const Vec3& o, const Vec3& d) {
    origin = o;
    dir.setNormalized(d);
}

// MA 0x001f7d50 Ray::PointAt
Vec3 Ray::pointAt(float t) const {
    const X87 px = mul(t, dir.x);
    const X87 py = mul(t, dir.y);
    const float pz = static_cast<float>(mul(t, dir.z));
    return {static_cast<float>(px + origin.x), static_cast<float>(py + origin.y),
            static_cast<float>(static_cast<X87>(pz) + origin.z)};
}

// MA 0x001f6f40 Plane::Set
void Plane::set(const Vec3& p, const Vec3& n) {
    point = p;
    normal = n;
    normal.normalize();
    d = static_cast<float>(-((mul(normal.z, p.z) + mul(normal.y, p.y)) + mul(normal.x, p.x)));
}

// MA 0x001f9bb0 Math::PointSegmentDistSq
X87 pointSegmentDistSq(const Vec3& p, const Vec3& a, const Vec3& b, float* tOut) {
    // w = p - a stays on the x87 stack; the segment's direction is stored.
    X87 wx = static_cast<X87>(p.x) - a.x;
    X87 wy = static_cast<X87>(p.y) - a.y;
    X87 wz = static_cast<X87>(p.z) - a.z;
    const float sx = b.x - a.x;
    const float sy = b.y - a.y;
    const float sz = b.z - a.z;
    const X87 proj = (sx * wx + sz * wz) + sy * wy;
    const float projF = static_cast<float>(proj);
    X87 t = 0.0;
    if (proj > 0.0 || proj != proj) { // the zero branch needs an ordered proj <= 0
        const X87 lenSq = (mul(sz, sz) + mul(sy, sy)) + mul(sx, sx);
        // The original branches to b only on an ordered projF >= lenSq: an
        // unordered compare (a NaN projection or length) takes this path and
        // gives t = NaN.
        if (!(projF >= lenSq)) {
            t = projF / lenSq;
            const X87 ox = sx * t; // kept on the stack
            const float oy = static_cast<float>(sy * t);
            const float oz = static_cast<float>(sz * t);
            wx = wx - ox;
            wy = wy - oy;
            wz = wz - oz;
        } else {
            // At or past b: the closest point is b.
            t = 1.0;
            wx = wx - sx;
            wy = wy - sy;
            wz = wz - sz;
        }
    }
    if (tOut)
        *tOut = static_cast<float>(t);
    return (wx * wx + wz * wz) + wy * wy;
}

// MA 0x001f9cc0 Math::PointSegmentDist
X87 pointSegmentDist(const Vec3& p, const Vec3& a, const Vec3& b, float* tOut) {
    return math::sqrtClamped(static_cast<float>(pointSegmentDistSq(p, a, b, tOut)));
}

} // namespace ma
