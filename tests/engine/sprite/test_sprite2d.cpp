// Unit E06's 2D layer (MA 0x00047a20-0x00048e50): the vertices each call
// writes, the render state of the textured rectangles, the circles'
// segments, the layers' flush and the singleton's attach and detach. The
// meshes come from unit E04's pools, still pending, so the draws themselves
// draw nothing here.
#include "core/Scalar.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/sprite/Sprite2DMgr.h"

#include <gtest/gtest.h>

#include <bit>
#include <cmath>

using namespace ma;
using namespace ma::engine;

// MA 0x00047a20 Sprite2DMgr::DrawRect: the corners x .. x+w, y .. y+h in
// strip order, the colour's bytes as a D3DCOLOR.
TEST(Sprite2D, RectVertices) {
    const std::int32_t rect[4] = {10, 20, 30, 40};
    const auto v = rectVertices(rect, packColor({0x11, 0x22, 0x33, 0x44}), 0.25f);
    EXPECT_EQ(v[0].x, 10.0f);
    EXPECT_EQ(v[0].y, 20.0f);
    EXPECT_EQ(v[1].x, 40.0f);
    EXPECT_EQ(v[1].y, 20.0f);
    EXPECT_EQ(v[2].x, 10.0f);
    EXPECT_EQ(v[2].y, 60.0f);
    EXPECT_EQ(v[3].x, 40.0f);
    EXPECT_EQ(v[3].y, 60.0f);
    for (const SpriteVertex& p : v) {
        EXPECT_EQ(p.z, 0.25f);
        EXPECT_EQ(p.color, 0x44332211u);
    }
}

// MA 0x00047c00 Sprite2DMgr::DrawQuad and 0x00048c40 DrawImage: the corners
// moved by half a pixel, top-left first; DrawImage's far edges one pixel out.
TEST(Sprite2D, QuadVertices) {
    const auto v = quadVertices(0.0f, 0.25f, 1.0f, 0.75f, {9.0f, 1.0f}, {1.0f, 1.0f}, {9.0f, 5.0f},
                                {1.0f, 5.0f}, 0xff00ff00u, 0.0f);
    EXPECT_EQ(v[0].x, 0.5f);
    EXPECT_EQ(v[0].y, 0.5f);
    EXPECT_EQ(v[0].u, 0.0f);
    EXPECT_EQ(v[0].v, 0.25f);
    EXPECT_EQ(v[1].x, 8.5f);
    EXPECT_EQ(v[1].u, 1.0f);
    EXPECT_EQ(v[1].v, 0.25f);
    EXPECT_EQ(v[2].y, 4.5f);
    EXPECT_EQ(v[2].u, 0.0f);
    EXPECT_EQ(v[2].v, 0.75f);
    EXPECT_EQ(v[3].x, 8.5f);
    EXPECT_EQ(v[3].y, 4.5f);
    EXPECT_EQ(v[3].u, 1.0f);
    EXPECT_EQ(v[3].v, 0.75f);
}

// MA 0x000481e0: the textured rectangle's corners (integers less 0.5).
TEST(Sprite2D, TexturedRectVertices) {
    const std::int32_t rect[4] = {2, 3, 4, 5};
    const auto v = texturedRectVertices(0.1f, 0.2f, 0.3f, 0.4f, rect, 0x80ffffffu, 0.0f);
    EXPECT_EQ(v[0].x, 1.5f);
    EXPECT_EQ(v[0].y, 2.5f);
    EXPECT_EQ(v[1].x, 5.5f);
    EXPECT_EQ(v[1].y, 2.5f);
    EXPECT_EQ(v[2].x, 1.5f);
    EXPECT_EQ(v[2].y, 7.5f);
    EXPECT_EQ(v[3].x, 5.5f);
    EXPECT_EQ(v[3].y, 7.5f);
    EXPECT_EQ(v[3].u, 0.3f);
    EXPECT_EQ(v[3].v, 0.4f);
}

// MA 0x00047e40: a horizontal line 4 wide is a quad 2 above and below; a
// width below 1 draws nothing.
TEST(Sprite2D, ThickLineVertices) {
    std::array<SpriteVertex, 4> v;
    ASSERT_TRUE(thickLineVertices({0.0f, 10.0f}, {20.0f, 10.0f}, 0xffffffffu, 4, 0.0f, &v));
    EXPECT_EQ(v[0].x, 0.0f);
    EXPECT_EQ(v[0].y, 12.0f);
    EXPECT_EQ(v[1].x, 0.0f);
    EXPECT_EQ(v[1].y, 8.0f);
    EXPECT_EQ(v[2].x, 20.0f);
    EXPECT_EQ(v[2].y, 12.0f);
    EXPECT_EQ(v[3].x, 20.0f);
    EXPECT_EQ(v[3].y, 8.0f);
    ASSERT_TRUE(thickLineVertices({0.0f, 0.0f}, {0.0f, 10.0f}, 0, 2, 0.0f, &v));
    EXPECT_EQ(v[0].x, -1.0f);
    EXPECT_EQ(v[1].x, 1.0f);
    EXPECT_FALSE(thickLineVertices({0.0f, 0.0f}, {1.0f, 1.0f}, 0, 0, 0.0f, &v));
}

