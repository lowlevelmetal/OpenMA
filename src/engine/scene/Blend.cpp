// Adapted from OpenMM2 (GPL-3.0-or-later, same author): blendTransform and isJump.
#include "engine/scene/Blend.h"

#include "core/Libm.h"

#include <cmath>

namespace ma::engine {

namespace {

struct Quatd {
    double x = 0, y = 0, z = 0, w = 1;
};

double rowLength(const Mat44& m, int i) {
    const double x = m.m[i][0], y = m.m[i][1], z = m.m[i][2];
    return std::sqrt(x * x + y * y + z * z);
}

double determinant3(const Mat44& m) {
    const auto& a = m.m;
    return static_cast<double>(a[0][0]) *
               (static_cast<double>(a[1][1]) * a[2][2] - static_cast<double>(a[1][2]) * a[2][1]) -
           static_cast<double>(a[0][1]) *
               (static_cast<double>(a[1][0]) * a[2][2] - static_cast<double>(a[1][2]) * a[2][0]) +
           static_cast<double>(a[0][2]) *
               (static_cast<double>(a[1][0]) * a[2][1] - static_cast<double>(a[1][1]) * a[2][0]);
}

// The rotation of an orthonormal basis (rows), row-vector convention.
Quatd quatFromRows(const double r[3][3]) {
    Quatd q;
    const double trace = r[0][0] + r[1][1] + r[2][2];
    if (trace > 0.0) {
        const double s = std::sqrt(trace + 1.0) * 2.0;
        q.w = 0.25 * s;
        q.x = (r[1][2] - r[2][1]) / s;
        q.y = (r[2][0] - r[0][2]) / s;
        q.z = (r[0][1] - r[1][0]) / s;
    } else if (r[0][0] > r[1][1] && r[0][0] > r[2][2]) {
        const double s = std::sqrt(1.0 + r[0][0] - r[1][1] - r[2][2]) * 2.0;
        q.w = (r[1][2] - r[2][1]) / s;
        q.x = 0.25 * s;
        q.y = (r[1][0] + r[0][1]) / s;
        q.z = (r[2][0] + r[0][2]) / s;
    } else if (r[1][1] > r[2][2]) {
        const double s = std::sqrt(1.0 + r[1][1] - r[0][0] - r[2][2]) * 2.0;
        q.w = (r[2][0] - r[0][2]) / s;
        q.x = (r[1][0] + r[0][1]) / s;
        q.y = 0.25 * s;
        q.z = (r[2][1] + r[1][2]) / s;
    } else {
        const double s = std::sqrt(1.0 + r[2][2] - r[0][0] - r[1][1]) * 2.0;
        q.w = (r[0][1] - r[1][0]) / s;
        q.x = (r[2][0] + r[0][2]) / s;
        q.y = (r[2][1] + r[1][2]) / s;
        q.z = 0.25 * s;
    }
    return q;
}

void rowsFromQuat(const Quatd& q, double r[3][3]) {
    const double xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z;
    const double xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
    const double wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
    r[0][0] = 1.0 - 2.0 * (yy + zz);
    r[0][1] = 2.0 * (xy + wz);
    r[0][2] = 2.0 * (xz - wy);
    r[1][0] = 2.0 * (xy - wz);
    r[1][1] = 1.0 - 2.0 * (xx + zz);
    r[1][2] = 2.0 * (yz + wx);
    r[2][0] = 2.0 * (xz + wy);
    r[2][1] = 2.0 * (yz - wx);
    r[2][2] = 1.0 - 2.0 * (xx + yy);
}

Quatd slerp(Quatd a, Quatd b, double t) {
    double cosine = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    if (cosine < 0.0) { // the short way
        b = {-b.x, -b.y, -b.z, -b.w};
        cosine = -cosine;
    }
    double ka = 1.0 - t, kb = t;
    if (cosine < 0.9995) {
        const double angle = libm::acos(cosine);
        const double s = libm::sin(angle);
        ka = libm::sin((1.0 - t) * angle) / s;
        kb = libm::sin(t * angle) / s;
    }
    Quatd q{ka * a.x + kb * b.x, ka * a.y + kb * b.y, ka * a.z + kb * b.z, ka * a.w + kb * b.w};
    const double len = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (len > 0.0) {
        q.x /= len;
        q.y /= len;
        q.z /= len;
        q.w /= len;
    }
    return q;
}

} // namespace

Mat44 blendTransform(const Mat44& from, const Mat44& to, float t) {
    if (!(t > 0.0f))
        return from;
    if (t >= 1.0f)
        return to;
    const double s = t;
    double sa[3], sb[3];
    for (int i = 0; i < 3; ++i) {
        sa[i] = rowLength(from, i);
        sb[i] = rowLength(to, i);
    }
    Mat44 r = s < 0.5 ? from : to;
    for (int j = 0; j < 4; ++j)
        r.m[3][j] = static_cast<float>(from.m[3][j] + (static_cast<double>(to.m[3][j]) - from.m[3][j]) * s);
    const bool degenerate =
        !(sa[0] > 0.0 && sa[1] > 0.0 && sa[2] > 0.0 && sb[0] > 0.0 && sb[1] > 0.0 && sb[2] > 0.0) ||
        !(determinant3(from) > 0.0 && determinant3(to) > 0.0);
    if (degenerate)
        return r;
    double ra[3][3], rb[3][3], rr[3][3];
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            ra[i][j] = from.m[i][j] / sa[i];
            rb[i][j] = to.m[i][j] / sb[i];
        }
    rowsFromQuat(slerp(quatFromRows(ra), quatFromRows(rb), s), rr);
    for (int i = 0; i < 3; ++i) {
        const double scale = sa[i] + (sb[i] - sa[i]) * s;
        for (int j = 0; j < 3; ++j)
            r.m[i][j] = static_cast<float>(rr[i][j] * scale);
        r.m[i][3] = to.m[i][3];
    }
    return r;
}

bool isJump(const Mat44& from, const Mat44& to, const JumpLimits& limits) {
    const double dx = static_cast<double>(to.m[3][0]) - from.m[3][0];
    const double dy = static_cast<double>(to.m[3][1]) - from.m[3][1];
    const double dz = static_cast<double>(to.m[3][2]) - from.m[3][2];
    const double limit = limits.distance;
    if (!(dx * dx + dy * dy + dz * dz <= limit * limit))
        return true;
    // The turn from one to the other: cos = (trace(Ra Rb^T) - 1) / 2.
    double trace = 0.0;
    for (int i = 0; i < 3; ++i) {
        const double la = rowLength(from, i), lb = rowLength(to, i);
        if (!(la > 0.0 && lb > 0.0))
            return true;
        const double dot = static_cast<double>(from.m[i][0]) * to.m[i][0] +
                           static_cast<double>(from.m[i][1]) * to.m[i][1] +
                           static_cast<double>(from.m[i][2]) * to.m[i][2];
        trace += dot / (la * lb);
    }
    return !((trace - 1.0) * 0.5 >= libm::cos(static_cast<double>(limits.angle)));
}

} // namespace ma::engine
