#pragma once

// granny_model_instance and the controlled-animation binding: a model
// instance is a model (and its skeleton) that controls are bound to. Playing
// an animation on an instance creates a control and binds the animation's
// track group named after the model to the instance, mapping each transform
// track to the skeleton bone of the same name. Setting the instance's clock
// sets every bound control's clock; sampling accumulates every active
// control's tracks into a local pose, newest binding first, then fills and
// normalises it (LocalPose).
//
// Ownership: the caller owns controls (std::unique_ptr; destroying one is
// GrannyFreeControl) and instances (GrannyFreeModelInstance); whichever goes
// first unbinds itself from the other. The FileInfo the model and the
// animations come from must outlive both, as the game's resource cache
// keeps its Granny files loaded while they are in use.

#include "model/Control.h"
#include "model/FileInfo.h"
#include "model/LocalPose.h"

#include <list>
#include <memory>
#include <vector>

namespace ma::model {

// The binding of one control to one model instance for one track group
// (MA 0x73160 Granny::granny_model_control_binding::fn_73160 links it into
// both; the controlled-animation callbacks at 0x348934 fill it in, 0x74f00
// and 0x74f50, and sample it, 0x751b0).
struct AnimationBinding {
    Control* control = nullptr;
    ModelInstance* instance = nullptr;
    const Animation* animation = nullptr;
    const TrackGroup* trackGroup = nullptr;
    // trackGroup.accumulationFlags & 1. Only the runtime's root-motion query
    // (MA 0x75480) reads it, which the game never calls.
    bool accumulation = false;
    // Per transform track: the bone it drives (MA 0x74f50 looks each track's
    // name up in the instance's skeleton; a missing bone leaves the bone
    // count there, which no sampling range includes; -1 without a skeleton).
    std::vector<int> trackBones;

    // MA 0x751b0: add the tracks of bones in [firstBone, firstBone + count)
    // to the pose with the control's effective weight, sampled at its
    // clamped local clock; a weight of 0.001 or less adds nothing.
    void accumulate(int firstBone, int boneCount, LocalPose& pose) const;
};

class ModelInstance {
public:
    // MA 0x71990 (GrannyInstantiateModel) -> 0x73330.
    explicit ModelInstance(const Model& model) : m_model(&model) {}
    // MA 0x719a0 GrannyFreeModelInstance -> 0x73470: frees every binding
    // (MA 0x73300); the controls stay alive.
    ~ModelInstance();
    ModelInstance(const ModelInstance&) = delete;
    ModelInstance& operator=(const ModelInstance&) = delete;

    const Model& model() const { return *m_model; }
    // MA 0x719b0 GrannyGetSourceSkeleton -> 0x73370.
    const Skeleton* sourceSkeleton() const { return m_model->skeleton; }

    // MA 0x719c0 GrannySetModelClock -> 0x73390: every bound control's clock,
    // newest binding first.
    void setClock(float clock);
    // MA 0x719e0 GrannySampleModelAnimations -> 0x73410: begin a traversal,
    // accumulate every active control's binding (newest first, MA 0x733d0
    // and 0x73290), end the traversal with the skeleton's rest transforms.
    void sampleAnimations(int firstBone, int boneCount, LocalPose& pose) const;

    // Newest first.
    const std::list<AnimationBinding>& bindings() const { return m_bindings; }

private:
    friend class Control;
    friend std::unique_ptr<Control> playControlledAnimation(float startClock, const Animation& animation,
                                                            ModelInstance& instance);

    AnimationBinding& bind(Control& control, const Animation& animation, const TrackGroup& group);
    // MA 0x73240: remove the binding from this instance and its control.
    void unbind(AnimationBinding* binding);

    const Model* m_model;
    std::list<AnimationBinding> m_bindings;
};

// MA 0x71b70 GrannyPlayControlledAnimation -> 0x75740: a control starting at
// `startClock` (local clock 0, the animation's duration) that plays the
// animation's track group named after the instance's model on the
// instance; nullptr when the animation has no such track group.
std::unique_ptr<Control> playControlledAnimation(float startClock, const Animation& animation,
                                                 ModelInstance& instance);

} // namespace ma::model
