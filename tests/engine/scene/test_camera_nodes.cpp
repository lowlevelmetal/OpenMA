// Unit E10: the camera node and its controllers
// (docs/parity/E10-scene-node-types.md). Each test names the original
// function whose rule it checks.
#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/scene/CameraController.h"
#include "engine/scene/CameraNode.h"
#include "engine/scene/RenderItem.h"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>

using namespace ma;
using namespace ma::engine;
using namespace ma::engine::node_flags;

namespace {

// A controller that counts its updates and answers what it is told.
class CountingController final : public CameraController {
public:
    bool keep = true;
    int updates = 0;
    int applies = 0;
    bool update() override {
        ++updates;
        return keep;
    }
    bool apply(mgCamera* camera) override {
        (void)camera;
        ++applies;
        return true;
    }
};

} // namespace

// MA 0x00056c90 CameraNode::CameraNode, MA 0x000566e0 GetInterface
TEST(CameraNodes, ConstructorMakesTheRenderersCamera) {
    mgD3DRenderer d3d; // unit E03, not initialised
    CameraNode node(&d3d);
    ASSERT_NE(node.camera(), nullptr);
    EXPECT_EQ(node.name(), "Camera");
    EXPECT_EQ(node.type(), SceneNodeType::Node);
    EXPECT_EQ(node.flags() & kCollidable, 0u);
    EXPECT_FALSE(node.active());
    void* item = nullptr;
    ASSERT_TRUE(node.getInterface(3, &item));
    EXPECT_EQ(item, static_cast<CameraItem*>(&node));
    EXPECT_FALSE(node.getInterface(1, &item));
}

// MA 0x00056710 SetPosition, MA 0x00056730 SetRotation, MA 0x00056850
// LookAt: the camera follows the node's local transform.
TEST(CameraNodes, SettersMoveTheCamera) {
    mgD3DRenderer d3d;
    CameraNode node(&d3d);
    node.setPosition({1, 2, 3});
    Vec3 p;
    node.camera()->position(&p);
    EXPECT_EQ(p, (Vec3{1, 2, 3}));
    EXPECT_NE(node.flags() & (kLocalDirty | kTransformSet), 0u);
    Transform t;
    t.setEuler(0.5f, 0.0f, 0.0f);
    node.setRotation(t);
    Transform got;
    node.camera()->transform(&got);
    float yaw = 0.0f, pitch = 0.0f, roll = 0.0f;
    got.getEuler(&yaw, &pitch, &roll);
    EXPECT_EQ(yaw, 0.5f);
    // LookAt: the direction to the target with the up (0, 1, 0), not dirty.
    node.updateTransforms(false);
    node.lookAt({1, 2, 13});
    EXPECT_EQ(node.flags() & kLocalDirty, 0u);
    Vec3 dir;
    Vec3 up;
    node.rotation().getDirectionUp(&dir, &up);
    EXPECT_EQ(dir, (Vec3{0, 0, 10}));
    EXPECT_EQ(up, (Vec3{0, 1, 0}));
}

// MA 0x000567d0 CameraNode::CopyFrom: the lens without the orthographic flag,
// the viewport, the active flag.
TEST(CameraNodes, CloneCopiesLensViewportAndActive) {
    mgD3DRenderer d3d;
    CameraNode node(&d3d);
    node.setLens(2.0f, 500.0f, 30.0f, false);
    node.setViewport({10, 20, 300, 200});
    node.setActive(true);
    SceneNode* copy = node.clone();
    auto* camera = static_cast<CameraNode*>(copy);
    ASSERT_NE(camera->camera(), nullptr);
    EXPECT_NE(camera->camera(), node.camera());
    float zNear = 0, zFar = 0, fov = 0;
    camera->camera()->projection(&zNear, &zFar, &fov);
    EXPECT_EQ(zNear, 2.0f);
    EXPECT_EQ(zFar, 500.0f);
    EXPECT_EQ(fov, 30.0f);
    EXPECT_FALSE(camera->camera()->isOrtho());
    ViewportRect vp;
    camera->camera()->viewport(&vp);
    EXPECT_EQ(vp.x, 10);
    EXPECT_EQ(vp.width, 300);
    EXPECT_TRUE(camera->active());
    copy->destroyTree();
    // An orthographic camera's copy is a perspective one with the field of
    // view it kept (30 from before; the width is not copied).
    node.setLens(2.0f, 500.0f, 80.0f, true);
    SceneNode* ortho = node.clone();
    static_cast<CameraNode*>(ortho)->camera()->projection(&zNear, &zFar, &fov);
    EXPECT_EQ(fov, 30.0f);
    EXPECT_FALSE(static_cast<CameraNode*>(ortho)->camera()->isOrtho());
    ortho->destroyTree();
}

