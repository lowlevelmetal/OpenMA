// Unit E03: mgD3DCamera (MA 0x00037b20-0x000393c0) and the D3DX matrix
// builders it calls (MA 0x00276c5d, 0x00276cf1), against values computed by
// hand from the listing.
#include "engine/render/D3DXMath.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/VectorOps.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DRenderer.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace ma;
using namespace ma::engine;

namespace {

constexpr double kRadiansPerDegree = std::numbers::pi / 180.0;

struct CameraFixture : ::testing::Test {
    void TearDown() override {
        delete mgD3DRenderer::current();
        RenderStateCache::destroyInstance();
    }
    // A camera as CreateCamera leaves it on a 640x480 display, active.
    static void setUpDefault(mgD3DCamera& camera) {
        camera.setViewport({0, 0, 640, 480});
        camera.setActive(true);
    }
};

} // namespace

// MA 0x00038fd0: the defaults.
TEST_F(CameraFixture, Defaults) {
    mgD3DCamera camera(nullptr);
    Vec3 position;
    camera.position(&position);
    EXPECT_EQ(position, (Vec3{0.0f, 0.0f, -5.0f}));
    float zNear = 0, zFar = 0, fov = 0;
    camera.projection(&zNear, &zFar, &fov);
    EXPECT_EQ(zNear, 1.0f);
    EXPECT_EQ(zFar, 200.0f);
    EXPECT_EQ(fov, 64.0f);
    EXPECT_FALSE(camera.isOrtho());
    EXPECT_FALSE(camera.active());
    EXPECT_EQ(*camera.viewMatrix(), Mat44::identity());
}

// MA 0x000390f0 Apply: the field of view is horizontal and made vertical
// linearly: fovY = (1 / aspect) * 64 degrees = 48 degrees at 4:3, not the
// 50.4 degrees of the true conversion.
TEST_F(CameraFixture, PerspectiveProjectionIsLinearInTheFieldOfView) {
    mgD3DCamera camera(nullptr);
    setUpDefault(camera);
    const Mat44& p = *camera.projectionMatrix();
    const float aspect = 640.0f / 480.0f;
    const double yScale = 1.0 / std::tan(24.0 * kRadiansPerDegree);
    EXPECT_NEAR(p.m[1][1], yScale, 2e-6);
    EXPECT_NEAR(p.m[0][0], yScale / aspect, 2e-6);
    EXPECT_FLOAT_EQ(p.m[2][2], 200.0f / 199.0f);
    EXPECT_FLOAT_EQ(p.m[3][2], -200.0f / 199.0f);
    EXPECT_EQ(p.m[2][3], 1.0f);
    EXPECT_EQ(p.m[3][3], 0.0f);
    EXPECT_EQ(p.m[0][1], 0.0f);
    // The camera's matrices: view (the position's opposite in row 3),
    // projection, and their product.
    const Mat44& v = *camera.viewMatrix();
    EXPECT_EQ(v.m[3][2], 5.0f);
    EXPECT_EQ(v.m[0][0], 1.0f);
    EXPECT_EQ(*camera.viewProjectionMatrix(), v * p);
}

// MA 0x00276c5d D3DXMatrixPerspectiveFovLH: q = zf / (zf - zn) is stored
// and also used unrounded in m32.
TEST(D3DXMath, PerspectiveFovLH) {
    const Mat44 m = d3dxMatrixPerspectiveFovLH(1.0f, 2.0f, 0.5f, 100.0f);
    const double q = 100.0 / 99.5;
    EXPECT_EQ(m.m[2][2], static_cast<float>(q));
    EXPECT_EQ(m.m[3][2], static_cast<float>(-(q * 0.5)));
    EXPECT_NEAR(m.m[1][1], 1.0 / std::tan(0.5), 1e-6);
    EXPECT_NEAR(m.m[0][0], 0.5 / std::tan(0.5), 1e-6);
    const Mat44 o = d3dxMatrixOrthoLH(100.0f, 75.0f, 1.0f, 200.0f);
    EXPECT_EQ(o.m[0][0], static_cast<float>(2.0 / 100.0));
    EXPECT_EQ(o.m[1][1], static_cast<float>(2.0 / 75.0));
    EXPECT_EQ(o.m[2][2], static_cast<float>(1.0 / 199.0));
    EXPECT_EQ(o.m[3][2], static_cast<float>(-(1.0 / 199.0)));
    EXPECT_EQ(o.m[3][3], 1.0f);
    EXPECT_EQ(o.m[2][3], 0.0f);
}

// MA 0x00039370 slot 4: orthographic, the height (1 / aspect) * width.
TEST_F(CameraFixture, OrthographicProjection) {
    mgD3DCamera camera(nullptr);
    setUpDefault(camera);
    camera.setProjection(1.0f, 200.0f, 100.0f, true);
    EXPECT_TRUE(camera.isOrtho());
    EXPECT_EQ(camera.orthoWidth(), 100.0f);
    const Mat44& p = *camera.projectionMatrix();
    EXPECT_EQ(p.m[0][0], static_cast<float>(2.0 / 100.0));
    const float aspect = 640.0f / 480.0f;
    const float height = static_cast<float>((1.0 / static_cast<double>(aspect)) * 100.0);
    EXPECT_EQ(p.m[1][1], static_cast<float>(2.0 / static_cast<double>(height)));
    // The frustum of BuildFrustumOrtho is square: the top plane is half the
    // width above the camera.
    const Frustum& f = *camera.frustum();
    EXPECT_FLOAT_EQ(f.planes[4].point.y, 50.0f);
    EXPECT_FLOAT_EQ(f.planes[5].point.y, -50.0f);
    EXPECT_FLOAT_EQ(f.planes[2].point.x, -50.0f);
}

