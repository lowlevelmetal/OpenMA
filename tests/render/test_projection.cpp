// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "render/Projection.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace ma;
using namespace ma::render;

namespace {
float hfov(const ProjectionParams& p) { return 2.0f * std::atan(std::tan(p.fovY * 0.5f) * p.aspect); }
float hfov4x3(float fovY) { return 2.0f * std::atan(std::tan(fovY * 0.5f) * kOriginalAspect); }
constexpr float kFov = 55.0f * kDegToRad; // a vertical FOV on the 4:3 original
} // namespace

TEST(Projection, FourByThreeMatchesOriginalInEveryMode) {
    for (FovMode m : {FovMode::HorPlus, FovMode::VertMinus, FovMode::Stretch, FovMode::Original}) {
        const ProjectionParams p = computeProjection(kFov, 4.0f / 3.0f, m);
        EXPECT_NEAR(p.fovY, kFov, 1e-5f) << fovModeName(m);
        EXPECT_NEAR(p.aspect, 4.0f / 3.0f, 1e-6f);
    }
}

TEST(Projection, HorPlusKeepsVerticalFov) {
    const ProjectionParams p169 = computeProjection(kFov, 16.0f / 9.0f, FovMode::HorPlus);
    const ProjectionParams p219 = computeProjection(kFov, 21.0f / 9.0f, FovMode::HorPlus);
    EXPECT_NEAR(p169.fovY, kFov, 1e-6f);
    EXPECT_NEAR(p219.fovY, kFov, 1e-6f);
    EXPECT_GT(hfov(p169), hfov4x3(kFov));
    EXPECT_GT(hfov(p219), hfov(p169));
    // Narrower than 4:3 (portrait, 5:4) also keeps the vertical FOV.
    EXPECT_NEAR(computeProjection(kFov, 1.25f, FovMode::HorPlus).fovY, kFov, 1e-6f);
}

TEST(Projection, HorPlusMaxAspectLimitsUltrawide) {
    const float limit = 16.0f / 9.0f;
    const ProjectionParams p169 = computeProjection(kFov, limit, FovMode::HorPlus, limit);
    const ProjectionParams p329 = computeProjection(kFov, 32.0f / 9.0f, FovMode::HorPlus, limit);
    EXPECT_NEAR(hfov(p329), hfov(p169), 1e-5f);
    EXPECT_LT(p329.fovY, p169.fovY);
}

TEST(Projection, VertMinusKeepsHorizontalFov) {
    const ProjectionParams p = computeProjection(kFov, 16.0f / 9.0f, FovMode::VertMinus);
    EXPECT_NEAR(hfov(p), hfov4x3(kFov), 1e-5f);
    EXPECT_LT(p.fovY, kFov);
}

TEST(Projection, StretchUsesOriginalAspect) {
    const ProjectionParams p = computeProjection(kFov, 16.0f / 9.0f, FovMode::Stretch);
    EXPECT_FLOAT_EQ(p.aspect, 4.0f / 3.0f);
    EXPECT_FLOAT_EQ(p.fovY, kFov);
}

TEST(Projection, OriginalKeepsTheFourByThreePicture) {
    // Drawn into the window's 4:3 rectangle (pillarboxed): the original's projection whatever the window.
    for (float aspect : {16.0f / 9.0f, 21.0f / 9.0f, 1.25f}) {
        const ProjectionParams p = computeProjection(kFov, aspect, FovMode::Original);
        EXPECT_FLOAT_EQ(p.aspect, 4.0f / 3.0f);
        EXPECT_FLOAT_EQ(p.fovY, kFov);
    }
}

TEST(UiLayout, FitLetterboxesWideScreens) {
    const UiLayout l = computeUiLayout({1920, 1080}, UiScaleMode::Fit);
    EXPECT_FLOAT_EQ(l.scaleX, 2.25f);
    EXPECT_FLOAT_EQ(l.scaleY, 2.25f);
    EXPECT_FLOAT_EQ(l.offsetX, 240.0f);
    EXPECT_FLOAT_EQ(l.offsetY, 0.0f);
    EXPECT_EQ(l.safeRect.width, 1440u);
    EXPECT_EQ(l.safeRect.height, 1080u);
    EXPECT_LT(l.left, 0.0f);
    EXPECT_GT(l.right, 640.0f);
    EXPECT_NEAR(l.right - l.left, 1920.0f / 2.25f, 1e-3f);
    const Vec2 p = l.toPixels({640, 480});
    EXPECT_FLOAT_EQ(p.x, 1680.0f);
    EXPECT_FLOAT_EQ(p.y, 1080.0f);
    const Vec2 v = l.toVirtual(p);
    EXPECT_NEAR(v.x, 640.0f, 1e-4f);
}

