// Unit E07: the scene-node base, the subject/observer pair and the root
// (docs/parity/E07-scene.md). Each test names the original function whose
// rule it checks.
#include "core/Math.h"
#include "core/Pending.h"
#include "engine/core/Memory.h"
#include "engine/scene/RootNode.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "engine/scene/SceneQuery.h"
#include "engine/scene/Subject.h"
#include "engine/scene/VolumeHeap.h"
#include "engine/spatial/BoundingVolume.h"
#include "engine/spatial/DummySDS.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;
using namespace ma::engine::node_flags;

namespace {

// Records what it is told.
struct RecordingObserver final : SceneObserver {
    struct Event {
        Subject* subject;
        std::int32_t event;
    };
    std::vector<Event> events;
    bool notify(Subject* subject, std::int32_t event) override {
        events.push_back({subject, event});
        return true;
    }
};

SceneNode* makeNode(std::string_view name) {
    auto* node = new SceneNode();
    node->setName(name);
    return node;
}

void expectMatrixEq(const Mat44& a, const Mat44& b) {
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
            EXPECT_EQ(a.m[r][c], b.m[r][c]) << "row " << r << " column " << c;
}

} // namespace

// MA 0x00203110 Subject::NotifyAll, 0x00035d90 (attach), 0x002031c0 Subject::Detach
TEST(SceneSubject, NotifiesEveryObserverInOrderAndDetachRemovesAllEntries) {
    Subject subject;
    RecordingObserver a, b;
    subject.attachObserver(&a);
    subject.attachObserver(&b);
    subject.attachObserver(&a); // listed twice
    EXPECT_TRUE(subject.notifyObservers(7));
    ASSERT_EQ(a.events.size(), 2u);
    ASSERT_EQ(b.events.size(), 1u);
    EXPECT_EQ(a.events[0].subject, &subject);
    EXPECT_EQ(a.events[0].event, 7);
    subject.detachObserver(&a);
    EXPECT_EQ(subject.observers().size(), 1u);
    subject.notifyObservers(1);
    EXPECT_EQ(a.events.size(), 2u);
    EXPECT_EQ(b.events.size(), 2u);
}

// MA 0x0004e440 SceneNode::SceneNode
TEST(SceneNodeBase, ConstructorDefaults) {
    SceneNode node;
    EXPECT_EQ(node.type(), SceneNodeType::Node);
    EXPECT_EQ(node.flags(), 0x653fu);
    EXPECT_EQ(node.name(), "");
    EXPECT_EQ(node.nameHash(), 0u);
    EXPECT_EQ(node.scale(), (Vec3{1, 1, 1}));
    EXPECT_EQ(node.worldScale(), (Vec3{1, 1, 1}));
    EXPECT_EQ(node.rotation().flags(), 0x203u) << "Transform::SetIdentityEuler";
    expectMatrixEq(node.world(), Mat44::identity());
    EXPECT_EQ(node.volume(), nullptr);
    EXPECT_EQ(node.sdsHandle(), nullptr);
    EXPECT_EQ(node.parent(), nullptr);
    EXPECT_EQ(node.owner(), nullptr);
}

// MA 0x0004cc10 AddChild, 0x0004cc40 Detach, 0x0004e0d0 RemoveChildRaw,
// 0x0004e290 InsertChildRaw
TEST(SceneNodeBase, AddChildMovesTheChildAndMarksDirty) {
    SceneNode* a = makeNode("a");
    SceneNode* b = makeNode("b");
    SceneNode* c = makeNode("c");
    a->updateTransforms(true);
    b->updateTransforms(true);
    ASSERT_EQ(a->flags() & (kLocalDirty | kDescendantDirty), 0u);
    a->addChild(c);
    EXPECT_EQ(c->parent(), a);
    EXPECT_NE(a->flags() & kLocalDirty, 0u) << "AddChild marks the parent dirty";
    b->addChild(c);
    EXPECT_EQ(c->parent(), b);
    EXPECT_TRUE(a->children().empty());
    ASSERT_EQ(b->children().size(), 1u);
    // RemoveChildRaw erases the last entry of the child; a stranger fails.
    b->insertChildRaw(a);
    b->insertChildRaw(c);
    EXPECT_TRUE(b->removeChildRaw(c));
    ASSERT_EQ(b->children().size(), 2u);
    EXPECT_EQ(b->children()[0], c);
    EXPECT_EQ(b->children()[1], a);
    SceneNode stranger;
    EXPECT_FALSE(b->removeChildRaw(&stranger));
    b->removeChildRaw(a);
    EXPECT_TRUE(c->detach());
    EXPECT_EQ(c->parent(), nullptr);
    EXPECT_TRUE(c->detach()) << "no parent: true";
    a->destroyTree();
    b->destroyTree();
    c->destroyTree();
}