// MA 0x00056bf0 InsertController, MA 0x00056910 RemoveController
TEST(CameraNodes, ControllersAreReferencedAndCounted) {
    CameraNode node(nullptr);
    auto* a = new CountingController();
    auto* b = new CountingController();
    auto* c = new CountingController();
    a->addRef(); // the test's own references
    b->addRef();
    c->addRef();
    node.updateTransforms(true);
    EXPECT_EQ(node.insertController(a, 0), 1);
    EXPECT_NE(node.flags() & kLocalDirty, 0u);
    EXPECT_EQ(a->refCount(), 2);
    EXPECT_EQ(node.insertController(b, 5), 2); // past the end: appended
    EXPECT_EQ(node.insertController(c, 0), 3); // before a
    EXPECT_EQ(node.controllers(), (std::list<CameraController*>{c, a, b}));
    // Already among the first position + 1.
    EXPECT_EQ(node.insertController(a, 1), -1);
    EXPECT_EQ(node.insertController(a, 0), 4) << "a is not the first entry: inserted again";
    EXPECT_TRUE(node.removeController(a));
    EXPECT_EQ(node.controllerCount(), 3);
    EXPECT_TRUE(node.removeController(a));
    EXPECT_FALSE(node.removeController(a));
    EXPECT_EQ(a->refCount(), 1);
    EXPECT_EQ(node.controllerCount(), 2);
    a->release();
    b->release();
    c->release();
}

// MA 0x00056970 CameraNode::ComputeWorldMatrix: an enabled controller that
// answers false leaves the list (without its release or the count); a live
// one keeps the node dirty. MA 0x00056900 EndView applies the enabled ones.
TEST(CameraNodes, WorldMatrixUpdatesTheControllers) {
    CameraNode node(nullptr);
    auto* live = new CountingController();
    auto* done = new CountingController();
    auto* off = new CountingController();
    done->keep = false;
    off->setEnabled(false);
    node.insertController(live, 0);
    node.insertController(done, 1);
    node.insertController(off, 2);
    done->addRef(); // left in the list's reference when it is taken out
    node.updateTransforms(true);
    EXPECT_EQ(live->updates, 1);
    EXPECT_EQ(done->updates, 1);
    EXPECT_EQ(off->updates, 0);
    EXPECT_EQ(node.controllers(), (std::list<CameraController*>{live, off}));
    EXPECT_EQ(node.controllerCount(), 3);
    EXPECT_EQ(done->refCount(), 2);
    EXPECT_NE(node.flags() & kLocalDirty, 0u) << "a live controller keeps the node dirty";
    EXPECT_TRUE(node.endView());
    EXPECT_EQ(live->applies, 1);
    EXPECT_EQ(off->applies, 0);
    done->release();
    done->release();
}

// MA 0x00056790 CameraNode::BeginView: the local transform and the active
// camera; OpenMA: between game frames the blended world, put back by
// EndView.
TEST(CameraNodes, BeginViewUsesTheLocalTransformAndBlendsBetweenFrames) {
    mgD3DRenderer d3d;
    CameraNode node(&d3d);
    node.setPosition({0, 0, 0});
    node.updateTransforms(true);
    SceneNode::finishGameFrame();
    node.setPosition({4, 0, 0});
    node.updateTransforms(true);
    SceneNode::finishGameFrame(); // the end of the game frame's scene update
    node.beginView();
    EXPECT_EQ(d3d.activeCamera(), node.camera());
    Vec3 p;
    node.camera()->position(&p);
    EXPECT_EQ(p, (Vec3{4, 0, 0}));
    node.endView();

    RenderItem::setDrawAlpha(0.25f);
    node.beginView();
    node.camera()->position(&p);
    EXPECT_FLOAT_EQ(p.x, 1.0f);
    node.endView();
    node.camera()->position(&p);
    EXPECT_EQ(p, (Vec3{4, 0, 0}));
    RenderItem::setDrawAlpha(1.0f);
}