TEST(UiLayout, FitPillarboxesTallScreens) {
    const UiLayout l = computeUiLayout({1280, 1024}, UiScaleMode::Fit);
    EXPECT_FLOAT_EQ(l.scaleX, 2.0f);
    EXPECT_FLOAT_EQ(l.offsetX, 0.0f);
    EXPECT_FLOAT_EQ(l.offsetY, 32.0f);
}

TEST(UiLayout, StretchFillsWindow) {
    const UiLayout l = computeUiLayout({1920, 1080}, UiScaleMode::Stretch);
    EXPECT_FLOAT_EQ(l.scaleX, 3.0f);
    EXPECT_FLOAT_EQ(l.scaleY, 2.25f);
    EXPECT_FLOAT_EQ(l.left, 0.0f);
    EXPECT_FLOAT_EQ(l.right, 640.0f);
}

TEST(UiLayout, IntegerScaleIsWholeNumber) {
    const UiLayout l = computeUiLayout({1920, 1080}, UiScaleMode::Integer);
    EXPECT_FLOAT_EQ(l.scaleX, 2.0f);
    EXPECT_FLOAT_EQ(l.offsetX, 320.0f);
    EXPECT_FLOAT_EQ(l.offsetY, 60.0f);
    // Smaller than 640x480 falls back to fractional scaling.
    const UiLayout small = computeUiLayout({320, 240}, UiScaleMode::Integer);
    EXPECT_FLOAT_EQ(small.scaleX, 0.5f);
}

TEST(RenderScale, ScaledExtent) {
    EXPECT_EQ(scaledExtent({1920, 1080}, 1.0f), (Extent2D{1920, 1080}));
    EXPECT_EQ(scaledExtent({1920, 1080}, 0.5f), (Extent2D{960, 540}));
    EXPECT_EQ(scaledExtent({1280, 720}, 1.5f), (Extent2D{1920, 1080}));
    EXPECT_EQ(scaledExtent({1, 1}, 0.25f), (Extent2D{1, 1}));
    EXPECT_EQ(scaledExtent({1000, 1000}, 10.0f), (Extent2D{2000, 2000})); // clamped to 2x
}

TEST(Matrices, PerspectiveMapsNearAndFarToZeroAndOne) {
    // Left-handed: the camera looks down +Z.
    const Mat44 p = Mat44::perspectiveFovLH(1.0f, 1.5f, 0.5f, 100.0f);
    const Vec4 n = p.transform({0, 0, 0.5f, 1});
    const Vec4 f = p.transform({0, 0, 100.0f, 1});
    EXPECT_NEAR(n.z / n.w, 0.0f, 1e-6f);
    EXPECT_NEAR(f.z / f.w, 1.0f, 1e-5f);
    EXPECT_FLOAT_EQ(n.w, 0.5f);
}

TEST(Matrices, LookAtPutsTheTargetAhead) {
    const Mat44 v = Mat44::lookAtLH({0, 2, -6}, {0, 2, 0}, {0, 1, 0});
    const Vec4 target = v.transform({0, 2, 0, 1});
    EXPECT_NEAR(target.x, 0.0f, 1e-6f);
    EXPECT_NEAR(target.y, 0.0f, 1e-6f);
    EXPECT_NEAR(target.z, 6.0f, 1e-6f);
    // +X stays on the right.
    EXPECT_GT(v.transform({1, 2, 0, 1}).x, 0.0f);
}

TEST(Matrices, RowVectorsApplyLeftToRight) {
    // Translate, then scale: (1,0,0) -> (2,0,0) -> (6,0,0).
    const Mat44 m = Mat44::translation({1, 0, 0}) * Mat44::scaling({3, 3, 3});
    const Vec4 p = m.transform({1, 0, 0, 1});
    EXPECT_FLOAT_EQ(p.x, 6.0f);
    EXPECT_FLOAT_EQ(m.m[3][0], 3.0f); // translation in row 3
}

TEST(Matrices, OverlayOrthoMapsPixelsToClip) {
    // Mirrors overlayConstants(): pixel (0,0) is the top-left corner (y up in clip space).
    const Mat44 o = Mat44::orthoOffCenterLH(0, 800, 600, 0, 0, 1);
    const Vec4 tl = o.transform({0, 0, 0, 1});
    const Vec4 br = o.transform({800, 600, 0, 1});
    EXPECT_NEAR(tl.x, -1.0f, 1e-6f);
    EXPECT_NEAR(tl.y, 1.0f, 1e-6f);
    EXPECT_NEAR(br.x, 1.0f, 1e-6f);
    EXPECT_NEAR(br.y, -1.0f, 1e-6f);
}