// MA 0x0004def0 SceneNode::Unlink, 0x0004de80 UnlinkKeepChildren
TEST(SceneNodeBase, UnlinkHandsTheChildrenToTheParentInOrder) {
    SceneNode* root = makeNode("root");
    SceneNode* mid = makeNode("mid");
    SceneNode* x = makeNode("x");
    SceneNode* y = makeNode("y");
    SceneNode* sibling = makeNode("sibling");
    root->addChild(sibling);
    root->addChild(mid);
    mid->addChild(x);
    mid->addChild(y);
    EXPECT_TRUE(mid->unlink());
    EXPECT_EQ(mid->parent(), nullptr);
    EXPECT_TRUE(mid->children().empty());
    ASSERT_EQ(root->children().size(), 3u);
    EXPECT_EQ(root->children()[0], sibling);
    EXPECT_EQ(root->children()[1], x);
    EXPECT_EQ(root->children()[2], y);
    EXPECT_EQ(x->parent(), root);
    delete mid;
    root->destroyTree();
}

// MA 0x0004e090 SceneNode::DestroyTree, 0x0004e180 SceneNode::~SceneNode
TEST(SceneNodeBase, DestroyTreeDestroysEveryNodeAndTellsTheObservers) {
    RecordingObserver observer;
    SceneNode* root = makeNode("root");
    SceneNode* a = makeNode("a");
    SceneNode* b = makeNode("b");
    SceneNode* c = makeNode("c");
    root->addChild(a);
    root->addChild(b);
    a->addChild(c);
    for (SceneNode* n : {root, a, b, c})
        n->attachObserver(&observer);
    EXPECT_TRUE(root->destroyTree());
    ASSERT_EQ(observer.events.size(), 4u);
    // Depth first, the first child each time: c, a, b, then the root.
    EXPECT_EQ(observer.events[0].subject, static_cast<Subject*>(c));
    EXPECT_EQ(observer.events[1].subject, static_cast<Subject*>(a));
    EXPECT_EQ(observer.events[2].subject, static_cast<Subject*>(b));
    EXPECT_EQ(observer.events[3].subject, static_cast<Subject*>(root));
    for (const auto& e : observer.events)
        EXPECT_EQ(e.event, static_cast<std::int32_t>(SceneEvent::Destroyed));
}

// MA 0x0004c540 SceneNode::MarkDirty
TEST(SceneNodeTransform, MarkDirtyStopsAtTheFirstDirtyAncestor) {
    SceneNode* a = makeNode("a");
    SceneNode* b = makeNode("b");
    SceneNode* c = makeNode("c");
    a->addChild(b);
    b->addChild(c);
    a->updateTransforms(true);
    for (SceneNode* n : {a, b, c})
        ASSERT_EQ(n->flags() & (kLocalDirty | kDescendantDirty), 0u);
    c->setPosition({1, 2, 3});
    EXPECT_NE(c->flags() & kLocalDirty, 0u);
    EXPECT_NE(c->flags() & kTransformSet, 0u);
    EXPECT_NE(b->flags() & kDescendantDirty, 0u);
    EXPECT_NE(a->flags() & kDescendantDirty, 0u);
    // b already dirty below: a second change does not walk further.
    a->setFlags(a->flags() & ~kDescendantDirty);
    c->setFlags(c->flags() & ~kLocalDirty);
    c->markDirty();
    EXPECT_EQ(a->flags() & kDescendantDirty, 0u);
    a->destroyTree();
}

// MA 0x0004c850 SceneNode::SetScale with MA 0x0004c6d0 Vector3::NearlyEqual
TEST(SceneNodeTransform, SetScaleSetsTheUnitScaleBitWithin0_0002) {
    SceneNode node;
    node.setScale({1.0001f, 0.9999f, 1.0f});
    EXPECT_NE(node.flags() & kUnitScale, 0u);
    node.setScale({1.0f, 1.0f, 1.0003f});
    EXPECT_EQ(node.flags() & kUnitScale, 0u);
    node.setScale({1.0f, 1.0f, 1.0f});
    EXPECT_NE(node.flags() & kUnitScale, 0u);
}

