// Unit E08: the scene's query objects, the ray query (nearest hit and every
// hit) and the node-against-node collision query, on scene nodes with unit
// E18's volumes filed in the list database (docs/parity/E08-scene-rendering.md).
// Each test names the original function whose rule it checks.
#include "core/Math.h"
#include "engine/scene/SceneNode.h"
#include "engine/scene/SceneQueries.h"
#include "engine/scene/SceneQuery.h"
#include "engine/spatial/BoundingVolume.h"
#include "engine/spatial/DummySDS.h"

#include <gtest/gtest.h>

#include <cmath>
#include <list>
#include <memory>
#include <vector>

using namespace ma;
using namespace ma::engine;
using namespace ma::engine::node_flags;

namespace {

// A node at `position` with a sphere volume of `radius` around its origin,
// its world matrix and bounds computed.
SceneNode* sphereNode(const Vec3& position, float radius) {
    auto* node = new SceneNode();
    node->setBoundingVolume(std::make_unique<SphereVolume>(Sphere{Vec3{0, 0, 0}, radius}), false);
    node->setPosition(position);
    node->updateTransforms(true);
    return node;
}

void file(DummySDS& sds, SceneNode* node) {
    node->setSdsHandle(sds.insert(node, node->worldSphere().center, node->worldSphere().radius, kSdsStatic));
}

struct RejectNode final : SceneQueryFilter {
    SceneNode* rejected = nullptr;
    int asked = 0;
    bool accept(SceneNode* node) override {
        ++asked;
        return node != rejected;
    }
};

} // namespace

// MA 0x00051f70 SceneQuery::InitRay, 0x00051fb0 SceneQuery::InitRayFiltered
TEST(SceneQueryInit, InitRayMakesANearestHitQueryOfType2) {
    SceneQuery query;
    query.type = 3;
    query.findNearest = 0;
    query.wantDetails = true;
    query.collidablesOnly = false;
    Ray ray;
    ray.origin = {1, 2, 3};
    ray.dir = {0, 0, 2}; // copied as it is
    query.initRay(ray, 50.0f);
    EXPECT_EQ(query.type, 2);
    EXPECT_EQ(query.origin, (Vec3{1, 2, 3}));
    EXPECT_EQ(query.dir, (Vec3{0, 0, 2}));
    EXPECT_EQ(query.length, 50.0f);
    EXPECT_EQ(query.findNearest, 1);
    EXPECT_EQ(query.exclude, nullptr);
    EXPECT_FALSE(query.wantDetails);
    EXPECT_EQ(query.filter, nullptr);
    EXPECT_TRUE(query.collidablesOnly);
    RejectNode filter;
    query.initRayFiltered(ray, 7.0f, &filter);
    EXPECT_EQ(query.filter, &filter);
    EXPECT_EQ(query.length, 7.0f);
}

// MA 0x00051cf0 SceneRayQuery::Run: the nearest hit over the database's
// candidates, each shortening the ray; the first hit when the query does not
// look for the nearest; exclusion and the filter.
TEST(SceneRayQuery, RunFindsTheNearestHitAlongTheRay) {
    DummySDS sds;
    SceneNode* far = sphereNode({0, 0, 30}, 1.0f);
    SceneNode* mid = sphereNode({0, 0, 20}, 1.0f);
    SceneNode* near = sphereNode({0, 0, 10}, 1.0f);
    SceneNode* aside = sphereNode({50, 0, 10}, 1.0f);
    for (SceneNode* n : {far, mid, near, aside})
        file(sds, n);
    SceneRayQuery rays(&sds, nullptr);
    SceneQuery query;
    const Vec3 ray[2] = {{0, 0, 0}, {0, 0, 1}};
    query.initRay(ray, 100.0f);
    SceneQueryResult result;
    ASSERT_TRUE(rays.run(query, result));
    EXPECT_EQ(result.leaf, near);
    EXPECT_EQ(result.node, near);
    EXPECT_EQ(result.distance, 9.0f);
    EXPECT_EQ(result.type, 2);
    // The first hit in the database's order.
    query.findNearest = 0;
    result = {};
    ASSERT_TRUE(rays.run(query, result));
    EXPECT_EQ(result.leaf, far);
    EXPECT_EQ(result.distance, 29.0f);
    // Exclusion and the filter.
    query.findNearest = 1;
    query.exclude = near;
    result = {};
    ASSERT_TRUE(rays.run(query, result));
    EXPECT_EQ(result.leaf, mid);
    RejectNode filter;
    filter.rejected = mid;
    query.filter = &filter;
    result = {};
    ASSERT_TRUE(rays.run(query, result));
    EXPECT_EQ(result.leaf, far);
    EXPECT_EQ(filter.asked, 3) << "every candidate but the excluded one";
    // Too short.
    query.exclude = nullptr;
    query.filter = nullptr;
    query.length = 5.0f;
    result = {};
    EXPECT_FALSE(rays.run(query, result));
    EXPECT_EQ(result.type, 0) << "the type is set on a hit only";
    for (SceneNode* n : {far, mid, near, aside})
        n->destroyTree();
}

