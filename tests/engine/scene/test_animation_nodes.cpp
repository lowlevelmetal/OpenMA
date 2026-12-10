// Unit E10: the animation manager, its Granny resources, the animation
// controls and the animation node (docs/parity/E10-scene-node-types.md), on
// the model module's small synthetic .gr2 (a skeleton "skel" of "root" and
// "arm", a model, and the animation "walk" of the track group "MECH"). Each
// test names the original function whose rule it checks; the references are
// the model module's own sampling of the same file.
#include "TestData.h"
#include "core/File.h"
#include "engine/core/GameTimer.h"
#include "engine/scene/AnimControl.h"
#include "engine/scene/AnimNode.h"
#include "engine/scene/AnimationMgr.h"
#include "engine/spatial/Frustum.h"
#include "fmt/IniFile.h"
#include "model/Control.h"
#include "model/ModelInstance.h"
#include "model/TestFiles.h"
#include "vfs/FileManager.h"
#include "vfs/XdvdfsImage.h"

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <limits>
#include <memory>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;
using namespace ma::engine::node_flags;

namespace {

// The engine's INI files end their lines with CR LF (IniFile::Parse splits on CR).
fmt::IniFile iniOf(std::string_view lines, std::string_view section) {
    std::string text;
    for (char c : lines) {
        if (c == '\n')
            text += '\r';
        text += c;
    }
    fmt::IniFile ini;
    ini.parse(test::bytesOf(text));
    EXPECT_TRUE(ini.findSection(section));
    return ini;
}

// A file manager with one package, D:\test.mgf, holding the synthetic file
// as \anim\test.gr2.
std::unique_ptr<vfs::FileManager> filesWithTestGr2() {
    auto manager = std::make_unique<vfs::FileManager>();
    const std::vector<test::MgfFile> files = {{"\\anim\\test.gr2", test::makeTestFile().bytes}};
    auto image = vfs::XdvdfsImage::openImage(
        std::make_shared<MemoryFile>(test::makeXdvdfsImage({{"test.mgf", test::makeMgfArchive(files)}})),
        "test");
    EXPECT_TRUE(image);
    manager->mapDrive('D', image);
    EXPECT_TRUE(manager->addPackage("D:\\test.mgf"));
    return manager;
}

// The game's conversion of the file, done by the model module directly.
model::FileInfo referenceFile() {
    auto info = model::loadFileInfo(test::makeTestFile().bytes);
    EXPECT_TRUE(info);
    model::BasisConversion basis;
    EXPECT_TRUE(model::computeMechAssaultBasisConversion(*info, basis));
    model::transformFile(*info, basis);
    return std::move(*info);
}

struct Rig {
    std::unique_ptr<vfs::FileManager> files = filesWithTestGr2();
    AnimationMgr manager;
    GrannyModelResource* skeleton = nullptr;
    GrannyAnimationResource* walk = nullptr;
    AnimNode* node = nullptr;
    SceneNode* root = nullptr;
    SceneNode* arm = nullptr;

    Rig() {
        manager.setFileManager(files.get());
        manager.initGranny();
        skeleton = static_cast<GrannyModelResource*>(manager.createResource("skel", AnimationMgr::kModel));
        walk =
            static_cast<GrannyAnimationResource*>(manager.createResource("walk", AnimationMgr::kAnimation));
        EXPECT_TRUE(skeleton->loadResource("anim\\test.gr2"));
        EXPECT_TRUE(walk->loadResource("anim\\test.gr2"));
        skeleton->addRef();
        walk->addRef();
        node = new AnimNode(&manager);
        EXPECT_TRUE(node->setSkeleton(skeleton));
        root = new SceneNode();
        root->setName("ROOT"); // bones are found without case
        arm = new SceneNode();
        arm->setName("arm");
        root->addChild(arm);
        node->addChild(root);
    }
    ~Rig() {
        node->destroyTree();
        walk->release();
        skeleton->release();
    }
    // The animation "walk" as handle 1, from its section.
    void addWalk(std::string_view settings) {
        AnimControl control(1);
        fmt::IniFile ini = iniOf(settings, "[animation1]");
        EXPECT_TRUE(control.loadSettings(ini));
        control.setAnimation(walk);
        node->animations().push_back(control);
    }
};

void expectBoneSample(const SceneNode& node, int bone, const model::LocalPose& pose) {
    model::Vec3 position{};
    std::array<float, 16> rotation{};
    ASSERT_TRUE(model::getBoneTransformMatrix(bone, pose, position, rotation));
    EXPECT_EQ(node.position(), (Vec3{position[0], position[1], position[2]}));
    Transform t = node.rotation();
    const Mat44& m = t.matrix();
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
            EXPECT_EQ(m.m[r][c], rotation[static_cast<std::size_t>(r * 4 + c)]) << r << ", " << c;
}

constexpr std::string_view kWalkLoops = "[animation1]\nname = \"walk\"\nloop_count = -1\nprimary = true\n"
                                        "synch_point = -1\nblend_in_duration = 0\n";

} // namespace

