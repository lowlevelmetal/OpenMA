// Unit E08: the scene renderer's settings, its cull pass and its shadow
// decisions (docs/parity/E08-scene-rendering.md). The renderer is unit E03's,
// made but not initialised (it then draws nothing); the camera nodes and the
// light nodes (unit E10) are pending: a view then has no camera, and culls
// against a frustum that every bounding sphere intersects. Each test names
// the original function whose rule it checks.
#include "RenderTestNodes.h"
#include "core/Math.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/scene/CameraNode.h"
#include "engine/scene/Object3D.h"
#include "engine/scene/RenderQueue.h"
#include "engine/scene/SceneNode.h"
#include "engine/scene/SceneRenderer.h"
#include "engine/spatial/BoundingVolume.h"
#include "engine/spatial/DummySDS.h"
#include "engine/spatial/Frustum.h"

#include <gtest/gtest.h>

#include <bit>
#include <cstdint>
#include <memory>
#include <vector>

using namespace ma;
using namespace ma::engine;
using namespace ma::engine::test;
using namespace ma::engine::node_flags;

namespace {

struct RecordingHandler final : SceneShadowHandler {
    struct Call {
        SceneNode* node;
        std::int32_t technique;
    };
    std::vector<Call> calls;
    bool* destroyed = nullptr;
    ~RecordingHandler() override {
        if (destroyed != nullptr)
            *destroyed = true;
    }
    bool handleShadow(SceneNode* node, const Vec3& lightDir, std::int32_t technique) override {
        (void)lightDir;
        calls.push_back({node, technique});
        return true;
    }
};

std::vector<SceneNode*> queued(const SceneRenderer& renderer) {
    std::vector<SceneNode*> nodes;
    for (const RenderQueueItem& item : renderer.queue()->opaqueItems())
        nodes.push_back(item.node);
    return nodes;
}

Vec3 eulerDirection(float yaw, float pitch, float roll) {
    Transform t;
    t.setEuler(yaw, pitch, roll);
    Vec3 dir;
    Vec3 up;
    t.getDirectionUp(&dir, &up);
    return dir;
}

} // namespace

// MA 0x0004f8e0 SceneRenderer::SceneRenderer
TEST(SceneRenderer, ConstructorDefaults) {
    mgD3DRenderer d3d; // unit E03, not initialised
    SceneRenderer renderer(nullptr, &d3d);
    EXPECT_FALSE(renderer.shadowsEnabled());
    EXPECT_FALSE(renderer.shadowVolumesVisible());
    EXPECT_FALSE(renderer.transparentShadows());
    EXPECT_EQ(renderer.shadowHandler(), nullptr);
    EXPECT_EQ(renderer.maxShadowType(), 2);
    EXPECT_EQ(renderer.volumeShadowDistance(), 250.0f);
    EXPECT_EQ(renderer.noShadowDistance(), 350.0f);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(renderer.maxShadowAngle()), 0x3f060a92u);
    const std::uint8_t* color = renderer.shadowColor();
    EXPECT_EQ(color[0], 10);
    EXPECT_EQ(color[1], 10);
    EXPECT_EQ(color[2], 10);
    EXPECT_EQ(color[3], 255);
    ASSERT_NE(renderer.queue(), nullptr);
    EXPECT_EQ(renderer.queue()->strategy(), RenderQueue::kByMesh);
}

