#pragma once

// An independent evaluation of a Granny curve for the tests: de Boor's
// algorithm in double over the curve's knot vector, extended past its ends
// either by repeating the end knot and control (clamped) or with the
// previous and next loops (periodic: the next loop's first knot and control
// stand in for the curve's last), as the runtime's window builder does
// (MA 0x74500). Orientations get the runtime's renormalisation step.

#include "model/FileInfo.h"

#include <algorithm>
#include <array>
#include <vector>

namespace ma::test {

struct ExtendedCurve {
    const model::Curve& c;
    int dim;
    bool before;
    bool after;

    int n() const { return static_cast<int>(c.knots.size()); }
    double length() const { return c.knots.back(); }
    double knot(int j) const {
        if (j < 0 && before)
            return static_cast<double>(c.knots[static_cast<std::size_t>(j + n() - 1)]) - length();
        if (j > n() - 2 && after)
            return static_cast<double>(c.knots[static_cast<std::size_t>(j - (n() - 1))]) + length();
        return c.knots[static_cast<std::size_t>(std::clamp(j, 0, n() - 1))];
    }
    const float* control(int j) const {
        int k;
        if (j < 0 && before)
            k = j + n() - 1;
        else if (j > n() - 2 && after)
            k = j - (n() - 1);
        else
            k = std::clamp(j, 0, n() - 1);
        return c.controls.data() + static_cast<std::size_t>(k) * static_cast<std::size_t>(dim);
    }
};

// The value at t in [first knot, last knot] of a curve of at least two knots.
inline std::array<double, 9> splineReference(const model::Curve& c, int dim, bool before, bool after,
                                             float t) {
    const ExtendedCurve e{c, dim, before, after};
    const int p = c.degree;
    int i = 1;
    while (i < e.n() - 1 && !(t <= c.knots[static_cast<std::size_t>(i)]))
        ++i;
    std::vector<std::array<double, 9>> d(static_cast<std::size_t>(p) + 1);
    for (int j = 0; j <= p; ++j)
        for (int k = 0; k < dim; ++k)
            d[static_cast<std::size_t>(j)][static_cast<std::size_t>(k)] = e.control(i - p + j)[k];
    for (int r = 1; r <= p; ++r)
        for (int j = p; j >= r; --j) {
            const double lo = e.knot(i - 1 - p + j);
            const double hi = e.knot(i + j - r);
            const double a = (static_cast<double>(t) - lo) / (hi - lo);
            for (int k = 0; k < dim; ++k) {
                auto& dj = d[static_cast<std::size_t>(j)][static_cast<std::size_t>(k)];
                dj = (1.0 - a) * d[static_cast<std::size_t>(j) - 1][static_cast<std::size_t>(k)] + a * dj;
            }
        }
    auto out = d[static_cast<std::size_t>(p)];
    if (dim == 4 && p > 0) {
        double sum = 0.0;
        for (std::size_t k = 0; k < 4; ++k)
            sum += out[k] * out[k];
        for (std::size_t k = 0; k < 4; ++k)
            out[k] *= (3.0 - sum) * 0.5;
    }
    return out;
}

} // namespace ma::test
