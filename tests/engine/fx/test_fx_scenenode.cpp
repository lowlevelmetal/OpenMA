// The effect's scene node, mgFX::SceneNode (unit E12; local/re/maps/fx.md
// 5). Its sequencer (unit E11) is pending: these check what the node does on
// its own.

#include "engine/fx/FxSceneNode.h"
#include "engine/fx/ParticleShaders.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/scene/RenderItem.h"
#include "engine/scene/SceneNode.h"
#include "engine/spatial/BoundingVolume.h"

#include <gtest/gtest.h>

#include <bit>
#include <cstdlib>

namespace ma::engine::mgfx {
namespace {

TEST(FxSceneNode, ConstructedAsAnEffectNode) {
    auto* node = new SceneNode(nullptr, nullptr, nullptr);
    EXPECT_EQ(node->type(), SceneNodeType::FxNode);
    EXPECT_FALSE(node->stopped());
    // Not collidable, a sphere of radius 5 at the origin.
    EXPECT_EQ(node->flags() & (node_flags::kCollidable | node_flags::kCollidableChildren), 0u);
    ASSERT_NE(node->volume(), nullptr);
    const auto* sphere = dynamic_cast<const SphereVolume*>(node->volume());
    ASSERT_NE(sphere, nullptr);
    EXPECT_EQ(sphere->local().radius, 5.0f);
    // Interface 1 is the render item; it is transparent and casts nothing.
    void* out = nullptr;
    ASSERT_TRUE(node->getInterface(1, &out));
    EXPECT_EQ(out, static_cast<RenderItem*>(node));
    EXPECT_FALSE(node->getInterface(2, &out));
    EXPECT_TRUE(node->isTransparent());
    // No file loads while the manager is pending.
    EXPECT_FALSE(node->loadEffect("Effect.cfx", true));
    EXPECT_EQ(node->sequencer(), nullptr);
    EXPECT_FALSE(node->isFinished());
    EXPECT_EQ(node->emissionRate(), 0.0);
    // Not stopped: the node stops its effect and goes under a placeholder
    // (no scene to add it to here); destroying that destroys the node.
    node->destroyTree();
    ASSERT_NE(node->parent(), nullptr);
    node->parent()->destroyTree();
}

TEST(FxSceneNode, RemovalMovesUnderAPlaceholder) {
    auto* parent = new engine::SceneNode();
    parent->setPosition(Vec3{1.0f, 2.0f, 3.0f});
    parent->updateTransforms(true);
    auto* node = new SceneNode(nullptr, nullptr, nullptr);
    parent->addChild(node);
    node->destroyTree();
    EXPECT_TRUE(node->stopped());
    engine::SceneNode* holder = node->parent();
    ASSERT_NE(holder, nullptr);
    EXPECT_NE(holder, parent);
    // At the parent's world position.
    EXPECT_EQ(holder->position(), (Vec3{1.0f, 2.0f, 3.0f}));
    EXPECT_TRUE(parent->children().empty());
    // Removing a stopped node deletes it: the placeholder takes it along.
    holder->destroyTree();
    parent->destroyTree();
}

TEST(FxSceneNode, EventsAndStopping) {
    auto* node = new SceneNode(nullptr, nullptr, nullptr);
    node->onSequencerEvent(1, 0, 0, 0);
    EXPECT_FALSE(node->stopped());
    node->onSequencerEvent(2, 0, 0, 0);
    EXPECT_TRUE(node->stopped());
    // A stopped node is deleted at once.
    node->destroyTree();

    auto* marked = new SceneNode(nullptr, nullptr, nullptr);
    marked->markStopped();
    EXPECT_TRUE(marked->stopped());
    marked->destroyTree();
}

TEST(FxSceneNode, CloneCopiesTheEffect) {
    auto* node = new SceneNode(nullptr, nullptr, nullptr);
    node->setName("fx");
    node->setRainIntensity(0.5f);
    engine::SceneNode* copy = node->clone();
    ASSERT_NE(copy, nullptr);
    EXPECT_EQ(copy->type(), SceneNodeType::FxNode);
    EXPECT_EQ(copy->name(), "fx");
    auto* fx = SceneNode::from(copy);
    EXPECT_FALSE(fx->stopped());
    // The precipitation intensity is not copied.
    EXPECT_EQ(fx->rainIntensity(), 0.0f);
    fx->markStopped();
    fx->destroyTree();
    node->markStopped();
    node->destroyTree();
}

TEST(FxSceneNode, TransformUpdatesFeedTheSlots) {
    auto* node = new SceneNode(nullptr, nullptr, nullptr);
    node->setPosition(Vec3{4.0f, 5.0f, 6.0f});
    node->updateTransforms(true);
    EXPECT_EQ(node->worldPosition(), (Vec3{4.0f, 5.0f, 6.0f}));
    node->markStopped();
    node->destroyTree();
}

// The shaders take their program from Renderer::Get, which marks the
// renderer singleton used for the rest of the process (the original's flag
// 0x367614, which unit E03's tests check from a fresh process). The shader
// checks therefore run in a child process (a death test that exits).
void billboardChecks() {
    BillboardParticleShader shader(0x1002);
    EXPECT_EQ(shader.fvf(), 0x1002u);
    EXPECT_EQ(shader.size()[3], 1.0f);
    EXPECT_EQ(shader.basis(), Mat44::identity());
    EXPECT_EQ(shader.color()[0], 0xff);
    shader.setSize(3.0f);
    EXPECT_EQ(shader.size()[0], 3.0f);
    EXPECT_EQ(shader.size()[2], 3.0f);
    shader.setPosition(Vec3{1.0f, 2.0f, 3.0f});
    EXPECT_EQ(shader.basis().row(3), (Vec3{1.0f, 2.0f, 3.0f}));
    const std::uint8_t bgra[4] = {1, 2, 3, 4};
    shader.setColor(bgra);
    shader.setRoll(0.5f);
    VertexShaderRef* copy = nullptr;
    EXPECT_TRUE(shader.clone(&copy));
    if (copy == nullptr) {
        ADD_FAILURE() << "no copy";
        return;
    }
    auto* billboard = static_cast<BillboardParticleShader*>(copy);
    EXPECT_EQ(billboard->roll(), 0.5f);
    EXPECT_EQ(billboard->basis().row(3), (Vec3{1.0f, 2.0f, 3.0f}));
    EXPECT_EQ(billboard->color()[3], 4);
    EXPECT_TRUE(billboard->slot6());
    copy->addRef();
    copy->release();
}

void orientedChecks() {
    OrientedParticleShader shader;
    EXPECT_EQ(shader.fvf(), 0x1003u);
    EXPECT_EQ(shader.color()[0], 0x80);
    // A D3DCOLOR: blue in the low byte.
    EXPECT_TRUE(shader.setColor(0x11223344u));
    EXPECT_EQ(shader.color()[0], 0x44);
    EXPECT_EQ(shader.color()[1], 0x33);
    EXPECT_EQ(shader.color()[2], 0x22);
    EXPECT_EQ(shader.color()[3], 0x11);
    shader.setPosition(Vec3{1.0f, 0.0f, 0.0f});
    shader.setEuler(Vec3{0.1f, 0.2f, 0.3f});
    shader.setSize(2.0f);
    VertexShaderRef* copy = nullptr;
    EXPECT_TRUE(shader.clone(&copy));
    if (copy == nullptr) {
        ADD_FAILURE() << "no copy";
        return;
    }
    auto* oriented = static_cast<OrientedParticleShader*>(copy);
    // The colour is copied; the particle's position, angles and size are not.
    EXPECT_EQ(oriented->color()[0], 0x44);
    EXPECT_EQ(oriented->position(), (Vec3{0.0f, 0.0f, 0.0f}));
    EXPECT_EQ(oriented->size()[0], 0.0f);
    copy->addRef();
    copy->release();
}

void runInChild(void (*checks)()) {
    checks();
    delete mgD3DRenderer::current();
    std::exit(::testing::Test::HasFailure() ? 1 : 0);
}

#if GTEST_HAS_DEATH_TEST
TEST(FxParticleShaders, BillboardStateAndCopy) {
    EXPECT_EXIT(runInChild(&billboardChecks), ::testing::ExitedWithCode(0), "");
}

TEST(FxParticleShaders, OrientedStateAndCopy) {
    EXPECT_EXIT(runInChild(&orientedChecks), ::testing::ExitedWithCode(0), "");
}
#endif

} // namespace
} // namespace ma::engine::mgfx
