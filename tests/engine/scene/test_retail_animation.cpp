// Unit E10 on the retail data: the Cougar's skeleton and every one of its 30
// animations (Mission01.mgf, Models\Mechs\Medium\Cougar\cougar.NODE) loaded
// through the animation manager's resources, the animation settings read
// from the .node file's [animationN] sections, each animation played on an
// animation node (MA 0x00053990 PlayAnimationIdx ... MA 0x000524e0
// ApplyPoseToBones) and the bone nodes compared, at three points of the
// animation's first loop, with the model module's own sample of a model
// instance played the way AnimControl::Play (MA 0x00058990) plays it.
// Skips without OPENMA_GAME_DATA.
#include "TestData.h"
#include "engine/core/GameTimer.h"
#include "engine/scene/AnimControl.h"
#include "engine/scene/AnimNode.h"
#include "engine/scene/AnimationMgr.h"
#include "fmt/IniFile.h"
#include "model/Control.h"
#include "model/ModelInstance.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/StreamIO.h"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

constexpr std::string_view kFolder = "\\Models\\Mechs\\Medium\\Cougar";
constexpr std::string_view kNodeFile = "cougar.NODE";

fmt::IniFile readIni(vfs::FileManager& files, std::string_view path) {
    fmt::IniFile ini;
    vfs::StreamIO stream;
    EXPECT_TRUE(stream.open(&files, path, 0x09));
    std::vector<std::byte> bytes(stream.size());
    if (!bytes.empty())
        stream.read(bytes);
    ini.parse(bytes);
    return ini;
}

// An animation node of the skeleton with every animation of the file, and a
// bone node for every bone (children of one container, the node's first
// child, which BindBones walks).
struct CougarRig {
    AnimNode* node = nullptr;
    std::vector<SceneNode*> boneNodes;

    CougarRig(AnimationMgr& manager, GrannyModelResource* skeleton,
              const std::vector<GrannyAnimationResource*>& animations, fmt::IniFile& ini) {
        node = new AnimNode(&manager);
        EXPECT_TRUE(node->setSkeleton(skeleton));
        for (std::size_t i = 0; i < animations.size(); ++i) {
            AnimControl control(static_cast<std::int32_t>(i + 1));
            EXPECT_TRUE(ini.findSection("[animation" + std::to_string(i + 1) + "]"));
            EXPECT_TRUE(control.loadSettings(ini)); // MA 0x00058d30
            control.setAnimation(animations[i]);
            node->animations().push_back(control);
        }
        auto* container = new SceneNode();
        container->setName("bones");
        for (const model::Bone& bone : skeleton->model()->skeleton->bones) {
            auto* b = new SceneNode();
            b->setName(bone.name);
            container->addChild(b);
            boneNodes.push_back(b);
        }
        node->addChild(container);
        EXPECT_TRUE(node->bindBones());
    }
    ~CougarRig() { node->destroyTree(); }
};

} // namespace