// MA 0x0004ebd0 SetShadowMode, 0x0004f030 AreShadowsActive, 0x0004f050
// SetShadowColor, 0x0004ec10 (the distances), 0x0004ec30 (the lightmap
// pass), 0x0004ec40 (the handler), 0x0021b390 (+0x20)
TEST(SceneRenderer, Settings) {
    mgD3DRenderer d3d; // unit E03, not initialised
    SceneRenderer renderer(nullptr, &d3d);
    EXPECT_FALSE(renderer.areShadowsActive());
    renderer.setShadowsEnabled(true);
    EXPECT_TRUE(renderer.areShadowsActive());
    EXPECT_TRUE(renderer.setShadowMode(1, false));
    EXPECT_FALSE(renderer.areShadowsActive()) << "the highest type 1 draws none";
    EXPECT_TRUE(renderer.setShadowMode(0, true));
    EXPECT_TRUE(renderer.areShadowsActive());
    EXPECT_TRUE(renderer.transparentShadows());
    EXPECT_TRUE(renderer.setShadowMode(4, false));
    EXPECT_EQ(renderer.maxShadowType(), 3);
    EXPECT_TRUE(renderer.shadowVolumesVisible());
    EXPECT_FALSE(renderer.transparentShadows());
    EXPECT_TRUE(renderer.areShadowsActive());
    EXPECT_TRUE(renderer.setShadowMode(3, false));
    EXPECT_FALSE(renderer.shadowVolumesVisible());
    const std::uint8_t color[4] = {1, 2, 3, 4};
    EXPECT_TRUE(renderer.setShadowColor(color));
    EXPECT_EQ(renderer.shadowColor()[0], 1);
    EXPECT_EQ(renderer.shadowColor()[3], 4);
    EXPECT_TRUE(renderer.setShadowDistances(10.0f, 20.0f));
    EXPECT_EQ(renderer.volumeShadowDistance(), 10.0f);
    EXPECT_EQ(renderer.noShadowDistance(), 20.0f);
    renderer.setLightmapPassEnabled(true);
    EXPECT_TRUE(renderer.queue()->lightmapPassEnabled());
    EXPECT_TRUE(renderer.setMaxShadowAngle(0.25f));
    EXPECT_EQ(renderer.maxShadowAngle(), 0.25f);
    bool firstGone = false;
    auto* first = new RecordingHandler();
    first->destroyed = &firstGone;
    renderer.setShadowHandler(first);
    EXPECT_EQ(renderer.shadowHandler(), first);
    renderer.setShadowHandler(new RecordingHandler());
    EXPECT_TRUE(firstGone) << "a former handler is deleted";
}

// MA 0x0004ec70 CullAndSubmit: a subtree without the traverse bit is
// skipped; a visible node's render item is prepared with the camera's local
// position and queued, in pre-order; an invisible node's children still
// go on; the render state's bits 11-12 ask for the debug pass.
TEST(SceneRenderer, CullAndSubmitWalksTheTree) {
    mgD3DRenderer d3d; // unit E03, not initialised
    SceneRenderer renderer(nullptr, &d3d);
    CameraNode camera(nullptr); // no renderer camera: a frustum of no planes
    camera.setPosition({7, 8, 9});
    auto* a = new ItemNode("a", nullptr);
    auto* hidden = new ItemNode("hidden", nullptr);
    auto* c = new ItemNode("c", nullptr);
    auto* closed = new ItemNode("closed", nullptr);
    auto* e = new ItemNode("e", nullptr);
    a->addChild(hidden);
    hidden->addChild(c);
    a->addChild(closed);
    closed->addChild(e);
    hidden->setFlags(hidden->flags() & ~kVisible);
    closed->setFlags(closed->flags() & ~kTraverse);
    a->updateTransforms(true);
    EXPECT_TRUE(renderer.cullAndSubmit(a, &camera, false));
    EXPECT_EQ(queued(renderer), (std::vector<SceneNode*>{a, c}));
    EXPECT_EQ(a->prepared, 1);
    EXPECT_EQ(a->lastEye, (Vec3{7, 8, 9}));
    EXPECT_EQ(hidden->prepared, 0);
    EXPECT_EQ(e->prepared, 0);
    EXPECT_FALSE(renderer.debugPassNeeded());
    // Bits 11-12 of the accumulated render state (a node without a parent:
    // its own; the merge with a parent's is unit E05's, pending).
    auto* debug = new ItemNode("debug", nullptr);
    MaterialRenderState state;
    state.bits = 1u << 11;
    debug->setRenderState(state);
    EXPECT_TRUE(renderer.cullAndSubmit(debug, &camera, true));
    EXPECT_FALSE(renderer.debugPassNeeded()) << "not accumulated yet";
    debug->updateTransforms(true);
    EXPECT_TRUE(renderer.cullAndSubmit(debug, &camera, true));
    EXPECT_TRUE(renderer.debugPassNeeded());
    renderer.queue()->flush(nullptr, 0.0f);
    debug->destroyTree();
    a->destroyTree();
}

