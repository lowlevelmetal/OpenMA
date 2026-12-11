// Unit G19 on the retail data (docs/parity/G19-sky-lights.md): the sky,
// cloud, precipitation and light entities of the campaign's levels load their
// records (MA 0x0011bf50, 0x0012f1c0, 0x0011cf50, 0x00133cc0 and the
// constructors for missing keys); Mission01's sky is made, follows the camera
// and draws on a real renderer (MA 0x0011b030, 0x0018e790, 0x0018e560);
// Mission03's storm clouds drift for 600 game frames (MA 0x0011cb20). The
// references are computed here from the same files' records. Skips without
// game data; the drawing skips without a usable graphics backend.
#include "SkyTestSupport.h"
#include "core/Scalar.h"
#include "engine/moe/MoeSystem.h"
#include "engine/render/EmbeddedPrograms.h"
#include "engine/scene/RootNode.h"
#include "engine/scene/SceneMgr.h"
#include "game/entity/MACorporal.h"
#include "game/world/sky/MACloud.h"
#include "game/world/sky/MAPrecipitation.h"
#include "game/world/sky/MASky.h"
#include "game/world/sky/MASky2.h"
#include "game/world/sky/PlacedLights.h"
#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"
#include "platform/Platform.h"
#include "render/Renderer.h"
#include "vfs/GameSource.h"
#include "vfs/StreamIO.h"
#include "xgfx/Xbe.h"

#include <SDL3/SDL_hints.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::MoeEntity;
using moe::Variant;

namespace {

std::unique_ptr<vfs::FileManager> mountWith(const char* levelArchive) {
    vfs::GameSource source = *ma::test::gameSource();
    std::vector<std::string> packages = vfs::bootPackagePaths();
    if (levelArchive != nullptr)
        packages.emplace_back(levelArchive);
    std::string error;
    auto files = vfs::mountPackages(source, packages, false, &error);
    EXPECT_TRUE(files) << error;
    return files;
}

moe::EntityStream readStream(vfs::FileManager& files, const char* path) {
    vfs::StreamIO s;
    EXPECT_TRUE(s.open(&files, path, vfs::StreamIO::kRead)) << path;
    std::vector<std::byte> data(s.size());
    EXPECT_EQ(s.read(data), data.size());
    std::string error;
    auto stream = moe::readEntityStream(data, &error);
    EXPECT_TRUE(stream) << path << ": " << error;
    return stream ? std::move(*stream) : moe::EntityStream{};
}

// A level loaded as the game loads it (MoeSystem::LoadRoot), the global
// library as its templates, with its records.
struct Level {
    engine::MoeSystem global;
    engine::MoeSystem level;
    moe::EntityStream stream;
    std::vector<MoeEntity*> entities; // the library's list: the records in order

