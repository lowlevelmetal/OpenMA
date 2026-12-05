// Transform math, basis conversion, controls, local poses and model
// instances: the parts of the Granny runtime SceneMgr's port calls.
#include "TestFiles.h"
#include "model/BasisConversion.h"
#include "model/Control.h"
#include "model/LocalPose.h"
#include "model/ModelInstance.h"
#include "model/Transform.h"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>

namespace ma::model {
namespace {

Quat axisAngle(double x, double y, double z, double degrees) {
    const double half = degrees * 3.14159265358979323846 / 360.0;
    const double s = std::sin(half);
    return {static_cast<float>(x * s), static_cast<float>(y * s), static_cast<float>(z * s),
            static_cast<float>(std::cos(half))};
}

void expectQuatNear(const Quat& a, const Quat& b, float tolerance = 1e-6f) {
    // q and -q are the same rotation.
    const float sign = (a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3]) < 0.0f ? -1.0f : 1.0f;
    for (std::size_t i = 0; i < 4; ++i)
        EXPECT_NEAR(a[i], sign * b[i], tolerance) << "component " << i;
}

TEST(Transform, QuaternionMatrixRoundTrip) {
    for (const Quat& q : {axisAngle(1, 0, 0, 30), axisAngle(0, 1, 0, 170), axisAngle(0, 0, 1, -90),
                          axisAngle(0.6, 0.0, 0.8, 200), Quat{0, 0, 0, 1}}) {
        const Mat3 m = quaternionToMatrix3x3(q);
        expectQuatNear(matrix3x3ToQuaternion(m), q);
    }
    // A rotation of 90 degrees about +Z takes +X to +Y (column vectors).
    const Mat3 m = quaternionToMatrix3x3(axisAngle(0, 0, 1, 90));
    EXPECT_NEAR(m[0], 0.0f, 1e-7f);
    EXPECT_NEAR(m[3], 1.0f, 1e-7f);
    EXPECT_NEAR(m[1], -1.0f, 1e-7f);
}

TEST(Transform, InvertAndMultiply) {
    const Mat3 a = {2, 0, 1, 0, 3, 0, 1, 0, 1};
    Mat3 inv{};
    ASSERT_TRUE(invert3x3(inv, a));
    const Mat3 id = multiply3x3(a, inv);
    for (std::size_t i = 0; i < 9; ++i)
        EXPECT_NEAR(id[i], (i % 4 == 0) ? 1.0f : 0.0f, 1e-6f);
    Mat3 untouched{};
    untouched.fill(5.0f);
    EXPECT_FALSE(invert3x3(untouched, Mat3{1, 2, 3, 2, 4, 6, 0, 0, 1}));
    EXPECT_EQ(untouched[0], 5.0f);
}

TEST(Transform, ContinuityFlipsAgainstThePrevious) {
    std::vector<float> q = {0, 0, 0, 1, 0, 0, 0, -1, 0, 0, 0.1f, -0.9f};
    ensureQuaternionContinuity(3, q);
    EXPECT_EQ(q[3], 1.0f);
    EXPECT_EQ(q[7], 1.0f);
    EXPECT_EQ(q[11], 0.9f);
    EXPECT_EQ(q[10], -0.1f);
}

// The game's basis (MA 0x510f0) from 3D Studio MAX's: (x, y, z) -> (-x, z, -y).
TEST(BasisConversion, MaxToTheGame) {
    const auto f = test::makeTestFile();
    auto info = loadFileInfo(f.bytes);
    ASSERT_TRUE(info);
    BasisConversion c;
    ASSERT_TRUE(computeMechAssaultBasisConversion(*info, c));
    EXPECT_EQ(c.linear, (Mat3{-1, 0, 0, 0, 0, 1, 0, -1, 0}));
    EXPECT_EQ(c.inverseLinear, (Mat3{-1, 0, 0, 0, 0, -1, 0, 1, 0}));
    EXPECT_EQ(c.affine, (Vec3{0, 0, 0}));

    transformFile(*info, c);
    const Bone& root = info->skeletons[0]->bones[0];
    EXPECT_EQ(root.transform.position, (Vec3{-1, 3, -2}));
    // The inverse world translation (-1, -2, -3) converts like a point.
    EXPECT_EQ(root.inverseWorldTransform[12], 1.0f);
    EXPECT_EQ(root.inverseWorldTransform[13], -3.0f);
    EXPECT_EQ(root.inverseWorldTransform[14], 2.0f);
    // A rotation about MAX's +Z (up) becomes one about the game's +Y (up),
    // the handedness change reversing its sense.
    const TrackGroup& g = *info->animations[0]->trackGroups[0];
    const auto& oc = g.transformTracks[0].orientation.controls;
    expectQuatNear({oc[4], oc[5], oc[6], oc[7]}, axisAngle(0, 1, 0, -30));
    EXPECT_EQ(g.transformTracks[0].position.controls, (std::vector<float>{-0.5f, 0.0f, 0.0f}));
}

TEST(BasisConversion, NeedsTheArtToolInfo) {
    FileInfo info;
    BasisConversion c;
    c.affine = {7, 7, 7};
    EXPECT_FALSE(computeMechAssaultBasisConversion(info, c));
    EXPECT_EQ(c.affine, (Vec3{7, 7, 7}));
}

TEST(Control, StartsAtTheStartClock) {
    Control c(10.0f, 2.0f);
    EXPECT_EQ(c.clock(), 10.0f);
    EXPECT_EQ(c.rawLocalClock(), 0.0f);
    EXPECT_EQ(c.speed(), 1.0f);
    EXPECT_EQ(c.loopCount(), 1);
    EXPECT_TRUE(c.isActive());
    EXPECT_FALSE(c.isComplete());
    EXPECT_DOUBLE_EQ(c.effectiveWeight(), 1.0);
    EXPECT_DOUBLE_EQ(c.durationLeft(), 2.0);
}

TEST(Control, PlaysOnceThenHoldsTheEnd) {
    Control c(0.0f, 2.0f);
    c.setClock(1.5f);
    EXPECT_EQ(c.rawLocalClock(), 1.5f);
    c.setClock(3.0f);
    // One loop: no wrap; the sampler clamps.
    EXPECT_EQ(c.rawLocalClock(), 3.0f);
    EXPECT_EQ(c.clampedLocalClock(), 2.0f);
    EXPECT_EQ(c.loopIndex(), 0);
    bool before = true, after = true;
    c.loopState(before, after);
    EXPECT_FALSE(before);
    EXPECT_FALSE(after);
}

TEST(Control, LoopsWrapTheLocalClock) {
    Control c(0.0f, 2.0f);
    c.setLoopCount(3);
    c.setClock(5.0f);
    EXPECT_EQ(c.loopIndex(), 2);
    EXPECT_EQ(c.rawLocalClock(), 1.0f);
    bool before = false, after = true;
    c.loopState(before, after);
    EXPECT_TRUE(before);
    EXPECT_FALSE(after);
    // On the last loop it no longer wraps.
    c.setClock(8.0f);
    EXPECT_EQ(c.loopIndex(), 2);
    EXPECT_EQ(c.rawLocalClock(), 4.0f);
    EXPECT_DOUBLE_EQ(c.durationLeft(), -2.0);
}

TEST(Control, ReversedPlaybackWrapsBackwards) {
    Control c(0.0f, 2.0f);
    c.setLoopCount(0); // forever
    c.setSpeed(-1.0f);
    c.setClock(0.5f);
    // -0.5 wraps: chop(-0.25) = 0 loops, remainder -0.5 lifted to 1.5.
    EXPECT_EQ(c.loopIndex(), 0);
    EXPECT_EQ(c.rawLocalClock(), 1.5f);
    EXPECT_DOUBLE_EQ(c.durationLeft(), 1.0e9);
    c.setClock(5.0f);
    // 1.5 - 4.5 = -3: chop(-1.5) = -1 loop, remainder -1 lifted to 1.
    EXPECT_EQ(c.loopIndex(), -1);
    EXPECT_EQ(c.rawLocalClock(), 1.0f);
}

TEST(Control, DurationLeftCountsTheRemainingLoops) {
    Control c(0.0f, 2.0f);
    c.setLoopCount(3);
    c.setSpeed(2.0f);
    c.setClock(0.5f); // local 1
    EXPECT_DOUBLE_EQ(c.durationLeft(), 0.5 * 2.0 * 2.0 + 1.0 * 0.5);
    c.setSpeed(0.0f);
    EXPECT_DOUBLE_EQ(c.durationLeft(), 0.0);
}

// The loop count as 32-bit integer arithmetic does it: a quotient too large
// for an int32 converts to INT32_MIN (MA 0x74940), and adding it twice
// wraps back to 0, as the runtime's ADD does.
TEST(Control, LoopIndexArithmeticWraps) {
    Control c(0.0f, 1e-30f);
    c.setLoopCount(0);
    c.setClock(1e30f);
    EXPECT_EQ(c.loopIndex(), std::numeric_limits<std::int32_t>::min());
    c.setClock(2e30f);
    EXPECT_EQ(c.loopIndex(), 0);
    LocalPose pose(2);
    EXPECT_FALSE(pose.endAccumulation(1, std::numeric_limits<int>::max(), nullptr));
}

TEST(Control, CompletesAtItsCompletionClock) {
    Control c(0.0f, 1.0f);
    c.completeAt(2.0f);
    c.setClock(1.5f);
    EXPECT_FALSE(c.isComplete());
    c.setClock(2.0f);
    EXPECT_TRUE(c.isComplete());
}

TEST(Control, EaseInAndOut) {
    Control c(1.0f, 4.0f);
    c.setWeight(0.5f);
    EXPECT_EQ(c.easeIn(2.0f, false), 3.0f);
    EXPECT_DOUBLE_EQ(c.easeCurveMultiplier(), 0.0);
    c.setClock(2.0f);
    // Halfway along {0, 0, 1, 1}: 3 * 0.25 * 0.5 + 0.125 = 0.5.
    EXPECT_DOUBLE_EQ(c.easeCurveMultiplier(), 0.5);
    EXPECT_DOUBLE_EQ(c.effectiveWeight(), 0.25);
    c.setClock(3.5f);
    EXPECT_DOUBLE_EQ(c.easeCurveMultiplier(), 1.0);

    // Easing out from the full weight over 1 s.
    EXPECT_EQ(c.easeOut(1.0f), 4.5f);
    EXPECT_DOUBLE_EQ(c.easeCurveMultiplier(), 1.0);
    c.setClock(4.0f);
    EXPECT_DOUBLE_EQ(c.easeCurveMultiplier(), 0.5);
    c.setClock(5.0f);
    EXPECT_DOUBLE_EQ(c.easeCurveMultiplier(), 0.0);

    // Easing in again from the current value (0) cancels the ease-out.
    c.easeIn(1.0f, true);
    EXPECT_DOUBLE_EQ(c.easeCurveMultiplier(), 0.0);
    c.setClock(6.0f);
    EXPECT_DOUBLE_EQ(c.easeCurveMultiplier(), 1.0);
}

TEST(LocalPose, NewPosesAreZeroed) {
    LocalPose pose(3);
    EXPECT_EQ(pose.boneCount(), 3);
    EXPECT_FLOAT_EQ(pose.fillThreshold(), 0.2f);
    ASSERT_NE(pose.transform(2), nullptr);
    EXPECT_EQ(pose.transform(2)->orientation, (Quat{0, 0, 0, 0}));
    EXPECT_EQ(pose.transform(3), nullptr);
    EXPECT_EQ(pose.transform(-1), nullptr);
}

TEST(LocalPose, BlendsNormalisesAndFills) {
    Skeleton rest;
    rest.bones.resize(3);
    rest.bones[0].transform.position = {9, 9, 9};
    rest.bones[1].transform.position = {0, 10, 0};
    rest.bones[2].transform.position = {4, 0, 0};
    LocalPose pose(3);
    pose.beginAccumulation();
    Transform a;
    a.flags = kHasPosition;
    a.position = {1, 0, 0};
    Transform b;
    b.flags = kHasPosition | kHasOrientation;
    b.position = {3, 0, 0};
    b.orientation = {0, 0, 0, -1}; // the other hemisphere: added negated
    pose.accumulate(0, 1.0f, a);
    pose.accumulate(0, 1.0f, b);
    pose.accumulate(1, 0.1f, a);
    ASSERT_TRUE(pose.endAccumulation(0, 3, &rest));
    // Bone 0: (1 + 3) / 2, the orientations cancel nothing.
    EXPECT_EQ(pose.transform(0)->position, (Vec3{2, 0, 0}));
    EXPECT_EQ(pose.transform(0)->flags, kHasPosition | kHasOrientation);
    EXPECT_NEAR(pose.transform(0)->orientation[3], 1.0f, 1e-7f);
    // Bone 1: weight 0.1 is below 0.2, so the rest is blended in with 0.1.
    EXPECT_NEAR(pose.transform(1)->position[0], 0.5f, 1e-5f);
    EXPECT_NEAR(pose.transform(1)->position[1], 5.0f, 1e-5f);
    // Bone 2: untouched, the rest transform.
    EXPECT_EQ(pose.transform(2)->position, (Vec3{4, 0, 0}));
    EXPECT_FALSE(pose.endAccumulation(3, 1, &rest));
    EXPECT_FALSE(pose.endAccumulation(0, 4, &rest));
}

// MA 0x775e0: the second sample's quaternion is added negated unless the dot
// product with the first is at least 0; a NaN dot product negates it too
// (the compare's "below" flag is set when unordered).
TEST(LocalPose, ANaNDotProductAddsTheQuaternionNegated) {
    LocalPose pose(1);
    pose.beginAccumulation();
    Transform a;
    a.orientation = {0.0f, 0.0f, 0.0f, 1.0f};
    Transform b;
    b.orientation = {std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.6f, 0.8f};
    pose.accumulate(0, 1.0f, a);
    pose.accumulate(0, 0.5f, b);
    const Quat& q = pose.entry(0).transform.orientation;
    EXPECT_TRUE(std::isnan(q[0]));
    EXPECT_EQ(q[1], 0.0f);
    EXPECT_EQ(q[2], static_cast<float>(-0.5 * static_cast<double>(0.6f)));
    EXPECT_EQ(q[3], static_cast<float>(-0.5 * static_cast<double>(0.8f) + 1.0));
}

// MA 0x52340: position as is, the rotation transposed for row vectors.
TEST(LocalPose, BoneTransformMatrixForTheScene) {
    LocalPose pose(1);
    Transform* t = pose.transform(0);
    ASSERT_TRUE(t);
    t->position = {1, 2, 3};
    t->orientation = axisAngle(0, 0, 1, 90);
    t->scaleShear = {2, 0, 0, 0, 2, 0, 0, 0, 2}; // ignored
    Vec3 position{};
    std::array<float, 16> m{};
    ASSERT_TRUE(getBoneTransformMatrix(0, pose, position, m));
    EXPECT_EQ(position, (Vec3{1, 2, 3}));
    const Mat3 g = quaternionToMatrix3x3(t->orientation);
    EXPECT_EQ(m, (std::array<float, 16>{g[0], g[3], g[6], 0, g[1], g[4], g[7], 0, g[2], g[5], g[8], 0, 0, 0,
                                        0, 1}));
    // +X as a row vector goes to +Y.
    EXPECT_NEAR(m[1], 1.0f, 1e-7f);
    EXPECT_FALSE(getBoneTransformMatrix(1, pose, position, m));
}

TEST(ModelInstance, PlaysSamplesAndUnbinds) {
    const auto f = test::makeTestFile();
    const auto info = loadFileInfo(f.bytes);
    ASSERT_TRUE(info);
    const Model& model = *info->models[0];
    const Animation& anim = *info->animations[0];
    auto instance = std::make_unique<ModelInstance>(model);
    EXPECT_EQ(instance->sourceSkeleton(), info->skeletons[0]);
    auto control = playControlledAnimation(0.0f, anim, *instance);
    ASSERT_TRUE(control);
    ASSERT_EQ(instance->bindings().size(), 1u);
    const AnimationBinding& b = instance->bindings().front();
    EXPECT_EQ(b.control, control.get());
    EXPECT_EQ(b.trackGroup, anim.trackGroups[0]);
    // "arm" is bone 1; "nobone" is missing: the bone count.
    EXPECT_EQ(b.trackBones, (std::vector<int>{1, 2}));

    LocalPose pose(2);
    instance->setClock(0.5f);
    EXPECT_EQ(control->rawLocalClock(), 0.5f);
    instance->sampleAnimations(0, 2, pose);
    // Bone 0 has no track: the skeleton's rest transform.
    EXPECT_EQ(pose.transform(0)->position, (Vec3{1, 2, 3}));
    // Bone 1: the constant position and the orientation at 0.5 s, in the
    // middle knot span: 1/8, 3/4 and 1/8 of the 0, 30 and 60 degree
    // controls, i.e. 30 degrees about +Z. The curve's one Newton step leaves
    // the blend slightly short of unit length, and a single full-weight
    // sample is not normalised again.
    EXPECT_EQ(pose.transform(1)->position, (Vec3{0.5f, 0, 0}));
    EXPECT_EQ(pose.transform(1)->flags, kHasPosition | kHasOrientation);
    expectQuatNear(pose.transform(1)->orientation, axisAngle(0, 0, 1, 30), 2e-4f);

    // A second control on the same instance blends in, newest first.
    auto second = playControlledAnimation(0.5f, anim, *instance);
    ASSERT_TRUE(second);
    EXPECT_EQ(&instance->bindings().front(), second->bindings().front());
    // An animation without the model's track group plays nothing.
    Animation other = anim;
    other.trackGroups = {};
    EXPECT_FALSE(playControlledAnimation(0.0f, other, *instance));

    // Freeing a control unbinds it; freeing the instance unbinds the rest.
    control.reset();
    EXPECT_EQ(instance->bindings().size(), 1u);
    instance.reset();
    EXPECT_TRUE(second->bindings().empty());
}

TEST(ModelInstance, InactiveOrWeightlessControlsAddNothing) {
    const auto f = test::makeTestFile();
    const auto info = loadFileInfo(f.bytes);
    ASSERT_TRUE(info);
    ModelInstance instance(*info->models[0]);
    auto control = playControlledAnimation(0.0f, *info->animations[0], instance);
    ASSERT_TRUE(control);
    control->setWeight(0.001f); // not above the runtime's 0.001
    LocalPose pose(2);
    instance.sampleAnimations(0, 2, pose);
    EXPECT_EQ(pose.transform(1)->position, (Vec3{0, 0, 0})); // the rest transform of "Arm"
    EXPECT_EQ(pose.entry(1).count, 0);
}

} // namespace
} // namespace ma::model