// MA 0x0004fa30 CollectVisible, 0x0004f070 SubmitVisible, 0x0004ea40
// FindShadowLight, MA 0x00050080 RenderView (with the camera and the lights
// pending: no shadow light).
TEST(SceneRenderer, RenderViewCollectsAndFlushesTheVisibleTrees) {
    DrawLog log;
    mgD3DRenderer d3d; // unit E03, not initialised
    SceneRenderer renderer(nullptr, &d3d);
    DummySDS sds;
    SceneNode root;
    CameraNode camera(&d3d);
    auto* near = new ItemNode("near", &log);
    auto* far = new ItemNode("far", &log);
    auto* glass = new ItemNode("glass", &log);
    glass->transparent = true;
    near->setPosition({0, 0, 5});
    far->setPosition({0, 0, 50});
    glass->setPosition({0, 0, 20});
    for (ItemNode* n : {far, near, glass}) {
        n->updateTransforms(true);
        sds.insert(n, n->worldSphere().center, n->worldSphere().radius, kSdsStatic);
    }
    std::vector<SceneNode*> visible;
    EXPECT_EQ(renderer.collectVisible(&sds, Frustum{}, visible), 3);
    EXPECT_EQ(visible, (std::vector<SceneNode*>{far, near, glass}));
    EXPECT_EQ(renderer.findShadowLight(&root), nullptr);
    EXPECT_TRUE(renderer.renderView(&root, &sds, &camera));
    EXPECT_EQ(renderer.visible(), (std::vector<SceneNode*>{far, near, glass}));
    // By mesh: 100 meshes and no key each, so by distance; the transparent
    // item after the shadows.
    EXPECT_EQ(log.entries, (std::vector<std::string>{"render near", "render far", "render glass"}));
    EXPECT_TRUE(renderer.queue()->opaqueItems().empty());
    EXPECT_TRUE(renderer.queue()->transparentItems().empty());
    for (ItemNode* n : {far, near, glass})
        n->destroyTree();
}

// OpenMA (frame rate, PLAN 4.11): a game frame that is not drawn prepares
// the render items as RenderView's cull pass would, in the same order and
// with the camera's local position, but queues and draws nothing; a drawn
// frame between game frames culls and queues without preparing.
TEST(SceneRenderer, GameFramesPrepareAndDrawnFramesOnlyDraw) {
    DrawLog log;
    mgD3DRenderer d3d; // unit E03, not initialised
    SceneRenderer renderer(nullptr, &d3d);
    DummySDS sds;
    SceneNode root;
    CameraNode camera(&d3d);
    auto* a = new ItemNode("a", &log);
    auto* b = new ItemNode("b", &log);
    a->addChild(b);
    a->setPosition({0, 0, 5});
    b->setPosition({0, 0, 1});
    a->updateTransforms(true);
    sds.insert(a, a->worldSphere().center, a->worldSphere().radius, kSdsStatic);

    EXPECT_TRUE(renderer.prepareView(&sds, &camera));
    EXPECT_EQ(a->prepared, 1);
    EXPECT_EQ(b->prepared, 1);
    EXPECT_EQ(a->lastEye, camera.position());
    EXPECT_TRUE(renderer.queue()->opaqueItems().empty()) << "nothing queued";
    EXPECT_TRUE(log.entries.empty()) << "nothing drawn";

    ASSERT_TRUE(SceneRenderer::prepareItems());
    SceneRenderer::setPrepareItems(false);
    EXPECT_TRUE(renderer.renderView(&root, &sds, &camera));
    SceneRenderer::setPrepareItems(true);
    EXPECT_EQ(a->prepared, 1) << "a drawn frame does not prepare";
    EXPECT_EQ(b->prepared, 1);
    EXPECT_EQ(log.entries.size(), 2u) << "both drawn";

    EXPECT_TRUE(renderer.renderView(&root, &sds, &camera));
    EXPECT_EQ(a->prepared, 2) << "the original's RenderView prepares";
    a->destroyTree();
}

// MA 0x0004ef70 GetClampedLightDir: a pitch below the limit is raised to it,
// one past straight down is held at the limit plus pi/2, the others kept.
TEST(SceneRenderer, ClampedLightDirKeepsThePitch) {
    mgD3DRenderer d3d; // unit E03, not initialised
    SceneRenderer renderer(nullptr, &d3d);
    const float limit = renderer.maxShadowAngle();
    Transform low;
    low.setEuler(0.3f, 0.1f, 0.0f);
    EXPECT_EQ(renderer.clampedLightDir(low), eulerDirection(0.3f, limit, 0.0f));
    Transform steep;
    steep.setEuler(0.3f, 1.2f, 0.0f);
    EXPECT_EQ(renderer.clampedLightDir(steep), eulerDirection(0.3f, 1.2f, 0.0f));
    Transform over;
    over.setEuler(0.3f, 2.5f, 0.0f);
    const float maxPitch = static_cast<float>(static_cast<double>(limit) + math::kHalfPiF);
    EXPECT_EQ(renderer.clampedLightDir(over), eulerDirection(0.3f, maxPitch, 0.0f));
}

