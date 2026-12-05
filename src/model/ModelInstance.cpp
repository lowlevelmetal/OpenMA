#include "model/ModelInstance.h"

#include "core/Log.h"
#include "model/Curve.h"
#include "model/X87.h"

#include <algorithm>

namespace ma::model {

using x87::st;
using x87::x;

namespace {

// The runtime's threshold below which a weight adds nothing (the float at
// 0x2e9b94).
constexpr float kMinimumWeight = 0.001f;

// MA 0x727f0: a curve with controls but no knots, which the exporter makes
// for preprocessing only.
bool uncompressed(const Curve& c) {
    return c.knots.empty() && !c.controls.empty();
}

} // namespace

// MA 0x751b0 (the sampling callback at 0x34893c). The control's weight is
// compared unrounded, each track's as the float it is stored as. The duration
// the runtime also fetches is not used by the curve step.
void AnimationBinding::accumulate(int firstBone, int boneCount, LocalPose& pose) const {
    const double weight = control->effectiveWeight();
    const float weightF = st(weight);
    if (!(weight > x(kMinimumWeight)))
        return;
    const float clock = control->clampedLocalClock();
    bool before = false;
    bool after = false;
    control->loopState(before, after);
    const auto& tracks = trackGroup->transformTracks;
    const int endBone = x87::add(firstBone, boneCount);
    for (std::size_t i = 0; i < tracks.size() && i < trackBones.size(); ++i) {
        const int bone = trackBones[i];
        if (bone < firstBone || bone >= endBone)
            continue;
        // (The runtime would scale this by the binding's track and model
        // masks; playControlledAnimation never sets them.)
        const float trackWeight = weightF;
        if (!(trackWeight > kMinimumWeight))
            continue;
        const TransformTrack& track = tracks[i];
        Transform t;
        t.flags = 0;
        if (!track.position.knots.empty()) {
            t.flags |= kHasPosition;
            sampleCurve(track.position, kPositionDimension, before, after, clock, t.position);
        }
        if (!track.orientation.knots.empty()) {
            t.flags |= kHasOrientation;
            sampleCurve(track.orientation, kOrientationDimension, before, after, clock, t.orientation);
        }
        if (!track.scaleShear.knots.empty()) {
            t.flags |= kHasScaleShear;
            sampleCurve(track.scaleShear, kScaleShearDimension, before, after, clock, t.scaleShear);
        }
        pose.accumulate(bone, trackWeight, t);
    }
}

// MA 0x73470 Granny::granny_model_control_binding::fn_73470.
ModelInstance::~ModelInstance() {
    while (!m_bindings.empty())
        unbind(&m_bindings.front());
}

// MA 0x73390 Granny::granny_model_control_binding::fn_73390.
void ModelInstance::setClock(float clock) {
    for (AnimationBinding& b : m_bindings)
        b.control->setClock(clock);
}

// MA 0x73410 Granny::granny_model_control_binding::fn_73410.
void ModelInstance::sampleAnimations(int firstBone, int boneCount, LocalPose& pose) const {
    pose.beginAccumulation();
    for (const AnimationBinding& b : m_bindings)
        if (b.control->isActive())
            b.accumulate(firstBone, boneCount, pose);
    pose.endAccumulation(firstBone, boneCount, sourceSkeleton());
}

// MA 0x73160 Granny::granny_model_control_binding::fn_73160 (the binding is
// put at the head of both lists), with the callbacks MA 0x74f00 and 0x74f50.
AnimationBinding& ModelInstance::bind(Control& control, const Animation& animation, const TrackGroup& group) {
    AnimationBinding& b = m_bindings.emplace_front();
    b.control = &control;
    b.instance = this;
    b.animation = &animation;
    b.trackGroup = &group;
    b.accumulation = (group.accumulationFlags & 1) != 0;
    const Skeleton* skeleton = sourceSkeleton();
    bool uncompressedTracks = false;
    b.trackBones.reserve(group.transformTracks.size());
    for (const TransformTrack& track : group.transformTracks) {
        int bone = -1;
        findBoneByName(skeleton, track.name, bone);
        b.trackBones.push_back(bone);
        if (uncompressed(track.position) || uncompressed(track.orientation) || uncompressed(track.scaleShear))
            uncompressedTracks = true;
    }
    if (uncompressedTracks)
        log::warn("model: the track group \"{}\" has uncompressed animation tracks, which are meant for "
                  "preprocessing only; they are ignored during playback",
                  group.name);
    control.m_bindings.insert(control.m_bindings.begin(), &b);
    return b;
}

// MA 0x73240 Granny::granny_model_control_binding::fn_73240.
void ModelInstance::unbind(AnimationBinding* binding) {
    auto& cb = binding->control->m_bindings;
    cb.erase(std::remove(cb.begin(), cb.end(), binding), cb.end());
    m_bindings.remove_if([binding](const AnimationBinding& b) { return &b == binding; });
}

// MA 0x75740 Granny::granny_controlled_animation::fn_75740, with 0x75590
// (one builder entry per track group of the animation), 0x756f0 (the
// instance goes to the entry of the model's track group) and 0x75630 (the
// control, then a binding per entry with an instance).
std::unique_ptr<Control> playControlledAnimation(float startClock, const Animation& animation,
                                                 ModelInstance& instance) {
    int index = 0;
    if (!findTrackGroupForModel(animation, instance.model().name, index))
        return nullptr;
    auto control = std::make_unique<Control>(startClock, animation.duration);
    instance.bind(*control, animation, *animation.trackGroups[static_cast<std::size_t>(index)]);
    return control;
}

} // namespace ma::model
