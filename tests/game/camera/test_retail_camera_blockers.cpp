// Unit G15 on the retail data with a renderer (a hidden window): the chase
// camera's blockers, MACameraThird::MakeBlockersTransparent (MA 0x000e41e0)
// over SceneMgr::CollectSegmentNodes (MA 0x0004bbd0: SceneQuery::InitRay MA
// 0x00051f70, a type-2 query for collidables only, then SceneNode::Intersect
// MA 0x0004d890, QueryType2 MA 0x0004d550 and TestQueryVolume MA 0x0004ce40
// on the node's .bv volume), on the Mission02 forest cluster the Mission02
// playback passes, loaded from its model with the level's records for the
// cluster and the player's third-person camera (docs/parity/G15-cameras.md).
//
// Env_Forest_Cluster2.bv gives the cluster four boxes over its footprint that
// reach only 8 to 10 units above its base, while its trees stand 25 tall, and
// "volumecoverschildren", so the query never goes down to the trees. The
// camera's segment is found where it crosses those boxes: from behind the
// cluster through its lower part, or with the camera inside a box. A camera up
// in the canopy, above and beside the boxes, finds nothing in the original as
// in OpenMA, and the trees around it stay opaque. The poses are the render
// camera's and the look-at point of the port's Mission02 playback (audit
// frames 1827, 1877 and 1886).
#include "TestData.h"
#include "core/Geometry.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeMsg.h"
#include "engine/render/EmbeddedPrograms.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "engine/scene/SceneQuery.h"
#include "engine/spatial/BoundingVolume.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/camera/CameraManager.h"
#include "game/camera/MACameraNode.h"
#include "game/camera/MACameraThird.h"
#include "game/entity/MACorporal.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/world/World.h"
#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"
#include "platform/Platform.h"
#include "render/Renderer.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/StreamIO.h"
#include "xgfx/Xbe.h"

#include <SDL3/SDL_hints.h>
#include <gtest/gtest.h>

#include <cmath>
#include <list>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::MaterialRenderState;
using engine::MoeEntity;
using moe::Variant;