// MA 0x00050f50, MA 0x00051330 InitGranny, MA 0x00051370, MA 0x00051190
// GetLocalPose
TEST(AnimationManager, InitOnceAndGrowThePose) {
    AnimationMgr manager;
    EXPECT_FALSE(manager.initialised());
    EXPECT_FALSE(manager.shutdownGranny());
    EXPECT_TRUE(manager.initGranny());
    EXPECT_FALSE(manager.initGranny());
    model::LocalPose* pose = manager.localPose(10);
    ASSERT_NE(pose, nullptr);
    EXPECT_EQ(pose->boneCount(), 64);
    EXPECT_EQ(manager.localPose(64), pose);
    EXPECT_EQ(manager.localPose(80)->boneCount(), 80);
    EXPECT_TRUE(manager.shutdownGranny());
    EXPECT_FALSE(manager.initialised());
}

// MA 0x00051050 CreateResource, MA 0x00058720 / 0x000587d0 (the loads), MA
// 0x00051390 LoadGrannyFile, MA 0x000510f0 ComputeBasis: the first file
// read fixes the conversion; both resources take the synthetic file, which
// has one model and one animation.
TEST(AnimationManager, ResourcesLoadAndConvertTheFile) {
    auto files = filesWithTestGr2();
    AnimationMgr manager;
    manager.setFileManager(files.get());
    auto* a = static_cast<GrannyResource*>(manager.createResource("x", AnimationMgr::kAnimation));
    auto* m = static_cast<GrannyResource*>(manager.createResource("x", 7));
    EXPECT_NE(dynamic_cast<GrannyAnimationResource*>(a), nullptr);
    EXPECT_NE(dynamic_cast<GrannyModelResource*>(m), nullptr);
    EXPECT_FALSE(manager.basisComputed());
    EXPECT_FALSE(a->loadResource("anim\\missing.gr2"));
    EXPECT_FALSE(manager.basisComputed());
    ASSERT_TRUE(a->loadResource("anim\\test.gr2"));
    EXPECT_TRUE(manager.basisComputed());
    ASSERT_TRUE(m->loadResource("anim\\test.gr2"));
    const model::FileInfo reference = referenceFile();
    const auto* animation = static_cast<GrannyAnimationResource*>(a)->animation();
    const auto* model = static_cast<GrannyModelResource*>(m)->model();
    ASSERT_NE(animation, nullptr);
    ASSERT_NE(model, nullptr);
    EXPECT_EQ(animation->name, "walk");
    EXPECT_EQ(model->skeleton->bones[0].transform, reference.skeletons[0]->bones[0].transform);
    EXPECT_EQ(animation->trackGroups[0]->transformTracks[0].orientation.controls,
              reference.animations[0]->trackGroups[0]->transformTracks[0].orientation.controls);
    // GetAnimation and GetSkeleton go through the resource cache: a new
    // resource the first time, the same one (a new reference) the second.
    GrannyAnimationResource* found = nullptr;
    ASSERT_TRUE(manager.getAnimation("anim\\test.gr2", 2.0f, &found));
    ASSERT_NE(found, nullptr);
    EXPECT_NE(found, a);
    GrannyAnimationResource* again = nullptr;
    ASSERT_TRUE(manager.getAnimation("anim\\test.gr2", 2.0f, &again));
    EXPECT_EQ(again, found);
    again->release();
    found->release(); // the last reference: the registry forgets it
    a->addRef();
    a->release();
    m->addRef();
    m->release();
}

