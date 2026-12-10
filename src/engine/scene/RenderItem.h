#pragma once

// The interfaces a scene node gives through SceneNode::getInterface
// (local/re/maps/scene.md 4.4, 4.6; vtables.md 7.1):
//
//   id 1 RenderItem       (vtable 0x2ebdf8, 7 slots): what the scene renderer
//                          culls, queues and draws (Object3D +0x160, AnimNode
//                          +0x164, SwitchLODNode +0x170, the lights' glows)
//   id 3 CameraItem       (vtable 0x2ec108, 1 slot): marks a camera node
//   id 4 AnimationControl (vtable 0x2ebe14, 15 slots): the animation node's
//                          playback controls (AnimNode +0x160)
//
// Frame rate (local/re/port/PLAN.md 4.11, docs/architecture.md "Frame
// rate"): the render items draw the world matrix blended between the last
// two game frames by the drawn frame's alpha (drawAlpha()); culling and every
// game-side reader use the current matrix.

#include "core/Math.h"

#include <cstdint>

namespace ma::engine {

struct Frustum;
class SceneNode;

// vtable 0x2ebdf8. The implementations sit at a fixed offset in their node
// (Object3D +0x160); the scene renderer and the render queue reach them
// through getInterface(1).
class RenderItem {
public:
    RenderItem() = default;
    RenderItem(const RenderItem&) = default;
    RenderItem& operator=(const RenderItem&) = default;

    // slot 0 MA 0x000520b0 RenderItem::`scalar deleting dtor' (its body MA
    // 0x000520a0 RenderItem::~RenderItem only resets the vtable)
    virtual ~RenderItem() = default;
    // slot 1 (pure): draws the item now.
    virtual bool render() = 0;
    // slot 2 (pure): called by the cull pass before the item is queued, with
    // the view's frustum and the camera node's local position (LOD
    // selection, animation wake-up).
    virtual bool prepare(const Frustum& frustum, const Vec3& eye) = 0;
    // slot 3 MA 0x00203230 (an /OPT:ICF "return true"): draws the item's
    // shadow volume into the stencil buffer along `lightDir`. `transparent`
    // lets a transparent item cast one too, `visible` draws the volume as
    // translucent geometry (the debug shadow mode 4).
    virtual bool renderShadowVolume(const Vec3& lightDir, bool transparent, bool visible) {
        (void)lightDir;
        (void)transparent;
        (void)visible;
        return true;
    }
    // slot 4 (pure): draws the item flattened by `projection` (a projected
    // shadow).
    virtual bool renderProjectedShadow(const Mat44& projection) = 0;
    // slot 5 MA 0x00011690 (an /OPT:ICF "return true"): the second pass of
    // the lightmap-pass items (local/re/maps/scene.md 6.2).
    virtual bool renderLightmapPass() { return true; }
    // slot 6 (pure): whether the item goes to the back-to-front list.
    virtual bool isTransparent() = 0;

    // OpenMA (frame rate): the share of a game frame the drawn frame is at,
    // 1 (the last game frame, unblended) unless the frame driver set it for
    // the drawn frame.
    static float drawAlpha();
    static void setDrawAlpha(float alpha);
    // OpenMA (frame rate): the world matrix to draw `node` with: the current
    // one at alpha 1 (exactly the original's), else SceneNode::drawWorld.
    static Mat44 drawnWorld(const SceneNode& node);
};

// vtable 0x2ec108: the camera interface (id 3) of CameraNode. It has only
// its destructor; SceneMgr::AddNode registers any node that gives it as a
// view.
class CameraItem {
public:
    CameraItem() = default;
    CameraItem(const CameraItem&) = default;
    CameraItem& operator=(const CameraItem&) = default;
    // slot 0 (CameraNode's thunk MA 0x000566c0, unit E10); MA 0x000566b0 is
    // the interface's destructor body (it only resets the vtable).
    virtual ~CameraItem() = default;
};

// vtable 0x2ebe14 (Class_2ebe14): the animation-control interface (id 4) of
// AnimNode (unit E10, secondary vtable 0x2ebe78 at +0x160). Every slot but
// the destructor is pure here. An animation is a handle: its index plus one
// (0 for none).
class AnimationControl {
public:
    AnimationControl() = default;
    AnimationControl(const AnimationControl&) = default;
    AnimationControl& operator=(const AnimationControl&) = default;

    // slot 0 MA 0x000520e0 (the scalar deleting destructor; its body MA
    // 0x000520d0 only resets the vtable)
    virtual ~AnimationControl() = default;
    // slot 1 (AnimNode MA 0x000521f0 FindAnimation): the handle of an
    // animation by name, 0 when there is none.
    virtual std::int32_t findAnimation(const char* name) = 0;
    // slot 2 (MA 0x00053a00 PlayAnimation): a start queued with the weight,
    // the speed, the loop count, whether it is primary and its synch point.
    virtual void playAnimation(std::int32_t anim, float weight, float speed, std::int32_t loopCount,
                               bool primary, float synchPoint) = 0;
    // slot 3 (MA 0x00053990 PlayAnimationIdx): the same with the animation's
    // own loop count, primary flag and synch point.
    virtual void playAnimationIndex(std::int32_t anim, float weight, float speed) = 0;
    // slot 4 (MA 0x00052b80 StopAnimation): stopped; with `playFirst`,
    // animation 1 queued after.
    virtual bool stopAnimation(std::int32_t anim, bool playFirst) = 0;
    // slot 5 (MA 0x00052410 GetAnimationProgress): left on the x87 stack.
    virtual X87 animationProgress(std::int32_t anim) = 0;
    // slot 6 (MA 0x000521d0 GetAnimationCount)
    virtual std::int32_t animationCount() = 0;
    // slot 7 (MA 0x000523f0, named GetAnimationName)
    virtual const char* animationName(std::int32_t anim) = 0;
    // slot 8 (MA 0x000525d0 SetAnimationWeight)
    virtual bool setAnimationWeight(std::int32_t anim, float weight) = 0;
    // slot 9 (MA 0x00052450): the weight
    virtual float animationWeight(std::int32_t anim) = 0;
    // slot 10 (MA 0x00052650 SetAnimationSpeed)
    virtual void setAnimationSpeed(std::int32_t anim, float speed) = 0;
    // slot 11 (MA 0x00052470): the speed
    virtual float animationSpeed(std::int32_t anim) = 0;
    // slot 12 (MA 0x00052680 SetSynchPoint)
    virtual void setSynchPoint(std::int32_t anim, float point) = 0;
    // slot 13 (MA 0x00052490): the synch point
    virtual float synchPoint(std::int32_t anim) = 0;
    // slot 14 (MA 0x000524b0, named ResetAnimation)
    virtual void resetAnimation(std::int32_t anim) = 0;
};

} // namespace ma::engine
