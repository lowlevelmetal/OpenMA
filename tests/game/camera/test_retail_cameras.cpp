// Unit G15 on the retail data (docs/parity/G15-cameras.md): Mission01's
// cameras. The property keys the camera classes read are the ones the
// retail records hold; the level's cameras load as their classes with their
// records' values, activate with a render camera each and register with the
// camera manager; the player's default camera takes slot 1; and 300 fixed
// game frames run with every camera's view finite. The reference is the
// stream itself (moe::readEntityStream), not values copied from the data.
#include "../world/WorldTestSupport.h"
#include "TestData.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "game/camera/CameraManager.h"
#include "game/camera/MACamera.h"
#include "game/camera/MACameraFirst.h"
#include "game/camera/MACameraNode.h"
#include "game/camera/MACameraPan.h"
#include "game/camera/MACameraSpiral.h"
#include "game/camera/MACameraThird.h"
#include "game/player/MAPlayer.h"
#include "game/world/MAGame.h"
#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/StreamIO.h"

#include <cmath>
#include <functional>
#include <map>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;
using namespace ma::game::test;
using engine::MoeEntity;

namespace {

std::unique_ptr<vfs::FileManager> bootFiles() {
    vfs::GameSource source = *ma::test::gameSource();
    std::string error;
    auto files = vfs::mountPackages(source, vfs::bootPackagePaths(), false, &error);
    EXPECT_TRUE(files) << error;
    return files;
}

std::vector<std::byte> readFile(vfs::FileManager& files, const char* path) {
    vfs::StreamIO s;
    EXPECT_TRUE(s.open(&files, path, vfs::StreamIO::kRead)) << path;
    std::vector<std::byte> data(s.size());
    EXPECT_EQ(s.read(data), data.size());
    return data;
}

bool finite(const Vec3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

class RetailCameras : public WorldTest {
protected:
    void SetUp() override {
        WorldTest::SetUp();
        CameraManager::destroy();
        PlayerList::clear();
    }
    void TearDown() override {
        CameraManager::destroy();
        PlayerList::clear();
        World::setFileManager(nullptr);
        WorldTest::TearDown();
    }
};

// The keys each camera class's LoadProperties reads (MA 0x00141780 MACamera,
// 0x000e4b40 Third, 0x000e2060 First, 0x000e1220 Spiral, 0x0013e6f0 Pan).
const std::vector<std::string> kCameraKeys{
    "DefaultActive",    "CameraNearPlane",       "CameraFarPlane",  "CameraFOV",
    "CameraPosition",   "MaxRotationRate",       "MinRotationRate", "RotationRateMultiplier",
    "RotationDeadband", "RotationDeadbandInner", "Duration",        "LetterBoxed",
    "FadeInTimer",      "FadeOutTimer",          "SlowMoScale",     "TransitionFilterColor"};
const std::map<std::string, std::vector<std::string>> kClassKeys{
    {"MACameraThird",
     {"CameraHeight", "CameraHeading", "CameraAngle", "CameraFocus", "CameraNewMaxPitchRate",
      "CameraMaxPitch", "CameraMinPitch", "TerrainPushSpeed"}},
    {"MACameraFirst", {"CameraHeading", "CameraAngle", "CameraOffset"}},
    {"MACameraSpiral",
     {"CameraHeight", "CameraHeading", "CameraFocus", "CameraRadius", "CameraRadiusSpeed",
      "CameraAngularSpeed", "CameraHeightSpeed"}},
    {"MACameraPan", {"CameraHeading", "CameraPitch", "CameraSpeed", "LockTarget", "CameraFocus", "DoSpline"}},
};

} // namespace

TEST_F(RetailCameras, Mission01Cameras) {
    MA_REQUIRE_GAME_DATA();
    auto files = bootFiles();
    ASSERT_TRUE(files);
    World::setFileManager(files.get());
    World& world = World::get();
    ASSERT_TRUE(world.mountCoreArchives(files.get()));
    ASSERT_TRUE(world.loadGlobalLibraries());

    // The records: every key the classes read is there.
    const auto data = readFile(*files, "\\Missions\\Mission01.wdf");
    std::string error;
    const auto stream = moe::readEntityStream(data, &error);
    ASSERT_TRUE(stream) << error;
    std::map<std::string, int> records;
    for (const moe::EntityRecord& r : stream->entities) {
        for (const auto& [name, keys] : kClassKeys) {
            if (r.classId != engine::classId(name))
                continue;
            ++records[name];
            const moe::PropertyBag bag = r.makeBag();
            for (const std::string& key : kCameraKeys)
                EXPECT_NE(bag.find(moe::PropertyBag::hashKey(key)), nullptr) << name << " " << key;
            for (const std::string& key : keys)
                EXPECT_NE(bag.find(moe::PropertyBag::hashKey(key)), nullptr) << name << " " << key;
            // Loaded into a camera of the class, the values are the record's.
            const engine::MoeFactory factory = engine::registry().moeFactory(engine::classId(name));
            ASSERT_NE(factory, nullptr) << name;
            const std::unique_ptr<MoeEntity> camera = factory();
            ASSERT_NE(camera, nullptr) << name;
            ASSERT_TRUE(camera->loadProperties(bag));
            auto* c = static_cast<MACamera*>(camera.get());
            EXPECT_EQ(c->farPlane(), bag.get("CameraFarPlane", moe::Variant()).asFloat()) << name;
            EXPECT_EQ(c->duration(), bag.get("Duration", moe::Variant()).asFloat()) << name;
            if (name == "MACameraThird") {
                const auto* third = static_cast<MACameraThird*>(c);
                EXPECT_EQ(third->cameraAngle(), bag.get("CameraAngle", moe::Variant()).asFloat());
                EXPECT_EQ(third->focus(), bag.get("CameraFocus", moe::Variant()).asVec3());
            } else if (name == "MACameraPan") {
                const auto* pan = static_cast<MACameraPan*>(c);
                EXPECT_EQ(pan->speed(), bag.get("CameraSpeed", moe::Variant()).asFloat());
                EXPECT_EQ(pan->useSpline(), bag.get("DoSpline", moe::Variant()).asInt32() != 0);
            }
        }
    }
    EXPECT_GT(records["MACameraThird"], 0);
    EXPECT_GT(records["MACameraPan"], 0);

    // The level: every camera of the tree activates with a render camera and
    // registers once.
    MAGame game;
    ASSERT_TRUE(game.loadLevelFile("\\Missions\\Mission01.wdf"));
    ASSERT_TRUE(game.initLevel());
    game.postLoadLevel();
    engine::MoeEntityLibrary* lib = game.library();
    std::vector<MACamera*> active;
    std::function<void(MoeEntity&)> collect = [&](MoeEntity& e) {
        if (MACamera* c = asMACamera(&e); c != nullptr && e.hasFlag(engine::moe_flag::ExecuteEnabled))
            active.push_back(c);
        for (MoeEntity* c = e.child(); c; c = c->sibling())
            collect(*c);
    };
    collect(*lib->root());
    ASSERT_FALSE(active.empty());
    CameraManager& cameras = CameraManager::get();
    EXPECT_EQ(cameras.cameraCount(), static_cast<int>(active.size()));
    for (MACamera* c : active) {
        ASSERT_NE(c->renderNode(), nullptr) << c->description();
        EXPECT_EQ(c->renderNode()->ownerCamera(), c);
    }

    // The session's start (App::GameSession): the player's camera in slot 1.
    cameras.initPlayerCameras();
    if (!PlayerList::players().empty()) {
        const std::uint32_t uid = cameras.slot(1).activeUid;
        EXPECT_NE(uid, 0u);
        MACamera* slotCamera = nullptr;
        EXPECT_TRUE(cameras.findCameraByUid(uid, &slotCamera));
        ASSERT_NE(slotCamera, nullptr);
        EXPECT_TRUE(slotCamera->viewEnabled());
    }

    // 300 fixed frames: the views stay finite.
    for (int frame = 0; frame < 300; ++frame) {
        ASSERT_TRUE(game.update(33, 33u * static_cast<std::uint32_t>(frame + 1)));
        ASSERT_TRUE(game.postUpdate(33, 33u * static_cast<std::uint32_t>(frame + 1), false, 0));
    }
    for (const MACamera* c : cameras.cameras()) {
        EXPECT_TRUE(finite(c->position())) << c->description();
        if (c->renderNode() != nullptr) {
            EXPECT_TRUE(finite(c->renderNode()->position())) << c->description();
        }
    }
    EXPECT_TRUE(game.reset());
    EXPECT_EQ(cameras.cameraCount(), 0) << "the unload empties the manager";
}