// MA 0x0004f420: the flattening along the light.
TEST(SceneRenderer, ShadowProjectionFlattensAlongTheLight) {
    mgD3DRenderer d3d; // unit E03, not initialised
    SceneRenderer renderer(nullptr, &d3d);
    SceneNode light;
    Transform rotation;
    rotation.setEuler(0.4f, 0.9f, 0.0f);
    light.setRotation(rotation);
    const Vec3 d = renderer.clampedLightDir(light);
    const Mat44 m = renderer.shadowProjection(&light);
    const double inverseY = 1.0 / static_cast<double>(d.y);
    EXPECT_EQ(m.m[1][0], static_cast<float>(-(static_cast<double>(d.x) * inverseY)));
    EXPECT_EQ(m.m[1][2], static_cast<float>(-(inverseY * d.z)));
    EXPECT_EQ(m.m[1][1], 0.0f);
    EXPECT_EQ(m.m[0][0], 1.0f);
    EXPECT_EQ(m.m[2][2], 1.0f);
    EXPECT_EQ(m.m[3][3], 1.0f);
    EXPECT_EQ(m.m[3][0], 0.0f);
}

// MA 0x0004ed80: the camera's and the light's directions in XZ within 60
// degrees; never with the shadow flag or mode 4.
TEST(SceneRenderer, CameraAlignedWithLight) {
    mgD3DRenderer d3d; // unit E03, not initialised
    SceneRenderer renderer(nullptr, &d3d);
    CameraNode camera(&d3d);
    SceneNode light;
    Transform cameraRotation;
    cameraRotation.setEuler(0.0f, 0.2f, 0.0f);
    camera.setRotation(cameraRotation);
    Transform lightRotation;
    lightRotation.setEuler(0.5f, 0.8f, 0.0f);
    light.setRotation(lightRotation);
    EXPECT_TRUE(renderer.isCameraAlignedWithLight(&camera, &light));
    lightRotation.setEuler(1.2f, 0.8f, 0.0f);
    light.setRotation(lightRotation);
    EXPECT_FALSE(renderer.isCameraAlignedWithLight(&camera, &light));
    lightRotation.setEuler(0.5f, 0.8f, 0.0f);
    light.setRotation(lightRotation);
    renderer.setShadowMode(2, true);
    EXPECT_FALSE(renderer.isCameraAlignedWithLight(&camera, &light));
}

// MA 0x0004f0b0: a ray of 250 from the camera towards the light (the near
// distance is pending: 0) against the caster's bounding sphere.
TEST(SceneRenderer, CameraInShadowCastsARayToTheLight) {
    mgD3DRenderer d3d; // unit E03, not initialised
    SceneRenderer renderer(nullptr, &d3d);
    CameraNode camera(&d3d);
    auto* caster = new SceneNode();
    caster->setBoundingVolume(std::make_unique<SphereVolume>(Sphere{Vec3{0, 0, 0}, 3.0f}), false);
    caster->setPosition({0, 100, 0});
    caster->updateTransforms(true);
    EXPECT_TRUE(renderer.isCameraInShadow(caster, Vec3{0, -1, 0}, &camera)) << "the light shines down";
    EXPECT_FALSE(renderer.isCameraInShadow(caster, Vec3{1, -1, 0}, &camera));
    caster->setPosition({0, 300, 0});
    caster->updateTransforms(true);
    EXPECT_FALSE(renderer.isCameraInShadow(caster, Vec3{0, -1, 0}, &camera)) << "beyond 250";
    caster->destroyTree();
}

