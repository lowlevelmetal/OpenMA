// Unit G09: the decals, their mesh pool and the decal manager without game
// data or a renderer: the corner, bound and UV arithmetic, the pool's
// buckets, the manager's list and Stamp's early exits. Each test names the
// original function whose rule it checks.
#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/moe/MoeEntity.h"
#include "game/fx/Decal.h"
#include "game/fx/DecalMeshPool.h"
#include "game/fx/DecalMgr.h"

#include <gtest/gtest.h>

#include <bit>
#include <cmath>
#include <cstring>
#include <limits>
#include <vector>

using namespace ma;
using namespace ma::game;

namespace {

// A decal that counts its deletions (the list owns its decals).
struct CountingDecal final : Decal {
    explicit CountingDecal(int* deleted) : m_deleted(deleted) {}
    ~CountingDecal() override { ++*m_deleted; }
    int* m_deleted;
};

// The manager made for one test and deleted after it.
struct ManagerScope {
    ManagerScope() {
        delete DecalMgr::instance();
        mgr = DecalMgr::get();
    }
    ~ManagerScope() { delete DecalMgr::instance(); }
    DecalMgr* mgr = nullptr;
};

} // namespace

// MA 0x00196aa0 Vector2::Normalize: float(x*x + y*y) to SqrtClamped; each
// component times 1/len unrounded; at or below 1e-6 both become 0 (times 0).
TEST(Decals, Vector2NormalizeRule) {
    Vec2 v{3.0f, 4.0f};
    EXPECT_DOUBLE_EQ(v.normalize(), 5.0);
    EXPECT_FLOAT_EQ(v.x, 0.6f);
    EXPECT_FLOAT_EQ(v.y, 0.8f);
    Vec2 tiny{1e-7f, -1e-7f};
    tiny.normalize();
    EXPECT_EQ(std::bit_cast<std::uint32_t>(tiny.x), 0u);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(tiny.y), 0x80000000u); // -1e-7 * 0 is -0
    Vec2 odd{0.1f, 0.7f};
    const auto s = static_cast<float>(static_cast<X87>(0.1f) * 0.1f + static_cast<X87>(0.7f) * 0.7f);
    const X87 len = math::sqrtClamped(s);
    const X87 len2 = odd.normalize();
    EXPECT_EQ(len2, len);
    EXPECT_EQ(odd.x, static_cast<float>((1.0 / len) * 0.1f));
    EXPECT_EQ(odd.y, static_cast<float>((1.0 / len) * 0.7f));
}

// MA 0x00196b00 TerrainDecal::ComputeCorners: (-s, 0, s), (s, 0, s),
// (s, 0, -s), (-s, 0, -s) turned about Y with x' = c x + s z, z' = c z - s x.
TEST(Decals, ComputeCornersTurnsTheSquare) {
    Vec3 c[4];
    TerrainDecal::computeCorners(2.0f, 0.0f, c);
    EXPECT_EQ(c[0], (Vec3{-2.0f, 0.0f, 2.0f}));
    EXPECT_EQ(c[1], (Vec3{2.0f, 0.0f, 2.0f}));
    EXPECT_EQ(c[2], (Vec3{2.0f, 0.0f, -2.0f}));
    EXPECT_EQ(c[3], (Vec3{-2.0f, 0.0f, -2.0f}));

    const float angle = 0.7f;
    TerrainDecal::computeCorners(3.5f, angle, c);
    float s = 0.0f;
    float co = 0.0f;
    math::sinCos(angle, &s, &co);
    const Vec3 square[4] = {{-3.5f, 0, 3.5f}, {3.5f, 0, 3.5f}, {3.5f, 0, -3.5f}, {-3.5f, 0, -3.5f}};
    for (int i = 0; i < 4; ++i) {
        const auto x =
            static_cast<float>(static_cast<X87>(co) * square[i].x + static_cast<X87>(s) * square[i].z);
        const auto z =
            static_cast<float>(static_cast<X87>(co) * square[i].z - static_cast<X87>(s) * square[i].x);
        EXPECT_EQ(c[i].x, x) << i;
        EXPECT_EQ(c[i].y, 0.0f) << i;
        EXPECT_EQ(c[i].z, z) << i;
    }
}