namespace {

// The cluster the playback's 'Mech wades past (Mission02, near the record's
// CorporalPos).
constexpr Vec3 kClusterNear{646.7f, 23.7f, 1055.66f};
constexpr const char* kClusterName = "Env_Forest_Cluster2";

// A third-person camera posed as UpdateView (MA 0x000e3110) leaves it: the
// render camera at `eye`, the look-at point `look`.
class PosedThird final : public MACameraThird {
public:
    void pose(const Vec3& eye, const Vec3& look) {
        m_lookAt = look;
        renderNode()->setPosition(eye);
    }
};

std::shared_ptr<const xgfx::XbeImage> gameXbe() {
    const auto* disc = ma::test::gameData();
    const auto* source = ma::test::gameSource();
    if (!disc || !source || source->identityFile.empty())
        return nullptr;
    auto bytes = disc->readAll(source->identityFile);
    if (!bytes)
        return nullptr;
    auto xbe = xgfx::XbeImage::parse(std::move(*bytes));
    return xbe ? std::make_shared<const xgfx::XbeImage>(std::move(*xbe)) : nullptr;
}

std::vector<std::byte> readFile(vfs::FileManager& files, const std::string& path) {
    vfs::StreamIO s;
    if (!s.open(&files, path, vfs::StreamIO::kRead))
        return {};
    std::vector<std::byte> data(s.size());
    EXPECT_EQ(s.read(data), data.size());
    return data;
}

float distance(const Vec3& a, const Vec3& b) {
    const Vec3 d = a - b;
    return std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
}

// The segment MakeBlockersTransparent asks about: from the render camera
// toward the look-at point, (1 - |focus.xz| / (cos(angle) * length)) * length
// long (float arithmetic, close enough for the tests below).
struct Segment {
    Vec3 ray[2];
    float length = 0.0f;
};
Segment segmentOf(const Vec3& eye, const Vec3& look, float focusRun, float angle) {
    Ray ray;
    ray.set(eye, look - eye); // the direction normalised
    const float length = distance(look, eye);
    Segment s;
    s.ray[0] = ray.origin;
    s.ray[1] = ray.dir;
    s.length = (1.0f - focusRun / (std::cos(angle * 0.017453292f) * length)) * length;
    return s;
}

// The level's records, the cluster from its model with its owner and the
// camera, the poses: false when the backend cannot be made.
bool checkBlockers(render::Backend backend, vfs::FileManager& files) {
    render::RendererConfig config;
    config.settings.backend = backend;
    config.settings.windowMode = platform::WindowMode::Windowed;
    config.settings.windowWidth = 320;
    config.settings.windowHeight = 240;
    config.settings.msaa = 1;
    config.settings.renderScale = 1.0f;
    config.settings.vsync = render::VsyncMode::Off;
    config.hiddenWindow = true;
    std::string error;
    std::optional<render::Renderer> rhi = render::createRenderer(config, &error);
    if (!rhi.has_value() || rhi->device->backend() != backend)
        return false;
    engine::mgD3DRenderer* renderer = engine::mgD3DRenderer::instance();
    std::unique_ptr<MoeEntity> cluster;
    std::unique_ptr<PosedThird> camera;
    // The camera, then the World (its scene deletes the nodes), then the
    // renderer, also when an assertion ends the check early.
    struct Cleanup {
        std::unique_ptr<MoeEntity>& cluster;
        std::unique_ptr<PosedThird>& camera;
        engine::mgD3DRenderer* renderer;
        ~Cleanup() {
            camera.reset();
            CameraManager::destroy();
            World::destroy();
            World::setFileManager(nullptr);
            cluster.reset();
            delete renderer;
            engine::RenderStateCache::destroyInstance();
        }
    } cleanup{cluster, camera, renderer};
    [&] {
        ASSERT_TRUE(renderer->init({0, rhi->device.get()}, engine::DisplaySettings{}));
        World::setFileManager(&files);
        World& world = World::get();
        ASSERT_TRUE(world.mountCoreArchives(&files));
        ASSERT_TRUE(world.initRenderLink(renderer));
        ASSERT_TRUE(world.initScene(nullptr));
        engine::SceneMgr* scene = world.sceneMgr();
        ASSERT_NE(scene, nullptr);

        // The records: the cluster and the player's third-person camera.
        const auto wdf = readFile(files, "\\Missions\\Mission02.wdf");
        ASSERT_FALSE(wdf.empty());
        const auto stream = moe::readEntityStream(wdf, &error);
        ASSERT_TRUE(stream) << error;
        std::optional<moe::PropertyBag> clusterRecord;
        std::optional<moe::PropertyBag> cameraRecord;
        for (const moe::EntityRecord& r : stream->entities) {
            const moe::PropertyBag bag = r.makeBag();
            // Up to the first NUL, as the classes read their strings.
            const std::string description =
                bag.get("Description", Variant::makeString("")).asString().c_str();
            if (r.classId == engine::classId("MACorporal") && description == kClusterName &&
                distance(bag.get("CorporalPos", Variant::makeVec3({})).asVec3(), kClusterNear) < 1.0f)
                clusterRecord = bag;
            if (r.classId == engine::classId("MACameraThird") &&
                description == "Camera - Third Person Locked")
                cameraRecord = bag;
        }
        ASSERT_TRUE(clusterRecord.has_value());
        ASSERT_TRUE(cameraRecord.has_value());

        // The cluster: an MACorporal from its record ("Transparent When
        // Blocking Camera", collidable, heading 0) owning its model's tree,
        // loaded, made collidable and placed as MA 0x000e8680
        // MACorporal::LoadModel does through the resource cache (MA 0x000fc7e0
        // ResourceCache::InstantiateNode loads with flags 1).
        cluster = engine::registry().moeFactory(engine::classId("MACorporal"))();
        ASSERT_NE(cluster, nullptr);
        // As the level's load reads a record (MA 0x0006e570, then the class's).
        ASSERT_TRUE(cluster->loadBaseProperties(*clusterRecord, false));
        ASSERT_TRUE(cluster->loadProperties(*clusterRecord));
        auto* corporal = static_cast<MACorporal*>(cluster.get());
        EXPECT_NE(corporal->corporalFlags() & corporal_flag::TransparentBlockingCamera, 0u);
        EXPECT_TRUE(corporal->MoeEntity::isCollidable());
        EXPECT_EQ(clusterRecord->get("CorporalHeading", Variant::makeFloat(0.0f)).asFloat(), 0.0f);
        engine::SceneNode* node = nullptr;
        ASSERT_TRUE(scene->loadNodeFile(corporal->modelPath(), &node, 1)) << corporal->modelPath();
        ASSERT_NE(node, nullptr);
        EXPECT_EQ(node->name(), kClusterName);
        ASSERT_NE(node->volume(), nullptr);
        ASSERT_EQ(node->volume()->kind(), engine::VolumeKind::Compound);
        EXPECT_NE(node->flags() & engine::node_flags::kVolumeCoversChildren, 0u);
        EXPECT_FALSE(node->children().empty()) << "the trees";
        node->setOwner(cluster.get());
        node->setCollidable(corporal->MoeEntity::isCollidable(), 1); // MA 0x0006d830, 0x0004c1c0
        node->setPosition(corporal->position());
        ASSERT_TRUE(scene->addToScene(node, 0, false));

        // The camera from its record: focus (0, 10, -2.5) and angle 13 make
        // the segment (1 - 2.5 / (cos 13 * 40)) * 40 = 37.43 of the 40 to the
        // look-at point.
        camera = std::make_unique<PosedThird>();
        ASSERT_TRUE(camera->loadBaseProperties(*cameraRecord, false));
        ASSERT_TRUE(camera->loadProperties(*cameraRecord));
        ASSERT_EQ(camera->focus(), (Vec3{0.0f, 10.0f, -2.5f}));
        ASSERT_EQ(camera->cameraAngle(), 13.0f);
        camera->createRenderCamera();
        ASSERT_NE(camera->renderNode(), nullptr);
        ASSERT_TRUE(scene->update(0)); // the world matrices, volumes and the database
        const MaterialRenderState opaque = node->renderState();

        // MakeBlockersTransparent at a pose; a blocker found is checked and
        // given back its state.
        const auto blockers = [&](const Vec3& eye, const Vec3& look) {
            camera->pose(eye, look);
            scene->update(0);
            camera->makeBlockersTransparent();
            const std::list<MACameraThird::Blocker> found = camera->blockers();
            if (!found.empty()) {
                // Alpha blending at 0.15 without z writes, two-sided; the old
                // state kept for RestoreBlockers (MA 0x000e3d10).
                const MaterialRenderState& faded = found.front().node->renderState();
                EXPECT_EQ(faded.blend(), 2u);
                EXPECT_EQ(faded.bits & MaterialRenderState::kZWrite, 0u);
                EXPECT_NE(faded.bits & MaterialRenderState::kTwoSided, 0u);
                EXPECT_EQ(faded.alpha, 0.15f);
                EXPECT_NE(faded.mask & MaterialRenderState::kAlphaSet, 0u);
                camera->restoreBlockers();
                EXPECT_EQ(node->renderState().bits, opaque.bits);
                EXPECT_EQ(node->renderState().mask, opaque.mask);
                EXPECT_TRUE(camera->blockers().empty());
            }
            return found;
        };
        // Where CollectSegmentNodes puts the cluster on the segment.
        const auto hitDistance = [&](const Vec3& eye, const Vec3& look) -> std::optional<float> {
            const Segment s = segmentOf(eye, look, 2.5f, 13.0f);
            std::list<std::pair<engine::SceneNode*, float>> hits;
            scene->collectSegmentNodes(s.ray, s.length, hits);
            for (const auto& [hit, t] : hits)
                if (hit == node)
                    return t;
            return std::nullopt;
        };
        // The same segment as a type-3 query (UpdateView's kind: the trees'
        // triangles): the leaf of the cluster's tree it meets, if any.
        const auto treeHit = [&](const Vec3& eye, const Vec3& look) -> engine::SceneNode* {
            const Segment s = segmentOf(eye, look, 2.5f, 13.0f);
            engine::SceneQuery query;
            query.initRay(s.ray, s.length);
            query.type = 3;
            engine::SceneQueryResult result;
            return node->intersect(query, result) ? result.leaf : nullptr;
        };

        // Behind the cluster, looking through its lower part at the 'Mech:
        // the segment enters a box near its far end.
        const Vec3 behindEye{617.30f, 41.64f, 1045.09f};
        const Vec3 behindLook{655.89f, 32.64f, 1050.52f};
        const auto behind = blockers(behindEye, behindLook);
        ASSERT_EQ(behind.size(), 1u);
        EXPECT_EQ(behind.front().node, node);
        const auto behindT = hitDistance(behindEye, behindLook);
        ASSERT_TRUE(behindT.has_value());
        EXPECT_GT(*behindT, 30.0f);
        EXPECT_LT(*behindT, 37.5f);

        // The camera inside the first box (in the lower canopy): found from
        // the start of the segment.
        const Vec3 insideEye{652.38f, 32.54f, 1051.77f};
        const Vec3 insideLook{690.97f, 23.54f, 1057.20f};
        const auto inside = blockers(insideEye, insideLook);
        ASSERT_EQ(inside.size(), 1u);
        EXPECT_EQ(inside.front().node, node);
        const auto insideT = hitDistance(insideEye, insideLook);
        ASSERT_TRUE(insideT.has_value());
        EXPECT_LT(*insideT, 5.0f);

        // Nine game frames on, the camera has left the first box through its
        // +x face and is above the fourth, among the trees' cards (the
        // type-3 query meets a tree within a unit): the segment crosses no
        // box, and nothing is faded.
        const Vec3 canopyEye{660.58f, 33.25f, 1052.92f};
        const Vec3 canopyLook{699.17f, 24.26f, 1058.35f};
        EXPECT_LT(distance(canopyEye, node->worldSphere().center), node->worldSphere().radius);
        engine::SceneNode* tree = treeHit(canopyEye, canopyLook);
        EXPECT_NE(tree, nullptr);
        EXPECT_NE(tree, node);
        EXPECT_TRUE(blockers(canopyEye, canopyLook).empty());
        EXPECT_FALSE(hitDistance(canopyEye, canopyLook).has_value());

        // A cluster whose record says IsCollidable 0 (Mission02's
        // Env_Forest_Cluster3 to 7, Mission01's Env_Tree_Cluster3 and
        // Env_Forest_Cluster5) is never a blocker: the segment query is for
        // collidables only (InitRay's +0x30).
        node->setCollidable(false, 1);
        EXPECT_TRUE(blockers(insideEye, insideLook).empty());
        EXPECT_TRUE(blockers(behindEye, behindLook).empty());
    }();
    return true;
}

class RetailCameraBlockers : public ::testing::Test {
protected:
    void SetUp() override {
        game::registerAll();
        World::destroy();
        engine::MoeMsgQueue::constructGlobal();
        PlayerList::clear();
        GameOptions::destroy();
        CameraManager::destroy();
        engine::gameTimer().reset(0.0);
    }
    void TearDown() override {
        CameraManager::destroy();
        World::destroy();
        World::setFileManager(nullptr);
        PlayerList::clear();
        GameOptions::destroy();
        engine::MoeMsgQueue::get().clear();
    }
};

} // namespace