// MA 0x0004fc70 RenderShadows: the technique each caster gets, by the
// first shadow type below it and its distance (Math::FastLength3 from the
// camera, less 0.7 of its culling radius), as the handler sees it.
TEST(SceneRenderer, RenderShadowsChoosesTheTechnique) {
    mgD3DRenderer d3d; // unit E03, not initialised
    SceneRenderer renderer(nullptr, &d3d);
    renderer.setShadowMode(3, false);
    auto* handler = new RecordingHandler();
    renderer.setShadowHandler(handler);
    CameraNode camera(&d3d);
    SceneNode light;
    Transform down;
    down.setEuler(0.0f, 1.2f, 0.0f);
    light.setRotation(down);
    // A caster: a group at `position` with an Object3D child of `type`.
    std::vector<SceneNode*> casters;
    auto caster = [&](const Vec3& position, std::int32_t type) {
        auto* group = new SceneNode();
        auto* object = new Object3D(nullptr);
        group->addChild(object);
        object->setShadowType(type);
        group->setPosition(position);
        group->updateTransforms(true);
        casters.push_back(group);
        return group;
    };
    SceneNode* volume = caster({0, 0, 100}, 3);
    SceneNode* projectedType = caster({0, 0, 100}, 2);
    SceneNode* past = caster({0, 0, 300}, 3);   // beyond 250: projected
    SceneNode* tooFar = caster({0, 0, 400}, 3); // beyond 350: none
    SceneNode* none = caster({0, 0, 50}, 0);
    EXPECT_TRUE(renderer.renderShadows(casters, &camera, &light));
    ASSERT_EQ(handler->calls.size(), 5u);
    EXPECT_EQ(handler->calls[0].node, volume);
    EXPECT_EQ(handler->calls[0].technique, SceneRenderer::kVolumeShadow);
    EXPECT_EQ(handler->calls[1].node, projectedType);
    EXPECT_EQ(handler->calls[1].technique, SceneRenderer::kProjectedShadow);
    EXPECT_EQ(handler->calls[2].node, past);
    EXPECT_EQ(handler->calls[2].technique, SceneRenderer::kProjectedShadow);
    EXPECT_EQ(handler->calls[3].node, tooFar);
    EXPECT_EQ(handler->calls[3].technique, SceneRenderer::kNoShadow);
    EXPECT_EQ(handler->calls[4].node, none);
    EXPECT_EQ(handler->calls[4].technique, SceneRenderer::kNoShadow);
    // The highest type 2 makes every shadow projected.
    handler->calls.clear();
    renderer.setShadowMode(2, false);
    renderer.renderShadows(std::vector<SceneNode*>{volume}, &camera, &light);
    ASSERT_EQ(handler->calls.size(), 1u);
    EXPECT_EQ(handler->calls[0].technique, SceneRenderer::kProjectedShadow);
    for (SceneNode* n : casters)
        n->destroyTree();
}

// MA 0x0004eab0, 0x0004eb30, 0x0004f5b0: the shadow passes reach every
// render item of the casters' subtrees; the projected shadow's matrix gets
// the caster's height (+0.2).
TEST(SceneRenderer, ShadowPassesReachTheSubtrees) {
    DrawLog log;
    mgD3DRenderer d3d; // unit E03, not initialised
    SceneRenderer renderer(nullptr, &d3d);
    SceneNode light;
    Transform down;
    down.setEuler(0.0f, 1.2f, 0.0f);
    light.setRotation(down);
    auto* top = new ItemNode("top", &log);
    auto* child = new ItemNode("child", &log);
    top->addChild(child);
    top->setPosition({0, 4, 0});
    EXPECT_TRUE(renderer.renderShadowVolumes(std::vector<SceneNode*>{top}, &light));
    EXPECT_EQ(log.entries,
              (std::vector<std::string>{"volume top", "volume child", "volume top", "volume child"}))
        << "the back faces, then the front faces";
    log.entries.clear();
    EXPECT_TRUE(renderer.renderProjectedShadows(std::vector<SceneNode*>{top}, &light));
    EXPECT_EQ(log.entries, (std::vector<std::string>{"projected top", "projected child"}));
    const Mat44 base = renderer.shadowProjection(&light);
    const double height = 4.0 + 0.2f;
    const float shift = static_cast<float>(-(static_cast<double>(base.m[1][2]) * height));
    EXPECT_EQ(top->lastProjection.m[3][1], static_cast<float>(height));
    EXPECT_EQ(top->lastProjection.m[3][0], shift);
    EXPECT_EQ(top->lastProjection.m[3][2], shift);
    log.entries.clear();
    renderer.setShadowMode(4, false);
    EXPECT_TRUE(renderer.renderVisibleShadowVolumes(std::vector<SceneNode*>{top}));
    EXPECT_EQ(log.entries, (std::vector<std::string>{"volume top visible", "volume child visible"}));
    top->destroyTree();
}
