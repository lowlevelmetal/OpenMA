// Unit E04: the 2D layer's meshes and pools (MA 0x00046ce0-0x00047a1c) and
// the rotated rectangle's corners (MA 0x00046f60), against values worked out
// by hand from the listing (docs/parity/E04-textures-meshes.md).
#include "engine/render/RenderStateCache.h"
#include "engine/render/SpriteMeshes.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMesh.h"

#include <gtest/gtest.h>

#include <numbers>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

std::vector<mgMesh*>& made() {
    static std::vector<mgMesh*> meshes;
    return meshes;
}

mgMesh* makeTestMesh() {
    auto* mesh = new IndexedTriangleListMesh(nullptr);
    made().push_back(mesh);
    return mesh;
}

} // namespace

// MA 0x00046f60: (x, y, w, h) = (10, 20, 4, 2): the centre (12, 21), the
// corners (w/2, -h/2), (-w/2, -h/2), (w/2, h/2), (-w/2, h/2) rotated.
TEST(SpriteMeshes, RotatedRectCorners) {
    const std::int32_t rect[4] = {10, 20, 4, 2};
    Vec3 c[4];
    c[0].z = c[1].z = c[2].z = c[3].z = 9.0f;
    rotatedRectCorners(rect, 0.0f, &c[0], &c[1], &c[2], &c[3]);
    EXPECT_EQ(c[0], (Vec3{14.0f, 20.0f, 0.0f}));
    EXPECT_EQ(c[1], (Vec3{10.0f, 20.0f, 0.0f}));
    EXPECT_EQ(c[2], (Vec3{14.0f, 22.0f, 0.0f}));
    EXPECT_EQ(c[3], (Vec3{10.0f, 22.0f, 0.0f}));
    // A quarter turn: (x, y) -> (-y, x) about the centre (the float sine and
    // cosine of pi/2 leave a few ulps).
    rotatedRectCorners(rect, static_cast<float>(std::numbers::pi / 2), &c[0], &c[1], &c[2], &c[3]);
    EXPECT_NEAR(c[0].x, 13.0f, 1e-5);
    EXPECT_NEAR(c[0].y, 23.0f, 1e-5);
    EXPECT_NEAR(c[1].x, 13.0f, 1e-5);
    EXPECT_NEAR(c[1].y, 19.0f, 1e-5);
    EXPECT_NEAR(c[2].x, 11.0f, 1e-5);
    EXPECT_NEAR(c[2].y, 23.0f, 1e-5);
    EXPECT_NEAR(c[3].x, 11.0f, 1e-5);
    EXPECT_NEAR(c[3].y, 19.0f, 1e-5);
    // A negative angle is wrapped into [0, 2pi) first: -pi/2 is 3pi/2.
    rotatedRectCorners(rect, static_cast<float>(-std::numbers::pi / 2), &c[0], &c[1], &c[2], &c[3]);
    EXPECT_NEAR(c[0].x, 11.0f, 1e-5);
    EXPECT_NEAR(c[0].y, 19.0f, 1e-5);
    // An odd width: the centre's x keeps the half unrounded (exact here).
    const std::int32_t odd[4] = {0, 0, 3, 5};
    rotatedRectCorners(odd, 0.0f, &c[0], &c[1], &c[2], &c[3]);
    EXPECT_EQ(c[0], (Vec3{3.0f, 0.0f, 0.0f}));
    EXPECT_EQ(c[3], (Vec3{0.0f, 5.0f, 0.0f}));
}

// MA 0x00047690 (fill), MA 0x000476e0 (acquire: the first ready mesh, a new
// one while fewer than the count are ready), MA 0x00047890 (recycle), MA
// 0x00047970 (release).
TEST(SpriteMeshes, PoolAcquireRecycleRelease) {
    made().clear();
    SpriteMeshPool pool(2, &makeTestMesh);
    pool.fill();
    ASSERT_EQ(pool.ready().size(), 2u);
    mgMesh* first = pool.acquire();
    EXPECT_EQ(first, made()[0]);
    EXPECT_EQ(pool.inUse().size(), 1u);
    EXPECT_EQ(pool.ready().size(), 2u); // a third made
    EXPECT_EQ(made().size(), 3u);
    mgMesh* second = pool.acquire();
    EXPECT_EQ(second, made()[1]);
    pool.recycleAll();
    EXPECT_TRUE(pool.inUse().empty());
    ASSERT_EQ(pool.ready().size(), 4u);
    EXPECT_EQ(pool.ready()[2], first); // oldest first, at the back
    EXPECT_EQ(pool.ready()[3], second);
    for (mgMesh* mesh : made()) {
        mesh->addRef(); // two references: the pool's release leaves one
        mesh->addRef();
    }
    pool.releaseAll();
    EXPECT_TRUE(pool.ready().empty());
    for (mgMesh* mesh : made())
        EXPECT_EQ(mesh->refCount(), 1);
    for (mgMesh* mesh : made())
        mesh->release();
}

// MA 0x000476e0: with 500 meshes in the pool, the oldest in use goes back to
// the ready deque instead of a new one being made (even the mesh just
// handed out).
TEST(SpriteMeshes, PoolCapOfFiveHundred) {
    made().clear();
    SpriteMeshPool pool(501, &makeTestMesh);
    pool.fill();
    mgMesh* mesh = pool.acquire();
    EXPECT_EQ(made().size(), 501u);
    EXPECT_TRUE(pool.inUse().empty());
    ASSERT_EQ(pool.ready().size(), 501u);
    EXPECT_EQ(pool.ready().back(), mesh);
    pool.releaseAll();
}

// The factories need the sprite manager (SpriteBatch::Get, pending): no mesh.
TEST(SpriteMeshes, FactoriesWithoutTheSpriteManager) {
    EXPECT_EQ(createSolidQuadForPool(), nullptr);
    EXPECT_EQ(createSpriteQuadForPool(), nullptr);
    EXPECT_EQ(createLineLoopForPool(), nullptr);
    EXPECT_EQ(createLineForPool(), nullptr);
    EXPECT_EQ(makeSpriteQuadMesh(nullptr), nullptr);
}

// MA 0x00046e20, 0x00047180, 0x00047260, 0x00047350 through a renderer that
// is not initialised: the mesh manager is not there, so no part and no mesh
// is made (the original never runs them before Init).
TEST(SpriteMeshes, MakersWithoutAMeshManager) {
    mgD3DRenderer* renderer = mgD3DRenderer::instance();
    EXPECT_EQ(makeSolidQuadMesh(renderer), nullptr);
    EXPECT_EQ(makeSpritePointMesh(renderer), nullptr);
    EXPECT_EQ(makeSpriteLineMesh(renderer), nullptr);
    EXPECT_EQ(makeSpriteLineLoopMesh(renderer, 40), nullptr);
    delete renderer;
    RenderStateCache::destroyInstance();
}