// MA 0x0004c910 SceneNode::UpdateTransforms, 0x0004c2b0 UpdateChildren
TEST(SceneNodeTransform, UpdateTransformsRecomputesWhatIsDirtyTopDown) {
    SceneNode* a = makeNode("a");
    SceneNode* b = makeNode("b");
    SceneNode* c = makeNode("c");
    a->addChild(b);
    b->addChild(c);
    SceneMgr::resetStats();
    EXPECT_TRUE(a->updateTransforms(false));
    EXPECT_EQ(SceneNode::stats().recomputed, 3);
    EXPECT_EQ(SceneNode::stats().updated, 3);
    for (SceneNode* n : {a, b, c})
        EXPECT_EQ(n->flags() & (kLocalDirty | kDescendantDirty | kTransformSet), 0u);
    // Nothing dirty: nothing done.
    SceneMgr::resetStats();
    EXPECT_FALSE(a->updateTransforms(false));
    EXPECT_EQ(SceneNode::stats().updated, 0);
    // A dirty middle node recomputes itself and everything below it.
    b->setPosition({0, 1, 0});
    EXPECT_TRUE(a->updateTransforms(false));
    EXPECT_EQ(SceneNode::stats().recomputed, 2);
    EXPECT_EQ(SceneNode::stats().updated, 3);
    EXPECT_EQ(c->worldPosition(), (Vec3{0, 1, 0}));
    a->destroyTree();
}

// MA 0x0004c9d0 SceneNode::ComputeWorldMatrix: world = local x parent
// world, row vectors; the root is left out.
TEST(SceneNodeTransform, ComputeWorldMatrixComposesWithTheParent) {
    SceneNode* parent = makeNode("parent");
    SceneNode* child = makeNode("child");
    parent->addChild(child);
    Transform turn;
    turn.setAxisAngle({0, 1, 0}, kHalfPi);
    parent->setRotation(turn);
    parent->setPosition({10, 0, 0});
    parent->setScale({2, 2, 2});
    child->setPosition({1, 0, 0});
    parent->updateTransforms(false);

    Mat44 local = turn.matrix();
    local.scaleRows({2, 2, 2});
    local.setRow(3, {10, 0, 0});
    expectMatrixEq(parent->world(), local);
    // The child has no rotation and a unit scale: the fast path, its
    // position through the parent's matrix.
    Mat44 expected = parent->world();
    expected.setRow(3, parent->world().transformPoint({1, 0, 0}));
    expectMatrixEq(child->world(), expected);
    EXPECT_EQ(child->worldScale(), (Vec3{2, 2, 2}));

    // With a scale of its own the child takes the general path: local x parent.
    child->setScale({1, 3, 1});
    parent->updateTransforms(false);
    Mat44 childLocal;
    childLocal.scaleRows({1, 3, 1});
    childLocal.setRow(3, {1, 0, 0});
    expectMatrixEq(child->world(), childLocal * parent->world());
    EXPECT_EQ(child->worldScale(), (Vec3{2, 6, 2}));
    parent->destroyTree();
}

// MA 0x00050ee0 RootNode::InsertChildRaw, 0x00050ea0 RemoveChildRaw,
// 0x0004c9d0 (a root parent is skipped)
TEST(SceneRootNode, ChildrenAreInWorldSpaceAndObserved) {
    RecordingObserver observer;
    auto* root = new RootNode(&observer);
    EXPECT_EQ(root->type(), SceneNodeType::Root);
    root->setPosition({100, 0, 0});
    SceneNode* child = makeNode("child");
    child->setPosition({1, 2, 3});
    root->addChild(child);
    // Inserted: brought up to date at once, observed, announced.
    EXPECT_EQ(child->worldPosition(), (Vec3{1, 2, 3}));
    ASSERT_EQ(observer.events.size(), 1u);
    EXPECT_EQ(observer.events[0].subject, static_cast<Subject*>(child));
    EXPECT_EQ(observer.events[0].event, static_cast<std::int32_t>(SceneEvent::Added));
    // A dynamic root child reports its moves.
    child->setDynamic(true);
    child->setPosition({4, 5, 6});
    root->updateRootChildren(false, nullptr);
    ASSERT_EQ(observer.events.size(), 2u);
    EXPECT_EQ(observer.events[1].event, static_cast<std::int32_t>(SceneEvent::Moved));
    EXPECT_EQ(child->worldPosition(), (Vec3{4, 5, 6}));
    // Removed: announced, then no longer observed.
    EXPECT_TRUE(child->detach());
    ASSERT_EQ(observer.events.size(), 3u);
    EXPECT_EQ(observer.events[2].event, static_cast<std::int32_t>(SceneEvent::Removed));
    EXPECT_TRUE(child->observers().empty());
    delete child;
    root->destroyTree();
}