// MA 0x00058c00 (the defaults), MA 0x00058d30 (the settings), MA 0x00058b30
// SetSynchPoint
TEST(AnimationControls, DefaultsSettingsAndSynchPoints) {
    AnimControl control(3);
    EXPECT_EQ(control.id(), 3);
    EXPECT_EQ(control.synchPoint(), -1.0f);
    EXPECT_EQ(control.blendIn(), 0.2f);
    EXPECT_EQ(control.blendOut(), 0.2f);
    EXPECT_EQ(control.speed(), 1.0f);
    EXPECT_EQ(control.weight(), 1.0f);
    EXPECT_FALSE(control.primary());
    EXPECT_FALSE(control.playing());
    EXPECT_EQ(control.progress(), 0.0);

    EXPECT_TRUE(control.setSynchPoint(-1.0f));
    EXPECT_TRUE(control.setSynchPoint(0.0f));
    EXPECT_TRUE(control.setSynchPoint(1.0f));
    EXPECT_EQ(control.synchPoint(), 1.0f);
    EXPECT_FALSE(control.setSynchPoint(1.5f));
    EXPECT_FALSE(control.setSynchPoint(-0.5f));
    EXPECT_EQ(control.synchPoint(), 1.0f);

    fmt::IniFile ini = iniOf("[a]\nname = \"run_fwd\"\nloop_count = 2\nprimary = false\nsynch_point = 0.5\n"
                             "blend_out_duration = 0.4\nreversed = true\n",
                             "[a]");
    ASSERT_TRUE(control.loadSettings(ini));
    EXPECT_EQ(control.name(), "run_fwd");
    EXPECT_EQ(control.loopCount(), 2);
    EXPECT_FALSE(control.primary());
    EXPECT_EQ(control.synchPoint(), 0.5f);
    EXPECT_EQ(control.blendIn(), 0.2f);
    EXPECT_EQ(control.blendOut(), 0.4f);
    EXPECT_TRUE(control.reversed());
    // `primary` is "true" or "false" exactly; the four keys are required.
    for (std::string_view text : {"[a]\nname = \"x\"\nloop_count = 1\nprimary = True\nsynch_point = 0\n",
                                  "[a]\nname = \"x\"\nloop_count = 1\nprimary = true\n",
                                  "[a]\nname = \"x\"\nprimary = true\nsynch_point = 0\n",
                                  "[a]\nname = \"x\"\nloop_count = 1\nprimary = true\nsynch_point = 2\n"}) {
        AnimControl bad(1);
        fmt::IniFile badIni = iniOf(text, "[a]");
        EXPECT_FALSE(bad.loadSettings(badIni)) << text;
    }
}

// MA 0x00053150 AnimNode::AnimNode, MA 0x00052100 GetInterface, MA
// 0x000521d0, MA 0x000521f0 FindAnimation, MA 0x000523f0
TEST(AnimationNodes, InterfacesAndLookups) {
    Rig rig;
    EXPECT_EQ(rig.node->type(), SceneNodeType::AnimNode);
    EXPECT_TRUE(rig.node->recentlyAnimated());
    void* item = nullptr;
    ASSERT_TRUE(rig.node->getInterface(4, &item));
    EXPECT_EQ(item, static_cast<AnimationControl*>(rig.node));
    ASSERT_TRUE(rig.node->getInterface(1, &item));
    EXPECT_EQ(item, static_cast<RenderItem*>(rig.node));
    EXPECT_FALSE(rig.node->getInterface(3, &item));
    rig.addWalk(kWalkLoops);
    EXPECT_EQ(rig.node->animationCount(), 1);
    EXPECT_EQ(rig.node->findAnimation("wal"), 1);
    EXPECT_EQ(rig.node->findAnimation("WALK"), 0) << "strstr, with case";
    EXPECT_STREQ(rig.node->animationName(1), "walk");
    EXPECT_EQ(rig.node->animationProgress(1), -1.0);
}