    bool load(vfs::FileManager& files, const char* path) {
        if (!global.createLibrary() || !level.createLibrary())
            return false;
        global.setFileManager(&files);
        if (!global.loadRoot("\\Templates\\GlobalEntities.wdf"))
            return false;
        level.setFileManager(&files);
        level.library()->setTemplateLibrary(global.library());
        if (!level.loadRoot(path))
            return false;
        stream = readStream(files, path);
        for (MoeEntity* e = level.library()->head(); e; e = e->next())
            entities.push_back(e);
        return entities.size() == stream.entities.size();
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

} // namespace

// Every sky, cloud, precipitation and light entity of four campaign levels
// and of the global templates: the fields are the record's values, or the
// constructor's where the record has no key. Every shipped sky has motion and
// wind speeds 0; every cloud has its CloudLayerMaxY (world.md 5 said none
// had).
TEST(G19Retail, CampaignEntitiesLoadTheirRecords) {
    MA_REQUIRE_GAME_DATA();
    game::registerAll();
    const auto files = mountWith(nullptr);
    ASSERT_TRUE(files);
    int skies = 0;
    int skies2 = 0;
    int clouds = 0;
    int rains = 0;
    int suns = 0;
    int cloudsWithMax = 0;
    for (const char* path :
         {"\\Missions\\Mission01.wdf", "\\Missions\\Mission02.wdf", "\\Missions\\Mission03.wdf",
          "\\Missions\\Mission09.wdf", "\\Templates\\GlobalEntities.wdf"}) {
        SCOPED_TRACE(path);
        Level level;
        ASSERT_TRUE(level.load(*files, path));
        for (std::size_t i = 0; i < level.entities.size(); ++i) {
            MoeEntity* e = level.entities[i];
            const moe::PropertyBag bag = level.stream.entities[i].makeBag();
            SCOPED_TRACE(i);
            if (e->isExactly(classId("MASky2"))) {
                ++skies2;
                const auto& s = static_cast<const MASky2&>(*e);
                const MASky2 d;
                EXPECT_EQ(s.skyScale(),
                          bag.get("SkyTerrainSkyScale", Variant::makeVec3(d.skyScale())).asVec3());
                EXPECT_EQ(s.offset(), bag.get("SkyTerrainSkyOffset", Variant::makeVec3(d.offset())).asVec3());
                EXPECT_EQ(s.fogColour()[2], bag.get("SkyFogColorRed", Variant::makeUInt8(0x50)).asUInt8());
                EXPECT_EQ(s.fogColour()[1], bag.get("SkyFogColorGreen", Variant::makeUInt8(0x50)).asUInt8());
                EXPECT_EQ(s.fogColour()[0], bag.get("SkyFogColorBlue", Variant::makeUInt8(0x50)).asUInt8());
                EXPECT_EQ(s.fogOn(), bag.get("SkyFogOn", Variant::makeInt32(0)).asInt32() != 0);
                EXPECT_EQ(s.fogStart(), bag.get("SkyFogStart", Variant::makeFloat(200.0f)).asFloat());
                EXPECT_EQ(s.fogEnd(), bag.get("SkyFogEnd", Variant::makeFloat(500.0f)).asFloat());
                EXPECT_EQ(s.motionSpeed(), bag.get("SkyMotionSpeed", Variant::makeFloat(1.0f)).asFloat());
                EXPECT_EQ(s.windSpeed(), bag.get("SkyWindSpeed", Variant::makeFloat(0.0f)).asFloat());
                EXPECT_EQ(s.motionSpeed(), 0.0f) << "no shipped sky rolls";
                EXPECT_EQ(s.windSpeed(), 0.0f) << "nor spins";
            } else if (e->isExactly(classId("MASky"))) {
                ++skies;
                const auto& s = static_cast<const MASky&>(*e);
                EXPECT_EQ(s.modelPath(), bag.get("TerrainSky", Variant::makeString("")).asString().c_str());
                EXPECT_EQ(s.skyScale(),
                          bag.get("TerrainSkyScale", Variant::makeVec3(Vec3{1, 1, 1})).asVec3());
                EXPECT_EQ(s.fogStart(), bag.get("FogStart", Variant::makeFloat(200.0f)).asFloat());
                EXPECT_EQ(s.motionSpeed(), 0.0f);
                EXPECT_EQ(s.windSpeed(), 0.0f);
            } else if (e->isExactly(classId("MACloud"))) {
                ++clouds;
                const auto& c = static_cast<const MACloud&>(*e);
                EXPECT_EQ(c.layerMinY(), bag.get("CloudLayerMinY", Variant::makeFloat(45.0f)).asFloat());
                EXPECT_EQ(c.layerMaxY(), bag.get("CloudLayerMaxY", Variant::makeFloat(50.0f)).asFloat());
                if (bag.find(moe::PropertyBag::hashKey("CloudLayerMaxY")) != nullptr)
                    ++cloudsWithMax;
                EXPECT_TRUE(c.indestructible());
            } else if (e->isExactly(classId("MAPrecipitation"))) {
                ++rains;
            } else if (e->isExactly(classId("MADirectionalLight"))) {
                ++suns;
                auto& l = static_cast<MADirectionalLight&>(*e);
                Vec3 dir;
                Vec3 up;
                l.direction().getDirectionUp(&dir, &up);
                EXPECT_EQ(dir, bag.get("LightDirection", Variant::makeVec3(Vec3{1, -1, 1})).asVec3());
            }
        }
    }
    std::printf("  skies: %d MASky2, %d MASky; %d clouds (%d with CloudLayerMaxY), %d precipitation, %d "
                "directional lights\n",
                skies2, skies, clouds, cloudsWithMax, rains, suns);
    EXPECT_GE(skies2, 3);
    EXPECT_GE(skies, 1) << "Mission02's TerrainSky";
    EXPECT_GE(clouds, 2) << "Mission03's storm clouds";
    EXPECT_EQ(rains, 5) << "the weather templates of GlobalEntities";
    EXPECT_GE(suns, 1);
}

// Mission03's storm clouds for 600 game frames (20 s): player 0's vehicle
// waits where the cloud starts; the cloud drifts with the level's wind (the
// MAEnvironment record's WindDirection and WindSpeed, handed over as
// MAEnvironment::GetWind would, unit G18 pending), one frame time
// (1001/30000 s as a float) at a time, until it is 500 away; then it jumps
// 950 upwind; beyond 700 it stays.
TEST(G19Retail, Mission03CloudsDriftFor600Frames) {
    MA_REQUIRE_GAME_DATA();
    game::registerAll();
    PlayerList::clear();
    const auto files = mountWith(nullptr);
    ASSERT_TRUE(files);
    Level level;
    ASSERT_TRUE(level.load(*files, "\\Missions\\Mission03.wdf"));
    Vec3 windDirection;
    float windSpeed = -1.0f;
    std::vector<MACloud*> clouds;
    for (std::size_t i = 0; i < level.entities.size(); ++i) {
        MoeEntity* e = level.entities[i];
        if (e->isExactly(classId("MACloud")))
            clouds.push_back(static_cast<MACloud*>(e));
        if (level.stream.entities[i].classId == classId("MAEnvironment")) {
            const moe::PropertyBag bag = level.stream.entities[i].makeBag();
            windDirection = bag.get("WindDirection", Variant::makeVec3(Vec3{})).asVec3();
            windSpeed = bag.get("WindSpeed", Variant::makeFloat(-1.0f)).asFloat();
        }
    }
    ASSERT_EQ(clouds.size(), 2u);
    ASSERT_GE(windSpeed, 0.0f) << "the level's MAEnvironment has its wind";
    std::printf("  Mission03 wind (%g, %g, %g) at %g\n", windDirection.x, windDirection.y, windDirection.z,
                windSpeed);

    engine::MoeEntityLibrary& lib = *level.level.library();
    auto* player = static_cast<MAPlayer*>(lib.createEntity(classId("MAPlayer")));
    player->setUid(lib.allocateUid());
    lib.registerUid(*player);
    auto* vehicle = static_cast<MACorporal*>(lib.createEntity(classId("MACorporal")));
    vehicle->setUid(lib.allocateUid());
    lib.registerUid(*vehicle);
    vehicle->attachTo(player, true);
    PlayerList::add(player);

    engine::gameTimer().reset(0.0);
    double now = 100.0;
    for (MACloud* cloud : clouds) {
        cloud->setWind(windDirection, windSpeed);
        Vec3 expected = cloud->position();
        vehicle->setPosition(expected);
        int drifted = 0;
        int jumped = 0;
        int frozen = 0;
        for (int frame = 0; frame < 600; ++frame) {
            now += 1001.0 / 30000.0;
            engine::gameTimer().step(1001.0 / 30000.0, now);
            const Vec3 target = vehicle->position();
            const Vec3 offset{static_cast<float>(static_cast<X87>(target.x) - expected.x),
                              static_cast<float>(static_cast<X87>(target.y) - expected.y),
                              static_cast<float>(static_cast<X87>(target.z) - expected.z)};
            const X87 distance = math::sqrtClamped(static_cast<float>(
                (static_cast<X87>(offset.z) * offset.z + static_cast<X87>(offset.y) * offset.y) +
                static_cast<X87>(offset.x) * offset.x));
            if (!(distance < 700.0)) {
                ++frozen;
            } else if (!(distance < 500.0)) {
                ++jumped;
                expected.x = static_cast<float>(static_cast<X87>(expected.x) -
                                                static_cast<X87>(windDirection.x) * 950.0f);
                expected.z = static_cast<float>(static_cast<X87>(expected.z) -
                                                static_cast<X87>(windDirection.z) * 950.0f);
            } else {
                ++drifted;
                const auto dt = static_cast<float>(engine::gameTimer().frameDt());
                const X87 x = static_cast<X87>(windSpeed) * windDirection.x * dt;
                const X87 y =
                    static_cast<X87>(static_cast<float>(static_cast<X87>(windSpeed) * windDirection.y)) * dt;
                const auto z = static_cast<float>(
                    static_cast<X87>(static_cast<float>(static_cast<X87>(windSpeed) * windDirection.z)) * dt);
                expected = {static_cast<float>(x + expected.x), static_cast<float>(y + expected.y),
                            static_cast<float>(static_cast<X87>(z) + expected.z)};
            }
            cloud->update(engine::gameTimer().frameDtMs());
            ASSERT_EQ(cloud->position(), expected) << "frame " << frame;
        }
        std::printf("  %s: %d frames drifting, %d jumps, %d frozen; now at (%g, %g, %g)\n",
                    cloud->modelPath().c_str(), drifted, jumped, frozen, expected.x, expected.y, expected.z);
        EXPECT_EQ(drifted + jumped + frozen, 600);
        if (windSpeed > 0.0f) {
            EXPECT_GT(drifted, 0);
        }
    }
    PlayerList::clear();
}

// Mission01's sky on a real renderer (headless window): the level's MASky2
// activated in a scene made the World's way makes its SkyNode with the
// record's model and settings as a static root child drawn outside the render
// queue; UpdateTransform puts the model at the camera plus the offset with
// the record's scale; RenderWithSkyFog draws it over the cleared frame and
// leaves the renderer's fog as it was.
TEST(G19Retail, Mission01SkyRenders) {
    MA_REQUIRE_GAME_DATA();
    game::registerAll();
    auto xbe = gameXbe();
    ASSERT_NE(xbe, nullptr) << "the game source's executable does not read";
    engine::setGameExecutable(xbe);
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "offscreen", SDL_HINT_OVERRIDE);
    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
    std::string error;
    platform::InitOptions init;
    init.gamepad = false;
    if (!platform::init(init, &error)) {
        engine::setGameExecutable(nullptr);
        GTEST_SKIP() << "no platform: " << error;
    }
    const auto files = mountWith("D:\\Mission01.mgf");
    ASSERT_TRUE(files);
    World::destroy();
    game_state::reset();
    engine::RenderStateCache::destroyInstance();