TEST(RetailAnimation, CougarAnimationsPoseTheBonesAsTheModelSamplesThem) {
    MA_REQUIRE_GAME_DATA();
    vfs::GameSource source = *test::gameSource();
    std::string error;
    std::vector<std::string> packages = vfs::bootPackagePaths();
    packages.push_back("D:\\Mission01.mgf");
    const auto files = vfs::mountPackages(source, packages, false, &error);
    ASSERT_TRUE(files) << error;
    files->currentDirectory().push(kFolder); // as SceneNodeFactory::LoadNodeFile does

    fmt::IniFile ini = readIni(*files, kNodeFile);
    ASSERT_TRUE(ini.findSection("[node]"));
    std::string skeletonFile;
    ASSERT_NE(ini.scan("skeleton", " \"%[^\"]", &skeletonFile), 0);
    std::int32_t count = 0;
    ASSERT_NE(ini.scan("num_animations", " %i", &count), 0);
    EXPECT_EQ(count, 30);

    AnimationMgr manager;
    manager.setFileManager(files.get());
    ASSERT_TRUE(manager.initGranny());
    auto* skeleton =
        static_cast<GrannyModelResource*>(manager.createResource(skeletonFile.c_str(), AnimationMgr::kModel));
    skeleton->addRef();
    ASSERT_TRUE(skeleton->loadResource(skeletonFile.c_str())) << skeletonFile;
    const model::Model& model = *skeleton->model();
    ASSERT_NE(model.skeleton, nullptr);
    const int boneCount = static_cast<int>(model.skeleton->bones.size());
    EXPECT_GT(boneCount, 10);

    std::vector<GrannyAnimationResource*> animations;
    for (std::int32_t i = 1; i <= count; ++i) {
        ASSERT_TRUE(ini.findSection("[animation" + std::to_string(i) + "]"));
        std::string file;
        ASSERT_NE(ini.scan("animation", " \"%[^\"]", &file), 0);
        auto* animation = static_cast<GrannyAnimationResource*>(
            manager.createResource(file.c_str(), AnimationMgr::kAnimation));
        animation->addRef();
        ASSERT_TRUE(animation->loadResource(file.c_str())) << file;
        animations.push_back(animation);
    }

    int played = 0;
    int compared = 0;
    for (std::int32_t handle = 1; handle <= count; ++handle) {
        SCOPED_TRACE(handle);
        CougarRig rig(manager, skeleton, animations, ini);
        const AnimControl& control = rig.node->animations()[static_cast<std::size_t>(handle - 1)];
        const model::Animation& animation = *animations[static_cast<std::size_t>(handle - 1)]->animation();
        const double start = 100.0 * handle;
        gameTimer().reset(start);
        rig.node->playAnimationIndex(handle, 1.0f, 1.0f);
        rig.node->updateTransforms(true);

        // The reference: AnimControl::Play's calls on a model instance of its
        // own (MA 0x00071b70, 0x00071aa0, 0x00071b30, 0x00071ae0, 0x00071ac0).
        model::ModelInstance instance(model);
        auto reference = model::playControlledAnimation(static_cast<float>(start), animation, instance);
        ASSERT_EQ(reference != nullptr, !rig.node->activeAnimations().empty());
        if (!reference)
            continue;
        ++played;
        reference->setWeight(1.0f);
        if (0.0f < control.blendIn())
            reference->easeIn(control.blendIn(), false);
        reference->setSpeed(control.reversed() ? -1.0f : 1.0f);
        reference->setLoopCount(control.loopCount() == -1 ? 0 : control.loopCount());

        for (const double fraction : {0.1, 0.4, 0.8}) {
            const double now = start + fraction * animation.duration;
            gameTimer().reset(now);
            rig.node->updateTransforms(true);
            instance.setClock(static_cast<float>(now));
            model::LocalPose pose(boneCount);
            instance.sampleAnimations(0, boneCount, pose);
            for (int bone = 0; bone < boneCount; ++bone) {
                const SceneNode* boneNode = rig.node->bones()[static_cast<std::size_t>(bone)];
                if (boneNode == nullptr)
                    continue; // a name an earlier bone took
                model::Vec3 position{};
                std::array<float, 16> rotation{};
                ASSERT_TRUE(model::getBoneTransformMatrix(bone, pose, position, rotation));
                ASSERT_EQ(boneNode->position(), (Vec3{position[0], position[1], position[2]}))
                    << model.skeleton->bones[static_cast<std::size_t>(bone)].name << " at " << fraction;
                Transform t = boneNode->rotation();
                const Mat44& m = t.matrix();
                for (int r = 0; r < 4; ++r)
                    for (int c = 0; c < 4; ++c)
                        ASSERT_EQ(m.m[r][c], rotation[static_cast<std::size_t>(r * 4 + c)])
                            << model.skeleton->bones[static_cast<std::size_t>(bone)].name << " at "
                            << fraction;
                ++compared;
            }
        }
    }
    gameTimer().reset(0.0);
    EXPECT_GT(played, 0);
    RecordProperty("played", played);
    RecordProperty("compared", compared);
    for (GrannyAnimationResource* animation : animations)
        animation->release();
    skeleton->release();
    files->currentDirectory().pop();
}