// MA 0x00053d30, MA 0x000522a0 BindBonesByName (names without case), MA
// 0x00052590 GetBoneIndex
TEST(AnimationNodes, BonesBindByNameUnderTheFirstChild) {
    Rig rig;
    ASSERT_TRUE(rig.node->bindBones());
    ASSERT_EQ(rig.node->bones().size(), 2u);
    EXPECT_EQ(rig.node->bones()[0], rig.root);
    EXPECT_EQ(rig.node->bones()[1], rig.arm);
    EXPECT_EQ(rig.node->boneIndex(rig.arm), 1);
    EXPECT_EQ(rig.node->boneIndex(rig.node), -1);
    // A second node of the same name does not take the bone.
    auto* twin = new SceneNode();
    twin->setName("arm");
    rig.arm->addChild(twin);
    ASSERT_TRUE(rig.node->bindBones());
    EXPECT_EQ(rig.node->bones()[1], rig.arm);
}

// MA 0x00053990 PlayAnimationIdx, MA 0x00053460 QueueTransition, MA
// 0x00053a50 ProcessTransitions, MA 0x00053540 StartQueued, MA 0x00058990
// Play, MA 0x000526b0 ComputeWorldMatrix, MA 0x000524e0 ApplyPoseToBones:
// the bones take the model's sample at the game clock.
TEST(AnimationNodes, PlayingPosesTheBonesAtTheGameClock) {
    Rig rig;
    rig.addWalk(kWalkLoops);
    ASSERT_TRUE(rig.node->bindBones());
    gameTimer().reset(10.0);
    rig.node->playAnimationIndex(1, 1.0f, 1.0f);
    ASSERT_EQ(rig.node->queue().size(), 1u);
    EXPECT_TRUE(rig.node->updateTransforms(true));
    EXPECT_TRUE(rig.node->queue().empty());
    EXPECT_EQ(rig.node->activeAnimations(), (std::list<std::int32_t>{1}));
    EXPECT_EQ(rig.node->primaryAnimation(), 1);
    EXPECT_TRUE(rig.node->playing());

    // The reference: the same file played at 10 s, sampled at 10.5 s.
    const model::FileInfo reference = referenceFile();
    model::ModelInstance instance(*reference.models[0]);
    auto control = model::playControlledAnimation(10.0f, *reference.animations[0], instance);
    ASSERT_TRUE(control);
    control->setSpeed(1.0f);
    control->setLoopCount(0);
    gameTimer().reset(10.5);
    rig.node->updateTransforms(true);
    instance.setClock(10.5f);
    model::LocalPose pose(2);
    instance.sampleAnimations(0, 2, pose);
    expectBoneSample(*rig.root, 0, pose);
    expectBoneSample(*rig.arm, 1, pose);
    EXPECT_EQ(rig.node->animationProgress(1), static_cast<X87>(0.5f) / reference.animations[0]->duration);

    // A bone whose transform game code set this frame keeps it.
    rig.arm->setPosition({9, 9, 9});
    gameTimer().reset(10.75);
    rig.node->updateTransforms(true);
    EXPECT_EQ(rig.arm->position(), (Vec3{9, 9, 9}));
    gameTimer().reset(0.0);
}

