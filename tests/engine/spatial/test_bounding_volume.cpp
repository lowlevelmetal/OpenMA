// The scene's bounding volumes (engine/spatial/BoundingVolume.h): spheres,
// oriented boxes and compounds, their world spheres, the volume tests and
// their contacts, the ray tests and the clones (MA 0x001f8680-0x001fb720).
#include "core/Scalar.h"
#include "engine/spatial/BoundingVolume.h"

#include <gtest/gtest.h>

#include <memory>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

Sphere sphereAt(Vec3 c, float r) {
    Sphere s;
    s.set(c, r);
    return s;
}

Mat44 translation(float x, float y, float z) {
    Mat44 m;
    m.m[3][0] = x;
    m.m[3][1] = y;
    m.m[3][2] = z;
    return m;
}

Ray makeRay(Vec3 o, Vec3 d) {
    Ray r;
    r.set(o, d);
    return r;
}

Obb boxAt(Vec3 c, float e0, float e1, float e2) {
    Obb b;
    b.setAxisAligned(c, e0, e1, e2);
    return b;
}

} // namespace

// MA 0x001fa8d0, 0x001fa7c0, 0x001fa740: the default sphere, the world copy,
// the transform (no scale on the radius).
TEST(SpatialVolume, SphereVolume) {
    const SphereVolume empty;
    EXPECT_EQ(empty.bounds().center, Vec3(0, 0, 0));
    EXPECT_EQ(empty.bounds().radius, kVolumeMinRadius);
    EXPECT_EQ(empty.kind(), VolumeKind::Sphere);

    SphereVolume v(sphereAt({1, 0, 0}, 2.0f));
    Mat44 m = translation(10, 0, 0);
    m.m[0][0] = 3.0f; // a scale the radius ignores
    v.transform(m);
    EXPECT_EQ(v.bounds().center, Vec3(13, 0, 0));
    EXPECT_EQ(v.bounds().radius, 2.0f);
    EXPECT_EQ(v.local().center, Vec3(1, 0, 0));
}

// MA 0x001fb320, 0x001fb2d0: the box's sphere is FastLength3 of the extents.
TEST(SpatialVolume, ObbVolumeSphere) {
    OBBVolume v(boxAt({0, 0, 0}, 1, 2, 3));
    EXPECT_EQ(v.kind(), VolumeKind::Obb);
    EXPECT_EQ(v.bounds().radius, static_cast<float>(math::fastLength3(1, 2, 3)));
    v.transform(translation(0, 5, 0));
    EXPECT_EQ(v.world().center, Vec3(0, 5, 0));
    EXPECT_EQ(v.local().center, Vec3(0, 0, 0));
    EXPECT_EQ(v.bounds().center, Vec3(0, 5, 0));
}

// MA 0x001f8a80, 0x001f8bd0, 0x001f8860, 0x001f8690: the compound's sphere.
TEST(SpatialVolume, CompoundSphere) {
    CompoundVolume c;
    EXPECT_EQ(c.kind(), VolumeKind::Compound);
    EXPECT_EQ(c.bounds().center, Vec3(0, 0, 0));
    EXPECT_EQ(c.bounds().radius, kVolumeMinRadius);
    EXPECT_EQ(c.part(0), nullptr);

    c.add(std::make_unique<SphereVolume>(sphereAt({10, 0, 0}, 1.0f)));
    c.add(std::make_unique<SphereVolume>(sphereAt({12, 0, 0}, 1.0f)));
    EXPECT_EQ(c.partCount(), 2);
    // Add merged the parts into the empty sphere at the origin.
    EXPECT_GT(c.bounds().radius, 6.0f);

    // Transform and UpdateBounds start from the first part instead.
    c.transform(Mat44::identity());
    EXPECT_EQ(c.bounds().center, Vec3(11, 0, 0));
    EXPECT_EQ(c.bounds().radius, 2.0f);
    c.updateBounds();
    EXPECT_EQ(c.bounds().center, Vec3(11, 0, 0));

    // An empty compound moves its little sphere with the matrix.
    CompoundVolume none;
    none.transform(translation(1, 2, 3));
    EXPECT_EQ(none.bounds().center, Vec3(1, 2, 3));
    EXPECT_EQ(none.bounds().radius, kVolumeMinRadius);
}

// MA 0x001f8c30: the clone's sphere grows from the empty compound's.
TEST(SpatialVolume, CompoundCloneKeepsTheOrigin) {
    CompoundVolume c;
    c.add(std::make_unique<SphereVolume>(sphereAt({10, 0, 0}, 1.0f)));
    c.add(std::make_unique<SphereVolume>(sphereAt({12, 0, 0}, 1.0f)));
    c.transform(Mat44::identity());
    const auto copy = c.clone();
    ASSERT_EQ(copy->kind(), VolumeKind::Compound);
    const auto& cc = static_cast<const CompoundVolume&>(*copy);
    EXPECT_EQ(cc.partCount(), 2);
    EXPECT_EQ(cc.part(1)->bounds().center, Vec3(12, 0, 0));
    EXPECT_GT(cc.bounds().radius, c.bounds().radius);
    // The clones of the leaves start from their local shapes.
    const auto box = OBBVolume(boxAt({1, 1, 1}, 1, 1, 1)).clone();
    EXPECT_EQ(static_cast<const OBBVolume&>(*box).world().center, Vec3(1, 1, 1));
}