// MA 0x000381b0 BuildFrustumPerspective: near, far, then the sides turned by
// half the field of view (horizontal 32 degrees, vertical (1 / aspect) * 32).
TEST_F(CameraFixture, PerspectiveFrustum) {
    mgD3DCamera camera(nullptr);
    setUpDefault(camera);
    EXPECT_EQ(camera.frustumOrigin(), (Vec3{0.0f, 0.0f, -5.0f}));
    const Frustum& f = *camera.frustum();
    EXPECT_EQ(f.planes[0].normal, (Vec3{0.0f, 0.0f, -1.0f}));
    EXPECT_EQ(f.planes[0].point, (Vec3{0.0f, 0.0f, -4.0f}));
    EXPECT_EQ(f.planes[1].normal, (Vec3{0.0f, 0.0f, 1.0f}));
    EXPECT_EQ(f.planes[1].point, (Vec3{0.0f, 0.0f, 195.0f}));
    const double h = 32.0 * kRadiansPerDegree;
    EXPECT_NEAR(f.planes[2].normal.x, -std::cos(h), 1e-6);
    EXPECT_NEAR(f.planes[2].normal.z, -std::sin(h), 1e-6);
    EXPECT_NEAR(f.planes[3].normal.x, std::cos(h), 1e-6);
    EXPECT_NEAR(f.planes[3].normal.z, -std::sin(h), 1e-6);
    const double v = 24.0 * kRadiansPerDegree;
    EXPECT_NEAR(f.planes[4].normal.y, std::cos(v), 1e-6);
    EXPECT_NEAR(f.planes[4].normal.z, -std::sin(v), 1e-6);
    EXPECT_NEAR(f.planes[5].normal.y, -std::cos(v), 1e-6);
    EXPECT_EQ(f.planes[2].point, (Vec3{0.0f, 0.0f, -5.0f}));
}

// MA 0x00037f10 (slot 14) and MA 0x00038dc0 / 0x00038b30 (slot 13).
TEST_F(CameraFixture, ScreenAndRays) {
    mgD3DCamera camera(nullptr);
    setUpDefault(camera);
    Vec2 screen;
    ASSERT_TRUE(camera.worldToScreen({0.0f, 0.0f, 10.0f}, &screen));
    EXPECT_FLOAT_EQ(screen.x, 320.0f);
    EXPECT_FLOAT_EQ(screen.y, 240.0f);
    EXPECT_FALSE(camera.worldToScreen({0.0f, 0.0f, 300.0f}, &screen)); // beyond the far plane
    EXPECT_FALSE(camera.worldToScreen({0.0f, 0.0f, -10.0f}, &screen)); // behind
    Ray ray;
    ASSERT_TRUE(camera.screenToRay(320.0f, 240.0f, &ray));
    EXPECT_EQ(ray.origin, (Vec3{0.0f, 0.0f, -5.0f}));
    EXPECT_NEAR(ray.dir.z, 1.0f, 1e-6);
    EXPECT_NEAR(ray.dir.x, 0.0f, 1e-6);
    EXPECT_FALSE(camera.screenToRay(700.0f, 240.0f, &ray));
    camera.setProjection(1.0f, 200.0f, 100.0f, true);
    ASSERT_TRUE(camera.screenToRay(640.0f, 240.0f, &ray));
    EXPECT_NEAR(ray.origin.x, 50.0f, 1e-4);
    EXPECT_NEAR(ray.dir.z, 1.0f, 1e-6);
}

// MA 0x00037e90 / 0x00038050: a yawed camera looks along its matrix's row 2.
TEST_F(CameraFixture, ViewMatrixFollowsTheOrientation) {
    mgD3DCamera camera(nullptr);
    setUpDefault(camera);
    Transform t;
    t.setEuler(static_cast<float>(90.0 * kRadiansPerDegree), 0.0f, 0.0f);
    camera.setTransform(t);
    camera.setPosition({1.0f, 2.0f, 3.0f});
    const Mat44& v = *camera.viewMatrix();
    Vec3 p{1.0f, 2.0f, 13.0f};
    // Ten units ahead of a camera turned 90 degrees to the right (+x).
    const Vec3 ahead = v.transformPoint(Vec3{11.0f, 2.0f, 3.0f});
    EXPECT_NEAR(ahead.z, 10.0f, 1e-5);
    EXPECT_NEAR(ahead.x, 0.0f, 1e-5);
    const Vec3 side = v.transformPoint(p);
    EXPECT_NEAR(side.z, 0.0f, 1e-5);
}

// MA 0x00037c20, 0x00037cb0, 0x00037bf0.
TEST(VectorOps, LengthRotateAdd) {
    EXPECT_EQ(vec3Length({3.0f, 4.0f, 12.0f}), 13.0);
    EXPECT_EQ(vec3Length({-1.0f, 0.0f, 0.0f}), 1.0);
    Vec3 out;
    vec3RotateX({5.0f, 1.0f, 0.0f}, static_cast<float>(std::numbers::pi / 2.0), out);
    EXPECT_EQ(out.x, 5.0f);
    EXPECT_NEAR(out.y, 0.0f, 1e-6);
    EXPECT_NEAR(out.z, 1.0f, 1e-6);
    EXPECT_EQ(vec3Add({1.0f, 2.0f, 3.0f}, {0.5f, 0.25f, -3.0f}), (Vec3{1.5f, 2.25f, 0.0f}));
}
