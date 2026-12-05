#include "model/Curve.h"

#include "model/Transform.h"
#include "model/X87.h"

#include <algorithm>
#include <array>

namespace ma::model {

using x87::st;
using x87::x;

namespace {

constexpr int kMaxDegree = 3;
constexpr int kMaxDimension = 9;

// Index guard. The runtime reads these arrays unchecked; every index it can
// form on curves of at least degree + 1 knots (all retail curves) is in
// range, so the clamp only changes what a short curve (a degree-3 curve of
// two knots, say) would read from outside its arrays.
std::size_t clampIndex(int i, std::size_t size) {
    return static_cast<std::size_t>(std::clamp(i, 0, static_cast<int>(size) - 1));
}

// MA 0x74500 Granny::granny_bspline::fn_74500: sets *ti to the knot at
// knotIndex and *pi to its control, either in the curve itself, when the
// whole window [knotIndex - degree, knotIndex + degree) lies inside it, or
// in the buffers, which then hold that window built from the previous loop,
// the curve and the next loop, or with the end knots and controls repeated.
// Returns whether the buffers are used. (The runtime's buffers are the
// globals 0x368860 and 0x368878.)
bool buildWindow(int dimension, const Curve* prev, const Curve& curve, const Curve* next, int knotIndex,
                 float* knotBuf, float* controlBuf, const float** ti, const float** pi) {
    const int degree = curve.degree;
    const auto dim = static_cast<std::size_t>(dimension);
    int knotCount = static_cast<int>(curve.knots.size());
    // When the next loop follows, its first knot replaces this curve's last.
    if (knotCount != 0 && next)
        --knotCount;
    const int window = degree * 2;
    const int start = knotIndex - degree;
    if (start >= 0 && start + window <= knotCount) {
        *ti = curve.knots.data() + clampIndex(knotIndex, curve.knots.size());
        *pi = curve.controls.data() + clampIndex(knotIndex, curve.knots.size()) * dim;
        return false;
    }
    *ti = knotBuf + degree;
    *pi = controlBuf + static_cast<std::size_t>(degree) * dim;

    float* knotOut = knotBuf;
    float* controlOut = controlBuf;
    const auto push = [&](float knot, const Curve& from, int index) {
        *knotOut++ = knot;
        std::copy_n(from.controls.data() + clampIndex(index, from.knots.size()) * dim, dim, controlOut);
        controlOut += dim;
    };

    int filled = 0;
    if (!prev) {
        // Before the start: repeat the first knot and control.
        while (start + filled < 0 && filled < window) {
            push(curve.knots[0], curve, 0);
            ++filled;
        }
    } else if (start < 0) {
        // Before the start: the previous loop's knots, shifted back by its
        // length (its last knot).
        const int prevLast = static_cast<int>(prev->knots.size()) - 1;
        const float prevLength = prev->knots[clampIndex(prevLast, prev->knots.size())];
        int source = start + prevLast;
        do {
            if (filled >= window)
                break;
            push(st(-x(prevLength) + x(prev->knots[clampIndex(source, prev->knots.size())])), *prev, source);
            ++source;
            ++filled;
        } while (start + filled < 0);
    }
    // The curve's own knots.
    for (int j = start + filled; j < knotCount && filled < window; ++j) {
        push(curve.knots[clampIndex(j, curve.knots.size())], curve, j);
        ++filled;
    }
    if (!next) {
        // Past the end: repeat the last knot and control.
        if (knotCount <= start + filled) {
            const float last = curve.knots[clampIndex(knotCount - 1, curve.knots.size())];
            while (filled < window) {
                push(last, curve, knotCount - 1);
                ++filled;
            }
        }
    } else {
        // Past the end: the next loop's knots, shifted on by this curve's
        // length (the knot the next loop's first replaces).
        const float length = curve.knots[clampIndex(knotCount, curve.knots.size())];
        if (knotCount <= start + filled) {
            for (int source = 0; filled < window; ++source) {
                push(st(x(length) + x(next->knots[clampIndex(source, next->knots.size())])), *next, source);
                ++filled;
            }
        }
    }
    return true;
}

// The quaternion evaluators renormalise their result with one Newton step,
// q * (3 - |q|^2) / 2. The last component's unrounded value enters the sum,
// as it is still on the x87 stack (MA 0x73d80, read from the assembly).
void renormalize(float* q, double wUnrounded) {
    const double sum =
        ((x(q[0]) * x(q[0]) + x(q[1]) * x(q[1])) + x(q[2]) * x(q[2])) + wUnrounded * wUnrounded;
    const double s = (3.0 - sum) * 0.5;
    for (int i = 0; i < 4; ++i)
        q[i] = st(s * x(q[i]));
}

// The degree-2 weights of MA 0x73cd0 / 0x73d80 / 0x73ea0 (read from the
// assembly):
// with the knots k0 = ti[-2] .. k3 = ti[1],
//   l = (t - k1) stored, a = l / (k2 - k1) stored,
//   b = (t - k0) / (k2 - k0), c = (a + b) - b a stored,
//   d = (l / (k3 - k1)) a, and the weights 1 - c, c - d and d.
struct Quadratic {
    double w0, w1, w2;
};

Quadratic quadraticWeights(const float* ti, float t) {
    const double k0 = x(ti[-2]);
    const double k1 = x(ti[-1]);
    const double k2 = x(ti[0]);
    const double k3 = x(ti[1]);
    const float l = st(x(t) - k1);
    const float a = st(x(l) / (k2 - k1));
    const double b = (x(t) - k0) / (k2 - k0);
    const float c = st((x(a) + b) - b * x(a));
    const double d = (x(l) / (k3 - k1)) * x(a);
    return {1.0 - x(c), x(c) - d, d};
}

// MA 0x738b0 Granny::granny_basis_conversion::fn_738b0 (read from the
// assembly): the cubic weights, with the knots k0 = ti[-3] .. k5 = ti[2]. The
// runtime stores most intermediate ratios to float stack slots (some of
// them its own argument slots); the weights go out through pointers, so
// they are floats too.
std::array<float, 4> cubicWeights(const float* ti, float t) {
    const double k0 = x(ti[-3]), k1 = x(ti[-2]), k2 = x(ti[-1]), k3 = x(ti[0]), k4 = x(ti[1]), k5 = x(ti[2]);
    const double tt = x(t);
    const double a = tt - k2;
    const double b = tt - k1;
    const float f2 = st(a / (k3 - k2));
    const float f4 = st(b / (k3 - k1));
    const float f3 = st(a / (k4 - k2));
    const float f7 = st((tt - k0) / (k3 - k0));
    const double f5 = b / (k4 - k1);
    const float f1 = st(a / (k5 - k2));
    const double f6 = (1.0 - x(f4)) * (1.0 - x(f2));
    const double g = (1.0 - x(f2)) * x(f4);
    const double h = (1.0 - x(f3)) * x(f2);
    const float f8 = st(x(f3) * x(f2));
    const float c0 = st((1.0 - x(f7)) * f6);
    const float f9 = st(h + g);
    const float c1 = st((1.0 - f5) * x(f9) + f6 * x(f7));
    const float c2 = st((1.0 - x(f1)) * x(f8) + x(f9) * f5);
    const float c3 = st(x(f8) * x(f1));
    return {c0, c1, c2, c3};
}

// MA 0x743e0 Granny::granny_bspline::fn_743e0 dispatches through the table
// at 0x348878 to one evaluator per degree and dimension. `ti` points at the
// knot of t (ti[-degree] .. ti[degree - 1] are used), `pi` at its control
// (pi[-degree] .. pi[0], in controls of `dimension` floats).
void evaluate(int degree, int dimension, const float* ti, const float* pi, float t, float* out) {
    const int d = dimension;
    switch (degree) {
    case 0:
        // MA 0x739c0 / 0x739d0 / 0x739f0 / 0x73a10: the control itself.
        std::copy_n(pi, d, out);
        return;
    case 1: {
        // MA 0x73a90 (dimension 3) and 0x73ae0 (4), read from the assembly:
        // a and 1 - a stay on the stack; 0x73b90 (9) taken to be the same
        // (no retail data).
        const double a = (x(t) - x(ti[-1])) / (x(ti[0]) - x(ti[-1]));
        const double b = 1.0 - a;
        double last = 0.0;
        for (int i = 0; i < d; ++i) {
            last = a * x(pi[i]) + b * x(pi[i - d]);
            out[i] = st(last);
        }
        if (d == 4)
            renormalize(out, last);
        return;
    }
    case 2: {
        const Quadratic w = quadraticWeights(ti, t);
        double last = 0.0;
        // MA 0x73cd0 (dimension 3), 0x73d80 (4) and 0x73ea0 (9, whose last
        // component Ghidra splits off as 0x73fc0), all read from the
        // assembly: summed from the oldest control on.
        for (int i = 0; i < d; ++i) {
            last = (w.w0 * x(pi[i - 2 * d]) + w.w1 * x(pi[i - d])) + w.w2 * x(pi[i]);
            out[i] = st(last);
        }
        if (d == 4)
            renormalize(out, last);
        return;
    }
    case 3: {
        // MA 0x74050 (dimension 3) and 0x74110 (4), read from the assembly:
        // summed from the oldest control on; 0x74240 (9) taken to be the
        // same (no retail data).
        const auto c = cubicWeights(ti, t);
        double last = 0.0;
        for (int i = 0; i < d; ++i) {
            last = ((x(c[0]) * x(pi[i - 3 * d]) + x(c[1]) * x(pi[i - 2 * d])) + x(c[2]) * x(pi[i - d])) +
                   x(c[3]) * x(pi[i]);
            out[i] = st(last);
        }
        if (d == 4)
            renormalize(out, last);
        return;
    }
    default:
        return;
    }
}

} // namespace

// MA 0x74490 Granny::granny_bspline::fn_74490. For t past the last knot the
// runtime can read the float after the array (when an even-sized step lands
// on the end); OpenMA takes that value as below t. The game never samples
// past the last knot: its clock is clamped to the duration, which is the
// last knot of every retail curve.
int findKnot(std::span<const float> knots, float t) {
    int count = static_cast<int>(knots.size());
    int base = 0;
    if (count < 2)
        return base + 1;
    do {
        const int half = count / 2;
        if (count & 1) {
            if (knots[static_cast<std::size_t>(base + half)] < t)
                base += half;
            count = half + 1;
        } else if (knots[static_cast<std::size_t>(base + half)] < t) {
            const auto next = static_cast<std::size_t>(base + half + 1);
            if (next < knots.size() && t <= knots[next])
                return base + half + 1;
            base += half + 1;
            count = half - 1;
        } else {
            count = half;
        }
    } while (count > 1);
    return base + 1;
}

bool curveSupported(int degree, int dimension) {
    if (degree < 0 || degree > kMaxDegree)
        return false;
    if (dimension == 3 || dimension == 4 || dimension == 9)
        return true;
    return dimension == 1 && degree == 0;
}

// MA 0x75100 Granny::granny_bspline::fn_75100.
bool sampleCurve(const Curve& curve, int dimension, bool loopsBefore, bool loopsAfter, float t,
                 std::span<float> out) {
    if (curve.knots.empty() || dimension <= 0 || dimension > kMaxDimension ||
        out.size() < static_cast<std::size_t>(dimension) ||
        curve.controls.size() < curve.knots.size() * static_cast<std::size_t>(dimension))
        return false;
    // MA 0x788b0: fewer than two knots, the first control.
    if (curve.knots.size() < 2) {
        std::copy_n(curve.controls.begin(), dimension, out.begin());
        return true;
    }
    if (!curveSupported(curve.degree, dimension))
        return false;
    // (The runtime also stores the knot index in the binding's per-curve
    // cache, which nothing reads.)
    const int knotIndex = findKnot(curve.knots, t);
    std::array<float, 2 * kMaxDegree> knotBuf{};
    std::array<float, 2 * kMaxDegree * kMaxDimension> controlBuf{};
    const float* ti = nullptr;
    const float* pi = nullptr;
    const bool buffered =
        buildWindow(dimension, loopsBefore ? &curve : nullptr, curve, loopsAfter ? &curve : nullptr,
                    knotIndex, knotBuf.data(), controlBuf.data(), &ti, &pi);
    // A window built across a loop boundary may put neighbouring quaternions
    // in opposite hemispheres; the runtime flips the degree + 1 controls it
    // uses so they agree (MA 0x780c0).
    if (buffered && dimension == 4)
        ensureQuaternionContinuity(curve.degree + 1, controlBuf);
    evaluate(curve.degree, dimension, ti, pi, t, out.data());
    return true;
}

} // namespace ma::model