// OpenMA (frame rate, docs/framerate.md 3.2): a controller that answers true
// (every camera with a fade overlay or letterbox bars has one) marks the node
// dirty each time its world matrix is computed. The view still blends, also
// after a view hook computed the node again once the game frame had ended; a
// pose set after the last computation is drawn as it is.
TEST(CameraNodes, ViewBlendsWhileAControllerKeepsTheNodeDirty) {
    mgD3DRenderer d3d;
    CameraNode node(&d3d);
    node.insertController(new CountingController(), 0); // the list's reference, released by the node
    node.setPosition({0, 0, 0});
    node.updateTransforms(true);
    SceneNode::finishGameFrame();
    node.setPosition({4, 0, 0});
    node.updateTransforms(false);
    SceneNode::finishGameFrame();
    ASSERT_NE(node.flags() & kLocalDirty, 0u) << "the controller marked the node dirty";
    node.updateTransforms(false); // a view hook after the game frame: the same matrix
    RenderItem::setDrawAlpha(0.25f);
    Vec3 p;
    node.beginView();
    node.camera()->position(&p);
    EXPECT_FLOAT_EQ(p.x, 1.0f);
    node.endView();
    // Moved after its world matrix was computed: the local pose is newer.
    node.setPosition({8, 0, 0});
    node.beginView();
    node.camera()->position(&p);
    EXPECT_EQ(p, (Vec3{8, 0, 0}));
    node.endView();
    RenderItem::setDrawAlpha(1.0f);
}

// MA 0x0005b150, MA 0x0005b0a0 SetColor, MA 0x0005b100 SetRect, MA
// 0x0005b130 SetVisible
TEST(CameraControllers, DefaultsAndSetters) {
    CameraController c;
    EXPECT_TRUE(c.enabled());
    EXPECT_EQ(c.color()[0], 1.0f);
    EXPECT_EQ(c.color()[1], 0.0f);
    EXPECT_EQ(c.rect()[2], 1.0f);
    EXPECT_EQ(c.textureRect()[3], 1.0f);
    EXPECT_EQ(c.texture(), nullptr);
    EXPECT_TRUE(c.update());
    EXPECT_TRUE(c.setEnabled(false));
    EXPECT_FALSE(c.setEnabled(true));
    const float color[4] = {0.5f, 1.0f, 0.25f, 0.0f};
    c.setColor(color);
    EXPECT_EQ(c.color()[2], 0.25f);
    const float rect[4] = {0.1f, 0.2f, 0.3f, 0.4f};
    c.setRect(rect);
    EXPECT_EQ(c.rect()[3], 0.4f);
}

// MA 0x0005b1c0: each component times 255, clamped to [0, 255] (a NaN at
// 255), truncated; the bytes B, G, R, A from blue, green, red, alpha.
TEST(CameraControllers, OverlayColourClampsAndTruncates) {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float argb[4] = {0.5f, 2.0f, -1.0f, nan};
    const std::uint32_t c = overlayColor(argb);
    EXPECT_EQ(c & 0xffu, 255u);         // blue: NaN
    EXPECT_EQ((c >> 8) & 0xffu, 0u);    // green: below 0
    EXPECT_EQ((c >> 16) & 0xffu, 255u); // red: above 1
    EXPECT_EQ((c >> 24) & 0xffu, 127u); // alpha: 127.5 truncated
    // An alpha of 0 draws nothing.
    mgD3DRenderer d3d;
    CameraNode node(&d3d);
    CameraController overlay;
    const float clear[4] = {0.0f, 1.0f, 1.0f, 1.0f};
    overlay.setColor(clear);
    EXPECT_FALSE(overlay.apply(node.camera()));
}