// MA 0x0004d310 Find, 0x0004cc80 FindRecursive, 0x0004d3a0 FindByHash,
// 0x0004e3e0 FindAll, 0x0004e2f0 CollectMatches
TEST(SceneNodeSearch, FindMatchesAsTheOriginalDoes) {
    SceneNode* root = makeNode("Root");
    SceneNode* hip = makeNode("Own_Hip");
    SceneNode* gun = makeNode("gun_left");
    SceneNode* gun2 = makeNode("gun_right");
    root->addChild(hip);
    hip->addChild(gun);
    root->addChild(gun2);
    // Exact: without case.
    EXPECT_EQ(root->find("own_hip", FindMode::Exact, kAllChildren), hip);
    // Substring: the query is lower-cased, the names are not.
    EXPECT_EQ(root->find("GUN", FindMode::Substring, kAllChildren), gun);
    EXPECT_EQ(root->find("hip", FindMode::Substring, kAllChildren), nullptr) << "Own_Hip has a capital H";
    // Hash: the CRC-32 of the name without case.
    EXPECT_EQ(root->find("OWN_HIP", FindMode::Hash, kAllChildren), hip);
    EXPECT_EQ(root->findByHash(gun2->nameHash(), kAllChildren), gun2);
    EXPECT_EQ(root->findByHash(root->nameHash(), kAllChildren), root);
    std::vector<SceneNode*> found;
    EXPECT_EQ(root->findAll("GUN_", found, kAllChildren, FindMode::Substring), 2);
    ASSERT_EQ(found.size(), 2u);
    EXPECT_EQ(found[0], gun);
    EXPECT_EQ(found[1], gun2);
    // FindAll's exact match is case-sensitive against the lower-cased query.
    found.clear();
    EXPECT_EQ(root->findAll("Own_Hip", found, kAllChildren, FindMode::Exact), 0);
    EXPECT_EQ(root->findAll("GUN_LEFT", found, kAllChildren, FindMode::Exact), 1);
    EXPECT_EQ(root->findAll("gun_left", found, kAllChildren, FindMode::Hash), 0) << "no hash mode";
    root->destroyTree();
}

namespace {

struct ShadowNode final : SceneNode {
    std::int32_t value = 0;
    std::int32_t received = -1;
    std::int32_t shadowType() override { return value; }
    bool setShadowType(std::int32_t type) override {
        received = type;
        return SceneNode::setShadowType(type);
    }
};

} // namespace

// MA 0x0004c180 SetVisible, 0x0004c1c0 SetCollidable, 0x0004c4d0
// SetDynamic, 0x0004c390 SetCastShadow, 0x0004c400 SetShadowType,
// 0x0004c460, 0x0004c310 SetChildrenBoundsFlag
TEST(SceneNodeFlags, SettersReachTheSubtree) {
    SceneNode* root = makeNode("root");
    auto* a = new ShadowNode();
    auto* b = new ShadowNode();
    root->addChild(a);
    a->addChild(b);
    root->setVisible(false, 0);
    EXPECT_EQ(root->flags() & (kVisible | kTraverse), kTraverse);
    root->setVisible(false, 1);
    EXPECT_EQ(root->flags() & (kVisible | kTraverse), 0u);
    root->setCollidable(false, 1);
    EXPECT_EQ(root->flags() & (kCollidable | kCollidableChildren), 0u);
    root->setCollidable(true, 0);
    EXPECT_EQ(root->flags() & (kCollidable | kCollidableChildren), kCollidable);
    root->setDynamic(true);
    EXPECT_NE(b->flags() & kDynamic, 0u);
    root->setCastShadow(false);
    EXPECT_EQ(b->flags() & kCastsShadow, 0u);
    root->setShadowType(3);
    EXPECT_EQ(a->received, 3);
    EXPECT_EQ(b->received, 3);
    EXPECT_EQ(root->findShadowType(), 0);
    b->value = 4;
    EXPECT_EQ(root->findShadowType(), 4);
    a->value = 2;
    EXPECT_EQ(root->findShadowType(), 2) << "pre-order";
    root->setChildrenBoundsFlag(false);
    EXPECT_EQ(a->flags() & kHasBounds, 0u);
    EXPECT_EQ(b->flags() & kHasBounds, 0u);
    EXPECT_NE(root->flags() & kHasBounds, 0u);
    root->destroyTree();
}

// MA 0x0004cd30 SetBoundingVolume, 0x0004cda0 ClearBoundingVolume,
// 0x0004c0d0
TEST(SceneNodeFlags, BoundingVolumeBits) {
    SceneNode* node = makeNode("n");
    SceneNode* child = makeNode("c");
    node->addChild(child);
    child->setFlags(child->flags() & ~kHasBounds);
    node->setBoundingVolume(nullptr, false);
    EXPECT_NE(node->flags() & kNoVolume, 0u);
    EXPECT_NE(node->flags() & kVolumeSet, 0u);
    EXPECT_NE(child->flags() & kHasBounds, 0u);
    EXPECT_TRUE(node->lacksOwnBounds());
    node->clearBoundingVolume();
    EXPECT_EQ(node->flags() & kVolumeSet, 0u);
    EXPECT_NE(node->flags() & kNoVolume, 0u);
    node->setFlags(node->flags() & ~kNoVolume);
    EXPECT_FALSE(node->lacksOwnBounds());
    node->destroyTree();
}