// MA 0x00196c70 TerrainDecal::ComputeBounds: the corners at the position;
// y from the first corner; a NaN corner never replaces a bound.
TEST(Decals, ComputeBoundsTakesTheCornersExtent) {
    Vec3 c[4];
    TerrainDecal::computeCorners(1.0f, 0.0f, c);
    Vec3 min;
    Vec3 max;
    TerrainDecal::computeBounds(Vec3{10.0f, 5.0f, -3.0f}, c, min, max);
    EXPECT_EQ(min, (Vec3{9.0f, 5.0f, -4.0f}));
    EXPECT_EQ(max, (Vec3{11.0f, 5.0f, -2.0f}));

    c[1].x = std::numeric_limits<float>::quiet_NaN();
    c[2].z = std::numeric_limits<float>::quiet_NaN();
    TerrainDecal::computeBounds(Vec3{}, c, min, max);
    EXPECT_FALSE(std::isnan(min.x));
    EXPECT_FALSE(std::isnan(max.x));
    EXPECT_FALSE(std::isnan(min.z));
    EXPECT_FALSE(std::isnan(max.z));
}

// MA 0x00196e70: (x, z) from the origin projected on the normalized axes and
// divided by their lengths: the square's corners get UVs 0 and 1.
TEST(Decals, ProjectUVsMapsTheSquare) {
    Vec3 c[4];
    TerrainDecal::computeCorners(4.0f, 0.3f, c);
    struct Vertex {
        float p[3];
        float n[3];
        float uv[2];
    };
    std::vector<Vertex> v(4);
    for (int i = 0; i < 4; ++i) {
        v[static_cast<std::size_t>(i)].p[0] = c[i].x;
        v[static_cast<std::size_t>(i)].p[2] = c[i].z;
    }
    const Vec2 origin{c[0].x, c[0].z};
    const Vec2 u{c[1].x - c[0].x, c[1].z - c[0].z};
    const Vec2 w{c[3].x - c[0].x, c[3].z - c[0].z};
    auto* bytes = reinterpret_cast<std::byte*>(v.data());
    TerrainDecal::projectUVs(origin, u, w, 4, sizeof(Vertex), bytes, bytes + 0x18);
    EXPECT_NEAR(v[0].uv[0], 0.0f, 1e-6f);
    EXPECT_NEAR(v[0].uv[1], 0.0f, 1e-6f);
    EXPECT_NEAR(v[1].uv[0], 1.0f, 1e-6f);
    EXPECT_NEAR(v[1].uv[1], 0.0f, 1e-6f);
    EXPECT_NEAR(v[2].uv[0], 1.0f, 1e-6f);
    EXPECT_NEAR(v[2].uv[1], 1.0f, 1e-6f);
    EXPECT_NEAR(v[3].uv[0], 0.0f, 1e-6f);
    EXPECT_NEAR(v[3].uv[1], 1.0f, 1e-6f);
    // The positions are untouched.
    EXPECT_EQ(v[2].p[0], c[2].x);
}

// MA 0x00196350 SurfaceDecal::BuildOrientation: -Z turned onto the normal,
// rolled about Z, at the point.
TEST(Decals, BuildOrientationFacesTheNormal) {
    const Vec3 point{1.0f, 2.0f, 3.0f};
    const Mat44 flat = SurfaceDecal::buildOrientation(point, Vec3{0.0f, 2.0f, 0.0f}, 0.0f);
    Vec3 axis{0.0f, 0.0f, -1.0f};
    flat.rotateInPlace(axis);
    EXPECT_NEAR(axis.x, 0.0f, 1e-6f);
    EXPECT_NEAR(axis.y, 1.0f, 1e-6f);
    EXPECT_NEAR(axis.z, 0.0f, 1e-6f);
    EXPECT_EQ(flat.row(3), point);
    EXPECT_EQ(flat.m[3][3], 1.0f);
    // The roll leaves the normal alone.
    const Mat44 rolled = SurfaceDecal::buildOrientation(point, Vec3{0.0f, 1.0f, 0.0f}, 1.0f);
    Vec3 axis2{0.0f, 0.0f, -1.0f};
    rolled.rotateInPlace(axis2);
    EXPECT_NEAR(axis2.y, 1.0f, 1e-6f);
}

