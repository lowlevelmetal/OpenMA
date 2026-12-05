// Curve sampling (MA 0x75100 and what it calls) against an independent
// textbook B-spline evaluation (de Boor's algorithm, in double) of the same
// knot vector: clamped at the ends without loops, continued periodically
// with them (SplineReference.h).
#include "SplineReference.h"
#include "model/Curve.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace ma::model {
namespace {

std::uint32_t g_seed = 0x2468ACE1u;
float uniform(float lo, float hi) {
    g_seed = g_seed * 1664525u + 1013904223u;
    return lo + (hi - lo) * static_cast<float>(g_seed >> 8) / static_cast<float>(1u << 24);
}

std::array<double, 9> reference(const Curve& c, int dim, bool before, bool after, float t) {
    return test::splineReference(c, dim, before, after, t);
}

Curve randomCurve(int degree, int knots, int dim, float duration) {
    Curve c;
    c.degree = degree;
    for (int i = 0; i < knots; ++i)
        c.knots.push_back(duration * static_cast<float>(i) / static_cast<float>(knots - 1));
    for (int i = 0; i < knots * dim; ++i)
        c.controls.push_back(uniform(-2.0f, 2.0f));
    if (dim == 4) {
        // Unit quaternions in one hemisphere, as the retail data are.
        for (int i = 0; i < knots; ++i) {
            float* q = c.controls.data() + 4 * i;
            q[3] = std::abs(q[3]) + 2.0f;
            const float len = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
            for (int k = 0; k < 4; ++k)
                q[k] /= len;
        }
    }
    return c;
}

void expectNear(const std::array<float, 9>& got, const std::array<double, 9>& want, int dim, const char* what,
                float t) {
    for (int k = 0; k < dim; ++k) {
        const double w = want[static_cast<std::size_t>(k)];
        EXPECT_NEAR(got[static_cast<std::size_t>(k)], w, 4e-6 * std::max(1.0, std::abs(w)))
            << what << " component " << k << " at t = " << t;
    }
}

TEST(Curve, FindKnotIsTheFirstKnotNotBeforeT) {
    for (int round = 0; round < 400; ++round) {
        const int n = 2 + round % 40;
        std::vector<float> knots;
        float k = uniform(-1.0f, 1.0f);
        for (int i = 0; i < n; ++i) {
            knots.push_back(k);
            k += uniform(0.01f, 0.5f);
        }
        for (int s = 0; s < 50; ++s) {
            const float t = s == 0   ? knots.back()
                            : s == 1 ? knots.front()
                                     : uniform(knots.front() - 0.1f, knots.back());
            int want = 1;
            while (want < n - 1 && !(t <= knots[static_cast<std::size_t>(want)]))
                ++want;
            EXPECT_EQ(findKnot(knots, t), want) << "n = " << n << ", t = " << t;
        }
        // Exactly on each knot.
        for (int i = 1; i < n; ++i)
            EXPECT_EQ(findKnot(knots, knots[static_cast<std::size_t>(i)]), i);
        // Past the end: at least the knot count.
        EXPECT_GE(findKnot(knots, knots.back() + 1.0f), n);
    }
    EXPECT_EQ(findKnot(std::vector<float>{}, 5.0f), 1);
    EXPECT_EQ(findKnot(std::vector<float>{3.0f}, 5.0f), 1);
}

TEST(Curve, AConstantCurveIsItsControl) {
    Curve c;
    c.degree = 2; // the degree does not matter with one knot
    c.knots = {0.0f};
    c.controls = {1.0f, 2.0f, 3.0f, 4.0f};
    for (float t : {-1.0f, 0.0f, 0.5f, 100.0f}) {
        std::array<float, 4> out{};
        ASSERT_TRUE(sampleCurve(c, 4, false, true, t, out));
        EXPECT_EQ(out, (std::array<float, 4>{1.0f, 2.0f, 3.0f, 4.0f}));
    }
}

TEST(Curve, NothingToSampleLeavesTheOutputAlone) {
    std::array<float, 9> out{};
    out.fill(7.0f);
    Curve empty;
    EXPECT_FALSE(sampleCurve(empty, 3, false, false, 0.0f, out));
    // A scalar curve of degree 2 (unreachable from the game).
    Curve scalar = randomCurve(2, 5, 1, 1.0f);
    EXPECT_FALSE(sampleCurve(scalar, 1, false, false, 0.5f, out));
    Curve bad = randomCurve(2, 5, 3, 1.0f);
    bad.degree = 4;
    EXPECT_FALSE(sampleCurve(bad, 3, false, false, 0.5f, out));
    for (float v : out)
        EXPECT_EQ(v, 7.0f);
    EXPECT_TRUE(curveSupported(0, 1));
    EXPECT_FALSE(curveSupported(1, 1));
    EXPECT_TRUE(curveSupported(3, 9));
    EXPECT_FALSE(curveSupported(2, 2));
}

// The retail curves are degree 2 of dimension 3 (positions) and 4
// (orientations); dimension 9 and degrees 1 and 3 have no retail data.
TEST(Curve, MatchesTheTextbookSpline) {
    for (int degree : {1, 2, 3}) {
        for (int dim : {3, 4, 9}) {
            for (int knots : {degree + 1, degree + 2, 7, 33}) {
                const Curve c = randomCurve(degree, knots, dim, uniform(0.5f, 3.0f));
                const float length = c.knots.back();
                for (int pattern = 0; pattern < 4; ++pattern) {
                    const bool before = pattern & 1;
                    const bool after = pattern & 2;
                    for (int s = 0; s <= 64; ++s) {
                        const float t = length * static_cast<float>(s) / 64.0f;
                        std::array<float, 9> out{};
                        ASSERT_TRUE(sampleCurve(c, dim, before, after, t, out));
                        expectNear(out, reference(c, dim, before, after, t), dim, "sample", t);
                    }
                }
            }
        }
    }
}

TEST(Curve, ClampedEndsAreTheEndControls) {
    for (int dim : {3, 4}) {
        const Curve c = randomCurve(2, 33, dim, 1.0f);
        std::array<float, 9> first{}, last{};
        ASSERT_TRUE(sampleCurve(c, dim, false, false, 0.0f, first));
        ASSERT_TRUE(sampleCurve(c, dim, false, false, 1.0f, last));
        for (int k = 0; k < dim; ++k) {
            const auto ku = static_cast<std::size_t>(k);
            // Dimension 4 is renormalised: equal up to that step.
            EXPECT_NEAR(first[ku], c.controls[ku], dim == 4 ? 1e-6 : 0.0);
            EXPECT_NEAR(last[ku], c.controls[c.controls.size() - static_cast<std::size_t>(dim) + ku],
                        dim == 4 ? 1e-6 : 0.0);
        }
    }
}

TEST(Curve, LoopingIsContinuousAcrossTheSeam) {
    for (int dim : {3, 4}) {
        const Curve c = randomCurve(2, 20, dim, 2.0f);
        std::array<float, 9> end{}, start{};
        ASSERT_TRUE(sampleCurve(c, dim, true, true, c.knots.back(), end));
        ASSERT_TRUE(sampleCurve(c, dim, true, true, 0.0f, start));
        for (int k = 0; k < dim; ++k)
            EXPECT_NEAR(end[static_cast<std::size_t>(k)], start[static_cast<std::size_t>(k)], 1e-6);
    }
}

TEST(Curve, LinearCurvesPassThroughTheirControls) {
    const Curve c = randomCurve(1, 6, 3, 1.0f);
    for (std::size_t i = 0; i < c.knots.size(); ++i) {
        std::array<float, 3> out{};
        ASSERT_TRUE(sampleCurve(c, 3, false, false, c.knots[i], out));
        for (std::size_t k = 0; k < 3; ++k)
            EXPECT_NEAR(out[k], c.controls[i * 3 + k], 1e-6);
    }
}

TEST(Curve, DegreeZeroHoldsTheControlOfTheKnot) {
    Curve c;
    c.degree = 0;
    c.knots = {0.0f, 1.0f, 2.0f};
    c.controls = {10, 10, 10, 20, 20, 20, 30, 30, 30};
    std::array<float, 3> out{};
    ASSERT_TRUE(sampleCurve(c, 3, false, false, 0.5f, out));
    EXPECT_EQ(out[0], 20.0f); // the knot of 0.5 is 1
    ASSERT_TRUE(sampleCurve(c, 3, false, false, 1.5f, out));
    EXPECT_EQ(out[0], 30.0f);
}

TEST(Curve, QuaternionsAcrossTheSeamShareAHemisphere) {
    // The last control is the first negated: the window across the seam
    // flips it to match (MA 0x780c0), so the result stays near the controls.
    Curve c;
    c.degree = 2;
    c.knots = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f};
    for (int i = 0; i < 5; ++i)
        c.controls.insert(c.controls.end(), {0.0f, 0.0f, 0.0f, 1.0f});
    for (int k = 0; k < 4; ++k)
        c.controls[4 * 3 + static_cast<std::size_t>(k)] *= -1.0f;
    std::array<float, 4> q{};
    ASSERT_TRUE(sampleCurve(c, 4, true, true, 0.05f, q));
    EXPECT_NEAR(std::abs(q[3]), 1.0f, 1e-5);
}

} // namespace
} // namespace ma::model