// MA 0x0004c0f0 CloneTree, 0x0004e570 Clone, 0x0004e640 CopyFrom
TEST(SceneNodeClone, CloneTreeCopiesEveryNode) {
    SceneNode* root = makeNode("Root");
    SceneNode* a = makeNode("A");
    root->addChild(a);
    a->setPosition({1, 2, 3});
    a->setScale({2, 2, 2});
    a->setOwner(a);
    a->setUserData154(a);
    a->setCollidable(false, 1);
    SceneNode* copy = root->cloneTree();
    ASSERT_NE(copy, nullptr);
    ASSERT_EQ(copy->children().size(), 1u);
    SceneNode* ca = copy->children()[0];
    EXPECT_EQ(ca->name(), "A");
    EXPECT_EQ(ca->nameHash(), a->nameHash());
    EXPECT_EQ(ca->position(), a->position());
    EXPECT_EQ(ca->scale(), a->scale());
    EXPECT_EQ(ca->owner(), a);
    EXPECT_EQ(ca->userData154(), nullptr) << "+0x154 is not copied";
    EXPECT_EQ(ca->flags() & (kCollidable | kCollidableChildren), 0u);
    EXPECT_NE(ca->flags() & kVolumeSet, 0u) << "CopyFrom goes through SetBoundingVolume";
    EXPECT_EQ(ca->parent(), copy);
    copy->destroyTree();
    root->destroyTree();
}

namespace {

// A node whose query slots answer as told (the base tests go through the
// spatial code of unit E18, tested below).
struct QueryNode final : SceneNode {
    bool hit = false;
    bool descend = false;
    float distance = 0;
    int asked = 0;
    bool queryType0(const SceneQuery&, SceneQueryResult& result, bool* d) override {
        return answer(result, d);
    }
    bool queryType2(const SceneQuery&, SceneQueryResult& result, bool* d) override {
        return answer(result, d);
    }
    bool answer(SceneQueryResult& result, bool* d) {
        ++asked;
        *d = descend;
        if (hit) {
            result.leaf = this;
            result.distance = distance;
        }
        return hit;
    }
};

} // namespace

// MA 0x0004d890 SceneNode::Intersect, 0x0004d410 DispatchQuery
TEST(SceneNodeQuery, IntersectWalksTheChildrenWithTheNearestHit) {
    auto* top = new QueryNode();
    auto* near = new QueryNode();
    auto* far = new QueryNode();
    top->addChild(far);
    top->addChild(near);
    for (QueryNode* n : {top, near, far})
        n->setFlags(n->flags() | kCollidable | kCollidableChildren | kHasBounds);
    top->descend = true;
    far->hit = true;
    far->distance = 9;
    near->hit = true;
    near->distance = 4;
    SceneQuery query;
    query.type = 2;
    query.length = 100;
    SceneQueryResult result;
    EXPECT_TRUE(top->intersect(query, result));
    EXPECT_EQ(result.leaf, near);
    EXPECT_EQ(result.distance, 4.0f);
    EXPECT_EQ(result.node, top) << "the top of the hit chain";
    // The first hit ends a query that does not look for the nearest.
    query.findNearest = 0;
    result = {};
    near->asked = 0;
    EXPECT_TRUE(top->intersect(query, result));
    EXPECT_EQ(result.leaf, far);
    EXPECT_EQ(near->asked, 0);
    // A volume covering the children stops types below 3.
    query.findNearest = 1;
    top->setFlags(top->flags() | kVolumeCoversChildren);
    result = {};
    EXPECT_FALSE(top->intersect(query, result));
    // A query for collidables skips a node without bit 3.
    top->setFlags(top->flags() & ~(kVolumeCoversChildren | kCollidableChildren));
    EXPECT_FALSE(top->intersect(query, result));
    // A node that is not collidable itself is only a way to its children:
    // its sphere test decides, here no (the default sphere, radius 0.0002f,
    // is too small for the ray test).
    top->setFlags(top->flags() | kCollidableChildren);
    top->setFlags(top->flags() & ~kCollidable);
    top->asked = 0;
    EXPECT_FALSE(top->intersect(query, result));
    EXPECT_EQ(top->asked, 0);
    top->destroyTree();
}

