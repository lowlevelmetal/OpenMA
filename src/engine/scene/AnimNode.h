#pragma once

// AnimNode (ANIMNODE, type 5; vtable 0x2ebec8, 47 slots, 0x1a0 bytes,
// constructor MA 0x00053150; local/re/maps/scene.md 7): the node that poses
// a rigid-part model with Granny animations (ma::model). There is no vertex
// skinning: each part is a child node named after a bone of the skeleton
// (`skeleton =` in the .node file); while an animation plays, every update
// of the node's world matrix samples the model instance at the game clock
// and gives each bound node the bone's local position and rotation, unless
// game code set that node's transform in this frame (bit 15).
//
// The node gives the animation-control interface (id 4, at +0x160): play,
// stop, queue with synch points, weights and speeds, by handle (index + 1).
// Its render item (id 1, at +0x164) draws nothing; the cull pass calls its
// Prepare, which keeps the node updating while it was animated in the last
// second. A node that is not drawn stops updating, so off-screen models
// keep their last pose: gameplay reads those bone nodes (hardpoints).
//
// Frame rate (local/re/port/PLAN.md 4.11): the pose is the game frame's
// (sampled at the game clock in the game frame's scene update); drawn frames
// between game frames blend the bone nodes' world matrices
// (SceneNode::drawWorld), not the animation clock.

#include "engine/scene/AnimControl.h"
#include "engine/scene/RenderItem.h"
#include "engine/scene/SceneNode.h"

#include <cstdint>
#include <list>
#include <memory>
#include <vector>

namespace ma::model {
class LocalPose;
class ModelInstance;
} // namespace ma::model

namespace ma::engine {

class AnimationMgr;
class GrannyModelResource;

class AnimNode : public SceneNode, public AnimationControl, public RenderItem {
public:
    // A queued start of an animation (0x1c bytes in the original's list).
    struct Transition {
        std::int32_t animation = 0; // +0x00 the handle
        float weight = 0.0f;        // +0x04
        float speed = 0.0f;         // +0x08
        std::int32_t loopCount = 0; // +0x0c
        bool primary = false;       // +0x10
        float synchPoint = 0.0f;    // +0x14 progress of the primary animation to start at (< 0: at once)
        float lastProgress = -1.0f; // +0x18 the primary's progress at the last look
    };

    // MA 0x00053150 AnimNode::AnimNode: type 5, not loaded, not playing,
    // animated recently (so the first cull updates it), no animations.
    explicit AnimNode(AnimationMgr* manager);
    // MA 0x00053290 AnimNode::~AnimNode: a loaded node frees its model
    // instance (GrannyFreeModelInstance) and releases its skeleton; slot 0
    // MA 0x00053440 (the scalar deleting destructor; the Subject's, the
    // animation interface's and the render item's thunks MA 0x00053260,
    // 0x00053270, 0x00053280).
    ~AnimNode() override;

    // --- SceneNode slots -------------------------------------------------------------------
    // slot 7 MA 0x00053dd0 (named AnimNode::CloneTree): SceneNode's, then the
    // copy's bones bound (MA 0x00053d30).
    SceneNode* cloneTree() override;
    // slot 8 MA 0x00053370 AnimNode::Clone: a new AnimNode of the same
    // manager, CopyFrom this; destroyed and null when that fails.
    SceneNode* clone() override;
    // slot 9 MA 0x000538e0 AnimNode::CopyFrom: SceneNode's, the manager, the
    // loaded and playing flags, the animations, the primary handle, the
    // active list, the queue, the skeleton (AddRef'd) and a new model
    // instance of it.
    bool copyFrom(const SceneNode& other) override;
    // slot 10 MA 0x00052100 AnimNode::GetInterface: 4 the animation control
    // (+0x160), 1 the render item (+0x164).
    bool getInterface(std::int32_t id, void** out) override;
    // slot 29 MA 0x00053cb0 AnimNode::UpdateTransforms
    bool updateTransforms(bool force) override;
    // slot 35 MA 0x000526b0 AnimNode::ComputeWorldMatrix
    bool computeWorldMatrix() override;
    // slot 39 MA 0x00053c30 AnimNode::LoadExtra: the skeleton, its model
    // instance (GrannyInstantiateModel), the animations, then back to the
    // [node] section.
    bool loadExtra(fmt::IniFile& ini, float version) override;
    // slot 42 MA 0x00053df0 (named AnimNode::PostLoad, a jump to MA
    // 0x00053d30): the bones bound.
    bool postLoad() override;