// MA 0x00052b80 StopAnimation, MA 0x00058ab0 Stop, MA 0x00052c00
// PruneFinishedControls, MA 0x000528a0 HasActiveAnimation, MA 0x00053cb0
// UpdateTransforms (the activity clock)
TEST(AnimationNodes, StoppingEndsPlayAndTheActivityFades) {
    Rig rig;
    rig.addWalk("[animation1]\nname = \"walk\"\nloop_count = -1\nprimary = true\nsynch_point = -1\n"
                "blend_in_duration = 0\nblend_out_duration = 0\n");
    ASSERT_TRUE(rig.node->bindBones());
    gameTimer().reset(20.0);
    rig.node->playAnimationIndex(1, 1.0f, 1.0f);
    rig.node->updateTransforms(true);
    ASSERT_TRUE(rig.node->playing());
    EXPECT_EQ(rig.node->lastActiveTime(), 20.0f);
    EXPECT_TRUE(rig.node->stopAnimation(1, false));
    // Completed at the game clock, freed at the next look at the controls.
    gameTimer().reset(20.1);
    rig.node->updateTransforms(true);
    EXPECT_FALSE(rig.node->playing());
    EXPECT_TRUE(rig.node->activeAnimations().empty());
    EXPECT_EQ(rig.node->primaryAnimation(), 0);
    EXPECT_TRUE(rig.node->recentlyAnimated()) << "within a second of the last activity";
    gameTimer().reset(21.5);
    rig.node->updateTransforms(true);
    EXPECT_FALSE(rig.node->recentlyAnimated());
    // Prepare dirties the node only while it was animated recently.
    rig.node->updateTransforms(true);
    rig.node->prepare(Frustum{}, Vec3{});
    EXPECT_EQ(rig.node->flags() & kLocalDirty, 0u);
    gameTimer().reset(0.0);
}

// MA 0x000588d0 AnimControl::GetProgress, MA 0x00058940: the clock is
// compared with the duration by C0 alone (`test ah,1`), so an unordered
// (NaN) clock counts as before the end: the progress is the NaN quotient and
// a single loop still runs.
TEST(AnimationNodes, ANanClockCountsAsBeforeTheEnd) {
    Rig rig;
    rig.addWalk("[animation1]\nname = \"walk\"\nloop_count = 1\nprimary = true\nsynch_point = -1\n"
                "blend_in_duration = 0\n");
    gameTimer().reset(30.0);
    rig.node->playAnimationIndex(1, 1.0f, 1.0f);
    rig.node->updateTransforms(true);
    AnimControl& walk = rig.node->animations()[0];
    ASSERT_TRUE(walk.playing());
    ASSERT_NE(walk.control(), nullptr);
    EXPECT_TRUE(walk.running());
    walk.control()->setClock(std::numeric_limits<float>::quiet_NaN());
    EXPECT_TRUE(std::isnan(walk.progress()));
    EXPECT_TRUE(walk.running());
    gameTimer().reset(0.0);
}

// MA 0x00053460 QueueTransition: a queued animation is not queued twice; a
// primary start replaces the queued primary ones; the speed is set at once.
TEST(AnimationNodes, QueueReplacesPrimaryStarts) {
    Rig rig;
    rig.addWalk(kWalkLoops);
    AnimControl second(2);
    fmt::IniFile ini = iniOf(
        "[animation2]\nname = \"wave\"\nloop_count = 1\nprimary = true\nsynch_point = 0.5\n", "[animation2]");
    ASSERT_TRUE(second.loadSettings(ini));
    rig.node->animations().push_back(second);
    rig.node->playAnimation(1, 1.0f, 2.0f, 0, true, 0.25f);
    rig.node->playAnimation(1, 1.0f, 3.0f, 0, true, 0.25f);
    EXPECT_EQ(rig.node->queue().size(), 1u);
    EXPECT_EQ(rig.node->animationSpeed(1), 2.0f);
    rig.node->playAnimationIndex(2, 0.5f, 1.5f);
    ASSERT_EQ(rig.node->queue().size(), 1u);
    const AnimNode::Transition& t = rig.node->queue().front();
    EXPECT_EQ(t.animation, 2);
    EXPECT_EQ(t.weight, 0.5f);
    EXPECT_EQ(t.loopCount, 1);
    EXPECT_TRUE(t.primary);
    EXPECT_EQ(t.synchPoint, 0.5f);
    EXPECT_EQ(t.lastProgress, -1.0f);
    EXPECT_EQ(rig.node->animationSpeed(2), 1.5f);
    // SetAnimationWeight works on a copy: the weight stays.
    EXPECT_TRUE(rig.node->setAnimationWeight(2, 0.1f));
    EXPECT_EQ(rig.node->animationWeight(2), 1.0f);
}