// OpenMA (frame rate, PLAN 4.11): the drawn matrix blends the previous game
// frame's world matrix into the current one.
TEST(SceneNodeFrameRate, DrawWorldBlendsWithinAGameFrame) {
    SceneNode* node = makeNode("n");
    node->updateTransforms(true);
    SceneNode::finishGameFrame();
    // A first matrix is not blended.
    expectMatrixEq(node->drawWorld(0.5f), node->world());
    node->setPosition({2, 0, 0});
    node->updateTransforms(false);
    SceneNode::finishGameFrame();
    const Mat44 half = node->drawWorld(0.5f);
    EXPECT_FLOAT_EQ(half.m[3][0], 1.0f);
    expectMatrixEq(node->drawWorld(1.0f), node->world());
    expectMatrixEq(node->drawWorld(0.0f), node->previousWorld());
    // A second change in the same game frame keeps the matrix the frame
    // started with.
    node->setPosition({4, 0, 0});
    node->updateTransforms(false);
    node->setPosition({6, 0, 0});
    node->updateTransforms(false);
    SceneNode::finishGameFrame();
    EXPECT_EQ(node->previousWorld().m[3][0], 2.0f);
    // A game frame without a change draws the matrix as it is.
    SceneNode::finishGameFrame();
    expectMatrixEq(node->drawWorld(0.5f), node->world());
    // A jump is drawn where it lands.
    node->setPosition({500, 0, 0});
    node->updateTransforms(false);
    SceneNode::finishGameFrame();
    expectMatrixEq(node->drawWorld(0.5f), node->world());
    node->destroyTree();
}

// OpenMA (frame rate, docs/framerate.md 3.2, 3.4): computing the same matrix
// again after the game frame ended keeps the blend; a node that keeps moving
// fast (a projectile, 10 to 50 units a game frame) blends; a teleport after
// it does not.
TEST(SceneNodeFrameRate, SameMatrixKeepsTheBlendAndFastMovesBlend) {
    SceneNode* node = makeNode("n");
    node->updateTransforms(true);
    SceneNode::finishGameFrame();
    node->setPosition({2, 0, 0});
    node->updateTransforms(false);
    SceneNode::finishGameFrame();
    node->markDirty();
    node->updateTransforms(false); // recomputed while drawing: unchanged
    EXPECT_TRUE(node->drawsBlended());
    EXPECT_FLOAT_EQ(node->drawWorld(0.5f).m[3][0], 1.0f);
    // A bolt accelerating from 8 to 48 units a game frame.
    float x = 2.0f;
    for (const float step : {8.0f, 16.0f, 30.0f, 48.0f}) {
        x += step;
        node->setPosition({x, 0, 0});
        node->updateTransforms(false);
        SceneNode::finishGameFrame();
        EXPECT_TRUE(node->drawsBlended()) << "a move of " << step;
    }
    // Taken back to a pool far away.
    node->setPosition({x + 1800.0f, 0, 0});
    node->updateTransforms(false);
    SceneNode::finishGameFrame();
    EXPECT_FALSE(node->drawsBlended());
    expectMatrixEq(node->drawWorld(0.5f), node->world());
    node->destroyTree();
}

namespace {

// Where `part` is drawn on `carrier` as drawn: the part's drawn matrix in the
// carrier's drawn frame.
Mat44 drawnOn(const SceneNode& part, const SceneNode& carrier, float alpha) {
    Mat44 toCarrier = carrier.drawWorld(alpha);
    toCarrier.invert();
    return part.drawWorld(alpha) * toCarrier;
}

void expectMatrixNear(const Mat44& a, const Mat44& b, float tolerance) {
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
            EXPECT_NEAR(a.m[r][c], b.m[r][c], tolerance) << "row " << r << " column " << c;
}

} // namespace