    // --- animation control (vtable 0x2ebe78) ------------------------------------------------
    // slot 1 MA 0x000521f0 AnimNode::FindAnimation: the first animation whose
    // name contains `name` (strstr, with case); 0 when none.
    std::int32_t findAnimation(const char* name) override;
    // slot 2 MA 0x00053a00 AnimNode::PlayAnimation: queued (QueueTransition).
    void playAnimation(std::int32_t anim, float weight, float speed, std::int32_t loopCount, bool primary,
                       float synchPoint) override;
    // slot 3 MA 0x00053990 AnimNode::PlayAnimationIdx: queued with the
    // animation's own loop count, primary flag and synch point.
    void playAnimationIndex(std::int32_t anim, float weight, float speed) override;
    // slot 4 MA 0x00052b80 AnimNode::StopAnimation: its queued start taken
    // out, the animation stopped with its ease-out; with `playFirst`,
    // animation 1 queued at weight and speed 1.
    bool stopAnimation(std::int32_t anim, bool playFirst) override;
    // slot 5 MA 0x00052410 AnimNode::GetAnimationProgress: -1 when not
    // playing.
    X87 animationProgress(std::int32_t anim) override;
    // slot 6 MA 0x000521d0 AnimNode::GetAnimationCount: 0 when not loaded.
    std::int32_t animationCount() override;
    // slot 7 MA 0x000523f0 (named AnimNode::GetAnimationName)
    const char* animationName(std::int32_t anim) override;
    // slot 8 MA 0x000525d0 AnimNode::SetAnimationWeight
    bool setAnimationWeight(std::int32_t anim, float weight) override;
    // slot 9 MA 0x00052450 (named AnimNode::GetAnimParam24): the weight.
    float animationWeight(std::int32_t anim) override;
    // slot 10 MA 0x00052650 AnimNode::SetAnimationSpeed
    void setAnimationSpeed(std::int32_t anim, float speed) override;
    // slot 11 MA 0x00052470 (named AnimNode::GetAnimParam20): the speed.
    float animationSpeed(std::int32_t anim) override;
    // slot 12 MA 0x00052680 AnimNode::SetSynchPoint
    void setSynchPoint(std::int32_t anim, float point) override;
    // slot 13 MA 0x00052490 (named AnimNode::GetAnimParam18): the synch
    // point.
    float synchPoint(std::int32_t anim) override;
    // slot 14 MA 0x000524b0 (named AnimNode::ResetAnimation): MA 0x00058930,
    // which has no effect.
    void resetAnimation(std::int32_t anim) override;

    // --- render item (vtable 0x2ebe5c) ------------------------------------------------------
    // slot 1 MA 0x00011690 (an /OPT:ICF "return true"): nothing to draw.
    bool render() override { return true; }
    // slot 2 MA 0x00052170 AnimNode::Prepare: marked dirty while animated in
    // the last second.
    bool prepare(const Frustum& frustum, const Vec3& eye) override;
    // slot 3 MA 0x00203230 (the base's "return true")
    // slot 4 MA 0x00071750 (an /OPT:ICF "return true")
    bool renderProjectedShadow(const Mat44& projection) override {
        (void)projection;
        return true;
    }
    // slot 5 MA 0x00011690 (the base's "return true")
    // slot 6 MA 0x001a9fa0 (an /OPT:ICF "return false")
    bool isTransparent() override { return false; }