// MA 0x00051ec0 (every hit), MA 0x00051e60 (the insertion by distance)
TEST(SceneRayQuery, RunAllCollectsEveryHitByDistance) {
    DummySDS sds;
    SceneNode* far = sphereNode({0, 0, 30}, 1.0f);
    SceneNode* near = sphereNode({0, 0, 10}, 1.0f);
    SceneNode* twin = sphereNode({0, 0, 10}, 1.0f);
    for (SceneNode* n : {far, near, twin})
        file(sds, n);
    SceneRayQuery rays(&sds, nullptr);
    SceneQuery query;
    const Vec3 ray[2] = {{0, 0, 0}, {0, 0, 1}};
    query.initRay(ray, 100.0f);
    std::list<SceneQueryResult> hits;
    ASSERT_TRUE(rays.runAll(query, hits));
    ASSERT_EQ(hits.size(), 3u);
    auto it = hits.begin();
    EXPECT_EQ(it->leaf, twin) << "a hit at the same distance goes before the earlier one";
    EXPECT_EQ((++it)->leaf, near);
    EXPECT_EQ((++it)->leaf, far);
    EXPECT_EQ(it->distance, 29.0f) << "the ray is never shortened";
    for (SceneNode* n : {far, near, twin})
        n->destroyTree();
}

TEST(SceneRayQuery, InsertByDistanceKeepsTheListSorted) {
    std::list<SceneQueryResult> results;
    auto add = [&](float d, int tag) {
        SceneQueryResult r;
        r.distance = d;
        r.type = tag;
        SceneRayQuery::insertByDistance(r, results);
    };
    add(3, 1);
    add(1, 2);
    add(2, 3);
    add(2, 4);
    add(std::nanf(""), 5);
    std::vector<int> tags;
    for (const SceneQueryResult& r : results)
        tags.push_back(r.type);
    EXPECT_EQ(tags, (std::vector<int>{2, 4, 3, 1, 5})) << "ties first, a NaN at the end";
}

// MA 0x00051bb0 with type 0 (MA 0x00051740): the bounding spheres; the hit
// records the request's nodes and, when contacts are wanted, B to A.
TEST(SceneCollisionQuery, TypeZeroTestsTheBoundingSpheres) {
    SceneNode* a = sphereNode({0, 0, 0}, 2.0f);
    SceneNode* b = sphereNode({3, 0, 0}, 2.0f);
    SceneCollisionQuery collisions(nullptr, nullptr);
    SceneCollisionRequest request;
    request.type = 0;
    request.nodeA = a;
    request.nodeB = b;
    std::vector<SceneCollisionHit> hits;
    EXPECT_EQ(collisions.queryPair(request, hits), 1);
    ASSERT_EQ(hits.size(), 1u);
    EXPECT_EQ(hits[0].topA, a);
    EXPECT_EQ(hits[0].nodeA, a);
    EXPECT_EQ(hits[0].topB, b);
    EXPECT_EQ(hits[0].nodeB, b);
    EXPECT_EQ(hits[0].direction, (Vec3{0, 0, 0})) << "no contacts asked for";
    request.wantContacts = true;
    hits.clear();
    EXPECT_EQ(collisions.queryPair(request, hits), 1);
    ASSERT_EQ(hits.size(), 1u);
    EXPECT_EQ(hits[0].direction, (Vec3{-3, 0, 0}));
    // Apart, or without bit 3 on either side: nothing.
    b->setPosition({5, 0, 0});
    b->updateTransforms(true);
    EXPECT_EQ(collisions.queryPair(request, hits), 0);
    b->setPosition({3, 0, 0});
    b->updateTransforms(true);
    b->setFlags(b->flags() & ~kCollidableChildren);
    EXPECT_EQ(collisions.queryPair(request, hits), 0);
    // An unknown type tests nothing.
    b->setFlags(b->flags() | kCollidableChildren);
    request.type = 3;
    EXPECT_EQ(collisions.queryPair(request, hits), 0);
    a->destroyTree();
    b->destroyTree();
}