// OpenMA (frame rate, docs/framerate.md 3.11): a part that turns too far in
// a game frame to be blended (the Cougar's fans turn 69.8 radians a second,
// 133 degrees a game frame) is drawn on its parent's drawn matrix: it stays
// where it sits on the moving model, turned as the game frame left it,
// instead of being drawn where the game frame put it, up to a game frame's
// move ahead of the blended model. At alpha 1 it is the game frame's matrix.
TEST(SceneNodeFrameRate, APartTurningTooFarIsDrawnOnItsParent) {
    SceneNode* carrier = makeNode("carrier");
    SceneNode* fan = makeNode("fan");
    fan->setPosition({0.0f, 2.0f, -1.0f});
    carrier->addChild(fan);
    carrier->updateTransforms(true);
    SceneNode::finishGameFrame();
    float spin = 0.0f;
    for (int frame = 1; frame <= 3; ++frame) {
        // A game frame: the carrier walks 1 unit and turns 3 degrees.
        carrier->setPosition({0.0f, 0.0f, static_cast<float>(frame)});
        Transform heading;
        heading.setEuler(0.05f * static_cast<float>(frame), 0.0f, 0.0f);
        carrier->setRotation(heading);
        spin += 2.3271f; // 69.81317 radians a second over 1001/30000 s
        Transform turn;
        turn.setEuler(0.0f, spin, 0.0f);
        fan->setRotation(turn);
        carrier->updateTransforms(false);
        SceneNode::finishGameFrame();
    }
    EXPECT_TRUE(carrier->drawsBlended());
    EXPECT_FALSE(fan->drawsBlended()) << "a turn of 133 degrees is not blended";
    EXPECT_TRUE(fan->drawsOnParent());
    Mat44 toCarrier = carrier->world();
    toCarrier.invert();
    const Mat44 onCarrier = fan->world() * toCarrier; // where the game frame left it on the carrier
    for (const float alpha : {0.0f, 0.25f, 0.5f, 0.75f}) {
        SCOPED_TRACE(alpha);
        expectMatrixNear(drawnOn(*fan, *carrier, alpha), onCarrier, 2e-5f);
        EXPECT_NEAR(fan->drawWorld(alpha).m[3][2], carrier->drawWorld(alpha).transformPoint({0, 2, -1}).z,
                    2e-5f);
    }
    expectMatrixEq(fan->drawWorld(1.0f), fan->world());
    carrier->destroyTree();
}

// OpenMA (frame rate): a node with no matrix to blend from, computed for the
// first time under a moving parent (a muzzle flash put on a 'Mech's
// hardpoint as it fires), is drawn on its parent too, and so are its
// children. Under a parent that is drawn as it is (a teleport moves the
// whole subtree), or under the root, the node is drawn as it is.
TEST(SceneNodeFrameRate, ANewNodeOnAMovingParentIsDrawnOnIt) {
    SceneNode* carrier = makeNode("carrier");
    carrier->updateTransforms(true);
    SceneNode::finishGameFrame();
    carrier->setPosition({0.0f, 0.0f, 1.0f});
    carrier->updateTransforms(false);
    SceneNode::finishGameFrame();
    // The next game frame: the carrier moves on and the flash is put on it.
    SceneNode* flash = makeNode("flash");
    flash->setPosition({1.0f, 0.0f, 3.0f});
    SceneNode* glow = makeNode("glow");
    glow->setPosition({0.0f, 0.5f, 0.0f});
    flash->addChild(glow);
    carrier->addChild(flash);
    carrier->setPosition({0.0f, 0.0f, 2.0f});
    carrier->updateTransforms(false);
    SceneNode::finishGameFrame();
    EXPECT_FALSE(flash->drawsBlended());
    EXPECT_TRUE(flash->drawsOnParent());
    EXPECT_TRUE(glow->drawsOnParent());
    for (const float alpha : {0.0f, 0.5f}) {
        SCOPED_TRACE(alpha);
        const float z = carrier->drawWorld(alpha).m[3][2];
        EXPECT_FLOAT_EQ(z, 1.0f + alpha);
        EXPECT_NEAR(flash->drawWorld(alpha).m[3][2], z + 3.0f, 1e-6f);
        EXPECT_NEAR(glow->drawWorld(alpha).m[3][2], z + 3.0f, 1e-6f);
        EXPECT_NEAR(glow->drawWorld(alpha).m[3][1], 0.5f, 1e-6f);
    }
    // The carrier teleports: everything is drawn where it lands.
    carrier->setPosition({0.0f, 0.0f, 900.0f});
    carrier->updateTransforms(false);
    SceneNode::finishGameFrame();
    EXPECT_FALSE(carrier->drawsBlended());
    EXPECT_TRUE(flash->drawsOnParent());
    expectMatrixEq(flash->drawWorld(0.5f), flash->world());
    expectMatrixEq(glow->drawWorld(0.5f), glow->world());
    carrier->destroyTree();
}

// MA 0x0004ba60 SceneMgr::SceneMgr, 0x0004be50 Init, 0x0004bd00 Shutdown,
// 0x0004b7f0/0x0004b810 the global parameters, 0x0004b9c0 UnregisterCamera
TEST(SceneManager, InitFailsCleanlyWithoutARenderer) {
    SceneMgr mgr(nullptr);
    EXPECT_FALSE(mgr.initialised());
    float a = 0, b = 0;
    SceneMgr::getGlobalParams(&a, &b);
    EXPECT_EQ(a, 2048.0f);
    EXPECT_EQ(b, 2048.0f);
    SceneMgr::setGlobalParams(1.0f, 2.0f);
    SceneMgr::getGlobalParams(&a, &b);
    EXPECT_EQ(a, 1.0f);
    EXPECT_EQ(b, 2.0f);
    SceneMgr::setGlobalParams(2048.0f, 2048.0f);
    // Without a renderer there is no ambient light (renderer slot 38): Init
    // fails after the animation manager (unit E10) was made, and frees it
    // again.
    EXPECT_FALSE(mgr.init(nullptr));
    EXPECT_FALSE(mgr.initialised());
    EXPECT_EQ(mgr.animationMgr(), nullptr);
    EXPECT_FALSE(mgr.shutdown());
    EXPECT_FALSE(mgr.unregisterCamera(nullptr));
}