    // --- non-virtual --------------------------------------------------------------------------
    // MA 0x00052230 AnimNode::LoadSkeleton: the `skeleton` key's file through
    // the manager (GetSkeleton).
    bool loadSkeleton(fmt::IniFile& ini, float version);
    // MA 0x00053610 AnimNode::LoadAnimations: `num_animations`, then each
    // [animationN] section (from 1) as an AnimControl with the handle N.
    bool loadAnimations(fmt::IniFile& ini, float version);
    // MA 0x00053d30: the bone table cleared to the skeleton's size, then the
    // first active child's subtree bound by name.
    bool bindBones();
    // MA 0x000522a0 AnimNode::BindBonesByName: `node` and its subtree (all
    // children): a node named like a bone (GrannyFindBoneByName, without
    // case) is that bone's, unless the bone has one already. Returns how
    // many were bound.
    std::int32_t bindBonesByName(SceneNode* node);
    // MA 0x00052590 AnimNode::GetBoneIndex: the bone `node` is bound to, or
    // -1.
    std::int32_t boneIndex(const SceneNode* node) const;
    // MA 0x000524e0 AnimNode::ApplyPoseToBones: each bound node whose
    // transform was not set in this frame (bit 15) gets the bone's position
    // and rotation (MA 0x00052340 GetBoneTransformMatrix; slots 12 and 13).
    bool applyPoseToBones(const model::LocalPose& pose);
    // MA 0x000528a0 AnimNode::HasActiveAnimation: a start queued, more than
    // one animation playing, or the one playing still running.
    bool hasActiveAnimation();
    // MA 0x00052c00 AnimNode::PruneFinishedControls: the animations that
    // ended leave the active list (the primary one with its handle); with
    // none left the node stops playing.
    bool pruneFinishedControls();
    // MA 0x00053460 AnimNode::QueueTransition: nothing when the animation is
    // queued already; a primary start replaces the queued primary ones. The
    // animation's speed is set at once.
    bool queueTransition(const Transition& transition);
    // MA 0x00053540 AnimNode::StartQueued: a primary start stops the primary
    // animation (with its ease-out) and replaces it; the animation plays on
    // the model instance (with its own speed) and joins the active list.
    bool startQueued(const Transition& transition);
    // MA 0x00053a50 AnimNode::ProcessTransitions: each queued start runs when
    // no primary animation plays, when it has no synch point, or when the
    // primary animation's progress passes its synch point (forward, through
    // the wrap or standing at 0); only one primary start a frame.
    bool processTransitions();
    // MA 0x00052160: the primary animation's handle.
    std::int32_t primaryAnimation() const { return m_primary; }

    // OpenMA: the skeleton a test or a tool gives the node (what
    // loadSkeleton takes from the resource cache, which is pending), with a
    // new reference and its model instance; the node counts as loaded.
    bool setSkeleton(GrannyModelResource* skeleton);
    // OpenMA: the animations (handle - 1), for tests and tools to fill as
    // loadAnimations does.
    std::vector<AnimControl>& animations() { return m_animations; }

    AnimationMgr* manager() const { return m_manager; }
    bool loaded() const { return m_loaded; }
    bool playing() const { return m_playing; }
    bool recentlyAnimated() const { return m_recentlyAnimated; }
    float lastActiveTime() const { return m_lastActive; }
    const std::vector<SceneNode*>& bones() const { return m_bones; }
    const std::list<std::int32_t>& activeAnimations() const { return m_active; }
    const std::list<Transition>& queue() const { return m_queue; }
    GrannyModelResource* skeleton() const { return m_skeleton; }
    model::ModelInstance* instance() const { return m_instance.get(); }

private:
    AnimControl& control(std::int32_t anim) { return m_animations[static_cast<std::size_t>(anim - 1)]; }
    // The original's debug check (the count, slot 6) before an access by
    // handle; its answer is not used.
    void checkHandle(std::int32_t anim);
    // The model's bone count (GrannyGetSourceSkeleton, MA 0x000719b0).
    int skeletonBoneCount() const;

    AnimationMgr* m_manager = nullptr;                // +0x168
    bool m_loaded = false;                            // +0x16c
    bool m_playing = false;                           // +0x16d
    bool m_recentlyAnimated = true;                   // +0x16e
    float m_lastActive = 0.0f;                        // +0x170 game clock of the last activity
    std::vector<SceneNode*> m_bones;                  // +0x174 by bone index
    std::vector<AnimControl> m_animations;            // +0x180
    std::int32_t m_primary = 0;                       // +0x18c
    std::list<std::int32_t> m_active;                 // +0x190 handles playing
    std::list<Transition> m_queue;                    // +0x194
    GrannyModelResource* m_skeleton = nullptr;        // +0x198
    std::unique_ptr<model::ModelInstance> m_instance; // +0x19c
};

} // namespace ma::engine