// MA 0x000519e0 down to MA 0x00051820: a tree whose node has no volume of
// its own is descended into; the leaves test their volumes and record one
// hit per contact, with the volume the contact names.
TEST(SceneCollisionQuery, TypesOneAndTwoWalkTheTreesToTheVolumes) {
    // A: a group node (no volume of its own) at the origin with two children.
    auto* a = new SceneNode();
    SceneNode* left = sphereNode({-4, 0, 0}, 1.0f);
    SceneNode* right = sphereNode({4, 0, 0}, 1.0f);
    a->addChild(left);
    a->addChild(right);
    a->setBoundingVolume(std::make_unique<SphereVolume>(Sphere{Vec3{0, 0, 0}, 6.0f}), false);
    a->clearBoundingVolume(); // no own volume: its children's bounds only
    a->updateTransforms(true);
    ASSERT_NE(a->flags() & kNoVolume, 0u);
    SceneNode* b = sphereNode({5.5f, 0, 0}, 1.0f);
    SceneCollisionQuery collisions(nullptr, nullptr);
    SceneCollisionRequest request;
    request.type = 1;
    request.nodeA = a;
    request.nodeB = b;
    request.wantContacts = true;
    std::vector<SceneCollisionHit> hits;
    EXPECT_EQ(collisions.queryPair(request, hits), 1);
    ASSERT_EQ(hits.size(), 1u);
    EXPECT_EQ(hits[0].topA, a);
    EXPECT_EQ(hits[0].nodeA, right);
    EXPECT_EQ(hits[0].nodeB, b);
    EXPECT_EQ(hits[0].volumeA, nullptr);
    EXPECT_EQ(hits[0].volumeB, b->volume()) << "the contact's volume";
    // findAll: both children against a node touching both.
    SceneNode* wide = sphereNode({0, 0, 0}, 3.5f);
    request.nodeB = wide;
    request.findAll = 0;
    hits.clear();
    EXPECT_EQ(collisions.queryPair(request, hits), 1) << "the first hit ends the walk";
    request.findAll = 1;
    hits.clear();
    EXPECT_EQ(collisions.queryPair(request, hits), 2);
    ASSERT_EQ(hits.size(), 2u);
    EXPECT_EQ(hits[0].nodeA, left);
    EXPECT_EQ(hits[1].nodeA, right);
    a->destroyTree();
    b->destroyTree();
    wide->destroyTree();
}

// MA 0x00051c00: the node against the nodes the database gives for its
// handle (the node itself left out), each as nodeB.
TEST(SceneCollisionQuery, NearbyTestsTheDatabasesCandidates) {
    DummySDS sds;
    SceneNode* a = sphereNode({0, 0, 0}, 2.0f);
    SceneNode* touching = sphereNode({3, 0, 0}, 2.0f);
    SceneNode* apart = sphereNode({30, 0, 0}, 2.0f);
    SceneNode* alsoTouching = sphereNode({0, 3, 0}, 2.0f);
    for (SceneNode* n : {a, touching, apart, alsoTouching})
        file(sds, n);
    SceneCollisionQuery collisions(&sds, nullptr);
    SceneCollisionRequest request;
    request.type = 0;
    request.nodeA = a;
    std::vector<SceneCollisionHit> hits;
    EXPECT_EQ(collisions.queryNearby(request, hits), 2);
    ASSERT_EQ(hits.size(), 2u);
    EXPECT_EQ(hits[0].nodeB, touching);
    EXPECT_EQ(hits[0].topB, touching);
    EXPECT_EQ(hits[1].nodeB, alsoTouching);
    // A node without collidable children asks nothing.
    a->setFlags(a->flags() & ~kCollidableChildren);
    EXPECT_EQ(collisions.queryNearby(request, hits), 0);
    for (SceneNode* n : {a, touching, apart, alsoTouching})
        n->destroyTree();
}