// MA 0x00052010 SceneObserver::Notify, 0x0004bb20 AddNode, 0x0004ba00
// RemoveNode, 0x0004b860 UpdateNodeInSDS: the nodes go into unit E18's
// spatial database (slots 1-3). Init keeps the database it is given before
// it fails without a renderer, as the original stores it first.
TEST(SceneManager, TheObserverFilesAddedNodes) {
    DummySDS sds;
    SceneMgr mgr(nullptr);
    EXPECT_FALSE(mgr.init(&sds));
    ASSERT_EQ(mgr.sds(), &sds);
    SceneMgrObserver observer(&mgr);
    SceneNode node;
    EXPECT_TRUE(observer.notify(&node, static_cast<std::int32_t>(SceneEvent::Added)));
    ASSERT_NE(node.sdsHandle(), nullptr);
    EXPECT_EQ(node.sdsHandle()->object, &node);
    std::vector<void*> filed;
    EXPECT_EQ(sds.queryAll(filed), 1);
    EXPECT_EQ(filed, std::vector<void*>{&node});
    EXPECT_TRUE(observer.notify(&node, static_cast<std::int32_t>(SceneEvent::Moved)));
    EXPECT_TRUE(observer.notify(&node, static_cast<std::int32_t>(SceneEvent::Removed)));
    EXPECT_EQ(node.sdsHandle(), nullptr);
    filed.clear();
    EXPECT_EQ(sds.queryAll(filed), 0);
    EXPECT_FALSE(observer.notify(&node, static_cast<std::int32_t>(SceneEvent::Destroyed)));
}

// MA 0x0004c750 Volume::operator new: the "Math\Volume" heap (unit E01's
// Mem::CreateHeap) is made once, with the small-block flag; unit E18's
// volumes are allocated through it.
TEST(SceneVolumeHeap, AllocatesFromTheVolumeHeap) {
    void* a = volumeOperatorNew(0x24);
    void* b = volumeOperatorNew(0x94);
    EXPECT_NE(a, nullptr);
    EXPECT_NE(b, nullptr);
    mem::Heap* heap = nullptr;
    ASSERT_TRUE(mem::findHeap("Math\\Volume", &heap));
    EXPECT_NE(heap->flags & mem::kHeapUsePools, 0u);
    volumeOperatorDelete(a);
    volumeOperatorDelete(b);
    auto volume = std::make_unique<SphereVolume>();
    EXPECT_EQ(volume->bounds().radius, kVolumeMinRadius);
}

// MA 0x0004d1f0 UpdateBounds, 0x0004d4e0 QueryType0, 0x0004d550 QueryType2,
// 0x0004cde0 TestQuerySphere, 0x0004ce40 TestQueryVolume through unit E18's
// volumes: the world sphere follows the volume, a ray from 10 units out
// meets the radius-2 sphere at 8 and a query shorter than that misses.
TEST(SceneNodeQuery, TheBoundsAndTheVolumeAnswerTheRay) {
    SceneNode* node = makeNode("n");
    node->setBoundingVolume(std::make_unique<SphereVolume>(Sphere{Vec3{0, 0, 0}, 2.0f}), false);
    node->setPosition({0, 0, 5});
    node->updateTransforms(true);
    EXPECT_EQ(node->worldSphere().center, (Vec3{0, 0, 5}));
    EXPECT_EQ(node->worldSphere().radius, 2.0f);
    SceneQuery query;
    query.type = 2;
    query.origin = {-10, 0, 5};
    query.dir = {1, 0, 0};
    query.length = 100;
    query.wantDetails = true;
    SceneQueryResult result;
    bool descend = false;
    EXPECT_TRUE(node->queryType2(query, result, &descend));
    EXPECT_TRUE(descend);
    EXPECT_EQ(result.leaf, node);
    EXPECT_EQ(result.distance, 8.0f);
    EXPECT_EQ(result.point, (Vec3{-1, 0, 0})) << "the volume's detail: the normal at the hit";
    result = {};
    EXPECT_TRUE(node->queryType0(query, result, &descend));
    EXPECT_EQ(result.distance, 8.0f);
    query.length = 5;
    result = {};
    EXPECT_FALSE(node->queryType0(query, result, &descend));
    EXPECT_FALSE(descend);
    node->destroyTree();
}