// MA 0x00195f00, MA 0x001953c0: the four buckets and the first that fits.
TEST(Decals, MeshPoolBuckets) {
    DecalMeshPool pool;
    ASSERT_EQ(pool.bucketCount(), 4u);
    const std::int32_t sizes[4][2] = {{16, 32}, {32, 64}, {64, 128}, {128, 256}};
    for (std::size_t i = 0; i < 4; ++i) {
        EXPECT_EQ(pool.bucketVertices(i), sizes[i][0]);
        EXPECT_EQ(pool.bucketIndices(i), sizes[i][1]);
    }
    EXPECT_EQ(pool.findBucket(16, 32), 0);
    EXPECT_EQ(pool.findBucket(17, 10), 1);
    EXPECT_EQ(pool.findBucket(10, 100), 2);
    EXPECT_EQ(pool.findBucket(128, 256), 3);
    EXPECT_EQ(pool.findBucket(129, 1), -1);
    EXPECT_EQ(pool.findBucket(1, 257), -1);
    // Without a renderer nothing is made and nothing is pooled.
    EXPECT_EQ(pool.acquireQuad(), nullptr);
    EXPECT_TRUE(pool.releaseQuad(nullptr));
    EXPECT_TRUE(pool.releaseGrid(nullptr));
    EXPECT_EQ(pool.freeQuads(), 0u);
}

// MA 0x000cc060 DecalMgr::Get, MA 0x00182620, MA 0x00182520: one manager,
// enabled, 64 decals, publishing its pool; gone after its destructor.
TEST(Decals, ManagerSingleton) {
    delete DecalMgr::instance(); // one another test of this process left
    ASSERT_EQ(DecalMgr::instance(), nullptr);
    {
        ManagerScope scope;
        EXPECT_EQ(DecalMgr::get(), scope.mgr);
        EXPECT_TRUE(scope.mgr->enabled());
        EXPECT_EQ(scope.mgr->maxDecals(), 64);
        EXPECT_EQ(decalMeshPool(), &scope.mgr->meshPool());
    }
    EXPECT_EQ(DecalMgr::instance(), nullptr);
    EXPECT_EQ(decalMeshPool(), nullptr);
}

// MA 0x00182580 DecalMgr::Add, MA 0x00182470 DecalMgr::DeleteAll: the oldest
// is deleted when the list is full; DeleteAll deletes every one.
TEST(Decals, ManagerListKeepsTheNewest) {
    ManagerScope scope;
    int deleted = 0;
    scope.mgr->setMaxDecals(3);
    std::vector<Decal*> made;
    for (int i = 0; i < 5; ++i) {
        made.push_back(new CountingDecal(&deleted));
        EXPECT_TRUE(scope.mgr->add(made.back()));
    }
    EXPECT_EQ(deleted, 2);
    ASSERT_EQ(scope.mgr->count(), 3u);
    EXPECT_EQ(scope.mgr->decals().front(), made[2]);
    EXPECT_EQ(scope.mgr->decals().back(), made[4]);
    EXPECT_TRUE(scope.mgr->add(nullptr)); // a null decal is kept too
    EXPECT_EQ(deleted, 3);
    scope.mgr->deleteAll();
    EXPECT_EQ(deleted, 5);
    EXPECT_EQ(scope.mgr->count(), 0u);
}

// MA 0x00182ae0 DecalMgr::Stamp: nothing while disabled, for a size above
// 1000, or on an entity that is neither the terrain nor an executing road or
// corporal; MA 0x001826b0: no surface decal in conforming mode.
TEST(Decals, StampEarlyExits) {
    ManagerScope scope;
    Ray ray;
    ray.set(Vec3{0.0f, 10.0f, 0.0f}, Vec3{0.0f, -1.0f, 0.0f});
    engine::MoeEntity entity;
    scope.mgr->setEnabled(false);
    EXPECT_EQ(scope.mgr->stamp(ray, &entity, nullptr, 1.0f, 0.0f, false), nullptr);
    scope.mgr->setEnabled(true);
    EXPECT_EQ(scope.mgr->stamp(ray, &entity, nullptr, 1001.0f, 0.0f, false), nullptr);
    EXPECT_EQ(scope.mgr->stamp(ray, &entity, nullptr, 1.0f, 0.0f, false), nullptr);
    EXPECT_FALSE(scope.mgr->stampManaged(ray, &entity, nullptr, 1.0f, 0.0f));
    EXPECT_EQ(scope.mgr->stampConforming(ray, &entity, nullptr, 1.0f, 0.0f), nullptr);
    EXPECT_EQ(scope.mgr->createSurfaceDecal(Vec3{}, Vec3{0, 1, 0}, nullptr, nullptr, 1.0f, 0.0f, true),
              nullptr);
    EXPECT_EQ(scope.mgr->stampOnNode(ray, nullptr, nullptr, 1.0f, 0.0f, true), nullptr);
    EXPECT_EQ(scope.mgr->count(), 0u);
}