    int drawn = 0;
    for (const render::Backend backend : {render::Backend::Vulkan, render::Backend::OpenGL}) {
        render::RendererConfig config;
        config.settings.backend = backend;
        config.settings.windowMode = platform::WindowMode::Windowed;
        config.settings.windowWidth = 320;
        config.settings.windowHeight = 240;
        config.settings.msaa = 1;
        config.settings.renderScale = 1.0f;
        config.settings.vsync = render::VsyncMode::Off;
        config.hiddenWindow = true;
        auto rhi = render::createRenderer(config, &error);
        if (!rhi || rhi->device->backend() != backend)
            continue;
        SCOPED_TRACE(backend == render::Backend::Vulkan ? "Vulkan" : "OpenGL");
        render::Device& dev = *rhi->device;
        engine::mgD3DRenderer* renderer = engine::mgD3DRenderer::instance();
        ASSERT_TRUE(renderer->init({0, &dev}, engine::DisplaySettings{}));
        World::setFileManager(files.get());
        ASSERT_TRUE(World::get().mountCoreArchives(files.get())); // the World's file manager
        ASSERT_TRUE(World::get().initRenderLink(renderer));
        ASSERT_TRUE(World::get().initScene(nullptr));
        engine::mgD3DCamera* camera = nullptr;
        ASSERT_TRUE(renderer->createCamera(&camera));
        camera->setProjection(1.0f, 5000.0f, 64.0f, false);
        renderer->setActiveCamera(camera);
        camera->setPosition(Vec3{-246.0f, 10.0f, -37.0f});

        {
            Level level;
            ASSERT_TRUE(level.load(*files, "\\Missions\\Mission01.wdf"));
            MASky2* sky = nullptr;
            moe::PropertyBag record;
            for (std::size_t i = 0; i < level.entities.size(); ++i) {
                if (level.entities[i]->isExactly(classId("MASky2"))) {
                    sky = static_cast<MASky2*>(level.entities[i]);
                    record = level.stream.entities[i].makeBag();
                }
            }
            ASSERT_NE(sky, nullptr);
            ASSERT_TRUE(sky->activate());
            SkyNode* node = sky->skyNode();
            ASSERT_NE(node, nullptr);
            ASSERT_NE(node->model(), nullptr) << sky->modelPath();
            EXPECT_EQ(sky->sceneNode(), node);
            const auto& children = World::get().sceneMgr()->root()->children();
            EXPECT_NE(std::find(children.begin(), children.end(), node), children.end());
            EXPECT_NE(node->flags() & engine::node_flags::kBypassQueue, 0u);
            EXPECT_EQ(node->flags() & engine::node_flags::kDynamic, 0u);
            EXPECT_EQ(node->owner(), static_cast<MoeEntity*>(sky));
            EXPECT_EQ(node->skyScale(), record.get("SkyTerrainSkyScale", Variant()).asVec3());
            EXPECT_EQ(node->offset(), record.get("SkyTerrainSkyOffset", Variant()).asVec3());
            EXPECT_EQ(node->fogOn(), record.get("SkyFogOn", Variant()).asInt32() != 0);
            EXPECT_EQ(node->fogColour()[2], record.get("SkyFogColorRed", Variant()).asUInt8());
            EXPECT_EQ(node->fogStart(), record.get("SkyFogStart", Variant()).asFloat());
            EXPECT_EQ(node->motionSpeed(), 0.0f);
            EXPECT_EQ(node->model()->renderState().bits & 3u, 1u) << "unlit";

            sky->updateSkyTransform(); // MACamera::OnViewBegin's call
            const Vec3 offset = node->offset();
            EXPECT_EQ(node->model()->position(),
                      (Vec3{-246.0f + offset.x, 10.0f + offset.y, -37.0f + offset.z}));
            EXPECT_EQ(SkyNode::skyRotation(), Mat44::identity()) << "a retail sky never rotates";
            const Vec3 base = node->baseScale();
            const Vec3 scale = node->skyScale();
            const Mat44& world = node->model()->world();
            EXPECT_FLOAT_EQ(world.m[0][0], static_cast<float>(static_cast<X87>(scale.x) * base.x));
            EXPECT_FLOAT_EQ(world.m[1][1], static_cast<float>(static_cast<X87>(scale.y) * base.y));

            std::uint8_t fogBefore[4] = {0x01, 0x02, 0x03, 0x04};
            renderer->setFog(fogBefore, 7.0f, 8.0f);
            renderer->setFogEnable(true);
            render::Image image;
            bool drew = false;
            for (int attempt = 0; attempt < 10 && !drew; ++attempt) {
                if (!dev.beginFrame())
                    continue;
                renderer->clear(0x1 | 0x2 | 0x4 | 0x10, 0xff204060u, 1.0f, 0);
                renderer->beginScene();
                EXPECT_TRUE(node->render());
                renderer->endScene();
                renderer->present();
                dev.beginOverlay({0, 0, 0, 1});
                dev.endOverlay();
                dev.requestCapture();
                dev.endFrame();
                EXPECT_TRUE(dev.readCapture(image));
                dev.waitIdle();
                drew = true;
            }
            ASSERT_TRUE(drew);
            EXPECT_TRUE(renderer->isFogEnabled());
            std::uint8_t fogAfter[4] = {};
            float start = 0.0f;
            float end = 0.0f;
            renderer->getFog(fogAfter, &start, &end);
            EXPECT_EQ(fogAfter[0], 0x01);
            EXPECT_EQ(start, 7.0f);
            EXPECT_EQ(end, 8.0f);
            std::size_t sky_pixels = 0;
            const std::size_t total = static_cast<std::size_t>(image.width) * image.height;
            for (std::size_t p = 0; p < total; ++p) {
                const std::uint8_t* px = &image.pixels[p * 4];
                if (std::abs(px[0] - 0x20) > 2 || std::abs(px[1] - 0x40) > 2 || std::abs(px[2] - 0x60) > 2)
                    ++sky_pixels;
            }
            std::printf("  %s: %zu of %zu pixels drawn by the sky\n", sky->modelPath().c_str(), sky_pixels,
                        total);
            EXPECT_GT(sky_pixels, total / 4) << "the sky dome covers the view";
            ++drawn;
            sky->onRemove();
        }
        World::destroy();
        World::setFileManager(nullptr);
        delete renderer;
        engine::RenderStateCache::destroyInstance();
        rhi.reset();
        SkyNode::skyRotation() = Mat44::identity();
        break; // one backend is enough
    }
    engine::setGameExecutable(nullptr);
    platform::shutdown();
    if (drawn == 0)
        GTEST_SKIP() << "neither backend is available";
}