TEST_F(RetailCameraBlockers, Mission02ForestClusterIsFoundOnlyThroughItsVolume) {
    MA_REQUIRE_GAME_DATA();
    vfs::GameSource source = *ma::test::gameSource();
    std::vector<std::string> packages = vfs::bootPackagePaths();
    packages.emplace_back("D:\\Mission02.mgf");
    std::string error;
    auto files = vfs::mountPackages(source, packages, false, &error);
    ASSERT_TRUE(files) << error;
    auto xbe = gameXbe();
    ASSERT_NE(xbe, nullptr) << "the game source's executable does not read";
    engine::setGameExecutable(xbe);
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "offscreen", SDL_HINT_OVERRIDE);
    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
    platform::InitOptions init;
    init.gamepad = false;
    if (!platform::init(init, &error)) {
        engine::setGameExecutable(nullptr);
        GTEST_SKIP() << "no platform: " << error;
    }
    bool ran = false;
    for (const render::Backend backend : {render::Backend::Vulkan, render::Backend::OpenGL}) {
        if (checkBlockers(backend, *files)) {
            ran = true;
            break; // one backend is enough
        }
    }
    engine::setGameExecutable(nullptr);
    platform::shutdown();
    if (!ran)
        GTEST_SKIP() << "neither backend is available";
}
