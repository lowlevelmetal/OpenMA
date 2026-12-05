#include "model/Transform.h"

#include "model/X87.h"

#include <cmath>

namespace ma::model {

using x87::st;
using x87::x;

// MA 0x77de0 Granny::granny_local_pose::fn_77de0. The squares and the
// products y*x and z*w stay on the x87 stack; z*x, z*y, w*x and y*w are
// stored as floats first, so they are rounded before they are combined.
// Every element is doubled with FADD ST0,ST0 (exact).
Mat3 quaternionToMatrix3x3(const Quat& q) {
    const double xx = x(q[0]) * x(q[0]);
    const double yy = x(q[1]) * x(q[1]);
    const double zz = x(q[2]) * x(q[2]);
    const double yx = x(q[1]) * x(q[0]);
    const float zx = st(x(q[2]) * x(q[0]));
    const float zy = st(x(q[2]) * x(q[1]));
    const float wx = st(x(q[3]) * x(q[0]));
    const float yw = st(x(q[1]) * x(q[3]));
    const double zw = x(q[2]) * x(q[3]);
    Mat3 m;
    double s = zz + yy;
    m[0] = st(1.0 - (s + s));
    s = yx - zw;
    m[1] = st(s + s);
    s = x(yw) + x(zx);
    m[2] = st(s + s);
    s = zw + yx;
    m[3] = st(s + s);
    s = zz + xx;
    m[4] = st(1.0 - (s + s));
    s = x(zy) - x(wx);
    m[5] = st(s + s);
    s = x(zx) - x(yw);
    m[6] = st(s + s);
    s = x(wx) + x(zy);
    m[7] = st(s + s);
    s = yy + xx;
    m[8] = st(1.0 - (s + s));
    return m;
}

namespace {

// MA 0x77eb0 Granny::granny_local_pose::fn_77eb0: the quaternion from the
// largest diagonal element `i` (the trace is not positive). The square root
// and its reciprocal stay on the stack.
Quat quaternionFromDiagonal(const Mat3& m, unsigned i) {
    const unsigned j = (i + 1) % 3;
    const unsigned k = (i + 2) % 3;
    auto at = [&m](unsigned r, unsigned c) { return x(m[r * 3 + c]); };
    const double s = std::sqrt((at(i, i) - (at(k, k) + at(j, j))) + 1.0);
    Quat q{};
    q[i] = st(0.5 * s);
    const double r = 0.5 / s;
    q[j] = st((at(j, i) + at(i, j)) * r);
    q[k] = st((at(k, i) + at(i, k)) * r);
    q[3] = st((at(k, j) - at(j, k)) * r);
    return q;
}

} // namespace

// MA 0x77f60 Granny::granny_local_pose::fn_77f60. The trace is summed
// m22 + m00 + m11; a NaN trace takes the diagonal path.
Quat matrix3x3ToQuaternion(const Mat3& m) {
    const double trace = (x(m[8]) + x(m[0])) + x(m[4]);
    if (trace > 0.0) {
        const double s = std::sqrt(trace + 1.0);
        Quat q;
        q[3] = st(0.5 * s);
        const double r = 0.5 / s;
        q[0] = st((x(m[7]) - x(m[5])) * r);
        q[1] = st((x(m[2]) - x(m[6])) * r);
        q[2] = st((x(m[3]) - x(m[1])) * r);
        return q;
    }
    unsigned i = 0;
    if (m[4] > m[0])
        i = 1;
    if (m[8] > m[i * 4])
        i = 2;
    return quaternionFromDiagonal(m, i);
}

// MA 0x77c00 Granny::granny_local_pose::fn_77c00. Each element sums three
// products; which pair is added first differs per element and is kept.
Mat3 multiply3x3(const Mat3& a, const Mat3& b) {
    auto t = [&](int r, int c, int k) { return x(a[r * 3 + k]) * x(b[k * 3 + c]); };
    Mat3 o;
    o[0] = st((t(0, 0, 0) + t(0, 0, 2)) + t(0, 0, 1));
    o[1] = st((t(0, 1, 0) + t(0, 1, 1)) + t(0, 1, 2));
    o[2] = st((t(0, 2, 2) + t(0, 2, 1)) + t(0, 2, 0));
    o[3] = st((t(1, 0, 2) + t(1, 0, 1)) + t(1, 0, 0));
    o[4] = st((t(1, 1, 1) + t(1, 1, 2)) + t(1, 1, 0));
    o[5] = st((t(1, 2, 2) + t(1, 2, 0)) + t(1, 2, 1));
    o[6] = st((t(2, 0, 2) + t(2, 0, 1)) + t(2, 0, 0));
    o[7] = st((t(2, 1, 1) + t(2, 1, 0)) + t(2, 1, 2));
    o[8] = st((t(2, 2, 2) + t(2, 2, 0)) + t(2, 2, 1));
    return o;
}

// MA 0x77af0 Granny::granny_local_pose::fn_77af0: the cofactors over the
// determinant, all on the x87 stack. A NaN determinant is not 0 and goes on.
bool invert3x3(Mat3& out, const Mat3& m) {
    auto v = [&m](int i) { return x(m[i]); };
    const double c0 = v(4) * v(8) - v(7) * v(5);
    const double det = (c0 * v(0) - (v(8) * v(3) - v(6) * v(5)) * v(1)) + (v(7) * v(3) - v(6) * v(4)) * v(2);
    if (det == 0.0)
        return false;
    const double inv = 1.0 / det;
    out[0] = st(c0 * inv);
    out[3] = st(-((v(8) * v(3) - v(6) * v(5)) * inv));
    out[6] = st((v(7) * v(3) - v(6) * v(4)) * inv);
    out[1] = st(-((v(1) * v(8) - v(7) * v(2)) * inv));
    out[4] = st((v(8) * v(0) - v(6) * v(2)) * inv);
    out[7] = st(-((v(7) * v(0) - v(6) * v(1)) * inv));
    out[2] = st((v(1) * v(5) - v(4) * v(2)) * inv);
    out[5] = st(-((v(5) * v(0) - v(2) * v(3)) * inv));
    out[8] = st((v(4) * v(0) - v(1) * v(3)) * inv);
    return true;
}

// MA 0x734a0 Granny::granny_model_control_binding::fn_734a0.
void scaleMatrix3x3(Mat3& m, float s) {
    for (float& e : m)
        e = st(x(s) * x(e));
}

// MA 0x766c0 Granny::granny_data_type_conversion::fn_766c0: the reciprocal
// of sqrt(((x^2 + y^2) + z^2) + w^2) stays on the stack.
void normalizeQuaternion(std::span<float, 4> q) {
    const double len =
        std::sqrt(((x(q[0]) * x(q[0]) + x(q[1]) * x(q[1])) + x(q[2]) * x(q[2])) + x(q[3]) * x(q[3]));
    const double inv = 1.0 / len;
    for (float& e : q)
        e = st(inv * x(e));
}

// MA 0x780c0 Granny::granny_local_pose::fn_780c0. The dot product with the
// previous (stored) quaternion is summed w first: ((w w' + z z') + y y') + x x';
// a NaN dot product does not flip.
void ensureQuaternionContinuity(int count, std::span<float> quaternions) {
    float px = 0.0f, py = 0.0f, pz = 0.0f, pw = 0.0f;
    for (int i = 0; i < count && static_cast<std::size_t>(i) * 4 + 4 <= quaternions.size(); ++i) {
        float* q = quaternions.data() + static_cast<std::size_t>(i) * 4;
        float qx = q[0], qy = q[1], qz = q[2], qw = q[3];
        if (((x(qw) * x(pw) + x(qz) * x(pz)) + x(qy) * x(py)) + x(qx) * x(px) < 0.0) {
            qx = -qx;
            qy = -qy;
            qz = -qz;
            qw = -qw;
        }
        q[0] = qx;
        q[1] = qy;
        q[2] = qz;
        q[3] = qw;
        px = qx;
        py = qy;
        pz = qz;
        pw = qw;
    }
}

// MA 0x78190 Granny::granny_local_pose::fn_78190: each row's three products
// are summed z first; the translation is added after all three components
// are stored.
void transformVectorAffine(const Vec3& affine, const Mat3& linear, std::span<float, 3> v) {
    const double vx = v[0], vy = v[1], vz = v[2];
    for (std::size_t r = 0; r < 3; ++r)
        v[r] = st((vz * x(linear[r * 3 + 2]) + vy * x(linear[r * 3 + 1])) + vx * x(linear[r * 3 + 0]));
    for (std::size_t i = 0; i < 3; ++i)
        v[i] = st(x(affine[i]) + x(v[i]));
}

// MA 0x78200 Granny::granny_local_pose::fn_78200. The length is stored as a
// float (in the argument's stack slot) before it is used, both for the
// normalisation and to scale the result back.
void transformQuaternion(const Mat3& linear, const Mat3& inverseLinear, std::span<float, 4> q) {
    const float len =
        st(std::sqrt(((x(q[0]) * x(q[0]) + x(q[1]) * x(q[1])) + x(q[2]) * x(q[2])) + x(q[3]) * x(q[3])));
    const double inv = 1.0 / x(len);
    for (float& e : q)
        e = st(inv * x(e));
    const Mat3 rotation = quaternionToMatrix3x3({q[0], q[1], q[2], q[3]});
    const Mat3 converted = multiply3x3(multiply3x3(linear, rotation), inverseLinear);
    const Quat r = matrix3x3ToQuaternion(converted);
    for (std::size_t i = 0; i < 4; ++i)
        q[i] = st(x(len) * x(r[i]));
}

// MA 0x782d0 Granny::granny_local_pose::fn_782d0.
void transformScaleShear(const Mat3& linear, const Mat3& inverseLinear, std::span<float, 9> m) {
    Mat3 in;
    for (std::size_t i = 0; i < 9; ++i)
        in[i] = m[i];
    const Mat3 out = multiply3x3(multiply3x3(linear, in), inverseLinear);
    for (std::size_t i = 0; i < 9; ++i)
        m[i] = out[i];
}

// MA 0x78300 Granny::granny_local_pose::fn_78300.
void transformLocal(const Vec3& affine, const Mat3& linear, const Mat3& inverseLinear,
                    std::span<float, 3> position, std::span<float, 4> orientation,
                    std::span<float, 9> scaleShear) {
    transformVectorAffine(affine, linear, position);
    transformQuaternion(linear, inverseLinear, orientation);
    transformScaleShear(linear, inverseLinear, scaleShear);
}

// MA 0x78340 Granny::granny_local_pose::fn_78340: the upper 3x3 is read
// transposed, converted with an identity orientation (whose result is
// discarded) and written back transposed.
void transformInverseWorld(const Vec3& affine, const Mat3& linear, const Mat3& inverseLinear,
                           std::span<float, 16> m) {
    std::array<float, 9> s = {m[0], m[4], m[8], m[1], m[5], m[9], m[2], m[6], m[10]};
    std::array<float, 4> identity = {0.0f, 0.0f, 0.0f, 1.0f};
    transformLocal(affine, linear, inverseLinear, m.subspan<12, 3>(), identity, s);
    m[0] = s[0];
    m[4] = s[1];
    m[8] = s[2];
    m[1] = s[3];
    m[5] = s[4];
    m[9] = s[5];
    m[2] = s[6];
    m[6] = s[7];
    m[10] = s[8];
}

} // namespace ma::model