// MA 0x001fab50: sphere contacts point from the caller to the other volume.
TEST(SpatialVolume, SphereSphereContact) {
    const SphereVolume a(sphereAt({0, 0, 0}, 1.0f));
    const SphereVolume b(sphereAt({1.5f, 0, 0}, 1.0f));
    std::vector<VolumeContact> contacts;
    EXPECT_EQ(a.intersect(b, 1, &contacts, false), 1);
    ASSERT_EQ(contacts.size(), 1u);
    EXPECT_EQ(contacts[0].direction, Vec3(1.5f, 0, 0));
    EXPECT_EQ(contacts[0].volume, &b);
    EXPECT_EQ(a.intersect(SphereVolume(sphereAt({5, 0, 0}, 1.0f)), 1, nullptr, false), 0);
}

// MA 0x001fab50 hands a sphere-box test to the box (flip set), MA 0x001fb4f0
// then names itself with the offset from itself to the sphere.
TEST(SpatialVolume, SphereObbContactIsHandedToTheBox) {
    const SphereVolume s(sphereAt({1.5f, 0, 0}, 1.0f));
    const OBBVolume box(boxAt({0, 0, 0}, 1, 1, 1));
    std::vector<VolumeContact> contacts;
    EXPECT_EQ(s.intersect(box, 1, &contacts, false), 1);
    ASSERT_EQ(contacts.size(), 1u);
    EXPECT_EQ(contacts[0].direction, Vec3(1.5f, 0, 0));
    EXPECT_EQ(contacts[0].volume, &box);
    // From the box's side the offset is reversed: this - other.
    contacts.clear();
    EXPECT_EQ(box.intersect(s, 1, &contacts, false), 1);
    EXPECT_EQ(contacts[0].direction, Vec3(-1.5f, 0, 0));
    EXPECT_EQ(contacts[0].volume, &s);
    // Off the box's edge: the precise test misses (0.72 > 0.64), the box's
    // FastLength3 sphere (1.6278) still meets this one.
    const SphereVolume corner(sphereAt({1.6f, 1.6f, 0}, 0.8f));
    EXPECT_EQ(box.intersect(corner, 1, nullptr, false), 0);
    EXPECT_EQ(box.intersect(corner, 0, nullptr, false), 1);
}

// MA 0x001fb4f0 with two boxes, MA 0x001fae10 for the contact normal.
TEST(SpatialVolume, ObbObbContactNormal) {
    const OBBVolume a(boxAt({0, 0, 0}, 1, 1, 1));
    const OBBVolume b(boxAt({1.5f, 0, 0}, 1, 1, 1));
    std::vector<VolumeContact> contacts;
    EXPECT_EQ(a.intersect(b, 1, &contacts, false), 1);
    ASSERT_EQ(contacts.size(), 1u);
    // b's face towards a's centre: its -x face.
    EXPECT_EQ(contacts[0].direction, Vec3(-1, 0, 0));
    EXPECT_EQ(contacts[0].volume, &b);
    // A point beyond two faces gets the mean of their normals.
    EXPECT_EQ(a.faceNormalToward({3, 3, 0}), Vec3(0.5f, 0.5f, 0));
    // A point inside gets its offset from the centre.
    EXPECT_EQ(a.faceNormalToward({0.5f, 0.25f, 0}), Vec3(0.5f, 0.25f, 0));
    EXPECT_EQ(a.intersect(OBBVolume(boxAt({3, 0, 0}, 1, 1, 1)), 1, nullptr, false), 0);
}

// MA 0x001f8740, 0x001f8790: compounds sum their parts' hits and keep the
// best ray hit.
TEST(SpatialVolume, CompoundTests) {
    CompoundVolume c;
    c.add(std::make_unique<SphereVolume>(sphereAt({0, 0, 10}, 1.0f)));
    c.add(std::make_unique<SphereVolume>(sphereAt({0, 0, 5}, 1.0f)));
    c.transform(Mat44::identity());
    float t = 0.0f;
    Vec3 n;
    EXPECT_EQ(c.intersectRay(makeRay({0, 0, 0}, {0, 0, 1}), &t, &n), 1);
    EXPECT_EQ(t, 4.0f);
    EXPECT_EQ(n, Vec3(0, 0, -1));
    // Starting inside a part wins over nearer entries.
    EXPECT_EQ(c.intersectRay(makeRay({0, 0, 10}, {0, 0, 1}), &t, &n), 2);
    EXPECT_EQ(t, 1.0f);
    EXPECT_EQ(c.intersectRay(makeRay({5, 0, 0}, {0, 0, 1}), &t, &n), 0);

    const SphereVolume probe(sphereAt({0, 0, 7.5f}, 4.0f));
    std::vector<VolumeContact> contacts;
    EXPECT_EQ(c.intersect(probe, 1, &contacts, false), 2);
    EXPECT_EQ(contacts.size(), 2u);
    // A sphere hands itself to the compound (kind 2), which tests each part.
    contacts.clear();
    EXPECT_EQ(probe.intersect(c, 1, &contacts, false), 2);
    ASSERT_EQ(contacts.size(), 2u);
    EXPECT_EQ(contacts[0].volume, c.part(0));
}

// MA 0x001fa7a0: merging another volume's world sphere.
TEST(SpatialVolume, MergeBounds) {
    SphereVolume a(sphereAt({0, 0, 0}, 1.0f));
    const SphereVolume b(sphereAt({10, 0, 0}, 1.0f));
    EXPECT_TRUE(a.mergeBounds(b));
    EXPECT_EQ(a.bounds().center, Vec3(5, 0, 0));
    EXPECT_EQ(a.bounds().radius, 6.0f);
}