// MA 0x000481e0: blend modes 1 and 2 point-filter without z writes; 2 is
// opaque for alpha 0xff; every mode sets shading 1.
TEST(Sprite2D, TexturedRectState) {
    MaterialRenderState own;
    own.bits = 0x2 | MaterialRenderState::kZWrite;
    MaterialRenderState s = texturedRectState(own, 1, 0x80ffffffu);
    EXPECT_EQ(s.bits & 0x3u, 1u);
    EXPECT_EQ(s.bits & 0x100u, 0x100u);
    EXPECT_EQ((s.bits >> 2) & 7u, 1u);
    EXPECT_EQ(s.mask & 0x113u, 0x113u);
    s = texturedRectState(own, 2, 0x80ffffffu);
    EXPECT_EQ((s.bits >> 2) & 7u, 2u);
    EXPECT_EQ(s.bits & MaterialRenderState::kZWrite, 0u);
    s = texturedRectState(own, 2, 0xffffffffu);
    EXPECT_EQ((s.bits >> 2) & 7u, 1u);
    s = texturedRectState(own, 3, 0xffffffffu);
    EXPECT_EQ((s.bits >> 2) & 7u, 3u);
    EXPECT_EQ(s.bits & 0x100u, 0u);
    EXPECT_EQ(s.mask & 0x10u, 0u);
}

// MA 0x00048e00: 20 segments, one more per 10 pixels of radius above 20;
// MA 0x00048810: the points start at the top and the first closes the ring.
TEST(Sprite2D, Circles) {
    EXPECT_EQ(circleSegments(1), 20u);
    EXPECT_EQ(circleSegments(20), 20u);
    EXPECT_EQ(circleSegments(39), 21u);
    EXPECT_EQ(circleSegments(40), 22u);
    EXPECT_EQ(circleSegments(220), 40u);
    const auto points = circlePoints({100.0f, 50.0f}, 10, 4);
    ASSERT_EQ(points.size(), 5u);
    EXPECT_NEAR(points[0].x, 100.0f, 1e-4f);
    EXPECT_NEAR(points[0].y, 60.0f, 1e-4f);
    EXPECT_NEAR(points[1].x, 90.0f, 1e-4f);
    EXPECT_NEAR(points[1].y, 50.0f, 1e-4f);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(points[4].x), std::bit_cast<std::uint32_t>(points[0].x));
    EXPECT_EQ(std::bit_cast<std::uint32_t>(points[4].y), std::bit_cast<std::uint32_t>(points[0].y));
}

// MA 0x00047890: the used meshes, oldest first, go to the back of the free
// list. MA 0x00048960 FlushAll does it for the four layers.
TEST(Sprite2D, LayerFlush) {
    Sprite2DLayer layer(4, nullptr);
    auto* a = reinterpret_cast<mgMesh*>(0x10);
    auto* b = reinterpret_cast<mgMesh*>(0x20);
    auto* c = reinterpret_cast<mgMesh*>(0x30);
    layer.freeMeshes() = {a};
    layer.usedMeshes() = {b, c};
    layer.flush();
    EXPECT_EQ(layer.usedMeshes().size(), 0u);
    ASSERT_EQ(layer.freeMeshes().size(), 3u);
    EXPECT_EQ(layer.freeMeshes()[1], b);
    EXPECT_EQ(layer.freeMeshes()[2], c);
}

// MA 0x00048a20, 0x00048bf0, 0x00048e50: the constructor sets the
// singleton; attaches are counted, the last detach deletes it.
TEST(Sprite2D, AttachAndDetach) {
    auto* manager = new Sprite2DMgr();
    EXPECT_EQ(Sprite2DMgr::current(), manager);
    EXPECT_EQ(manager->layer(0).capacity(), 16);
    EXPECT_EQ(manager->layer(1).capacity(), 500);
    EXPECT_EQ(manager->layer(2).capacity(), 16);
    EXPECT_EQ(manager->layer(3).capacity(), 16);
    EXPECT_EQ(manager->z(), 0.0f);
    EXPECT_TRUE(manager->attach(nullptr));
    EXPECT_TRUE(manager->attach(nullptr));
    EXPECT_EQ(manager->attachCount(), 2);
    EXPECT_FALSE(manager->detach());
    EXPECT_EQ(Sprite2DMgr::current(), manager);
    EXPECT_TRUE(manager->detach());
    EXPECT_EQ(Sprite2DMgr::current(), nullptr);
}

// With the pools pending nothing is drawn, and nothing breaks.
TEST(Sprite2D, DrawsNothingWhilePending) {
    Sprite2DMgr manager;
    const std::int32_t rect[4] = {0, 0, 10, 10};
    EXPECT_FALSE(manager.drawRect(rect, {0, 0, 0, 0xff}, nullptr));
    EXPECT_FALSE(manager.drawThickLine({0, 0}, {5, 5}, {0, 0, 0, 0xff}, 2));
    EXPECT_FALSE(manager.drawLine({0, 0}, {5, 5}, {0, 0, 0, 0xff}));
    EXPECT_FALSE(manager.drawFrame(rect, {0, 0, 0, 0xff}));
    EXPECT_TRUE(manager.drawThickFrame(rect, {0, 0, 0, 0xff}, 2));
    EXPECT_FALSE(manager.drawCircle({5, 5}, 4, {0, 0, 0, 0xff}));
    EXPECT_FALSE(manager.drawCircle({5, 5}, 0, {0, 0, 0, 0xff}));
    EXPECT_FALSE(manager.drawPolyline(nullptr, 1, {0, 0, 0, 0xff}));
    manager.flushAll();
}
