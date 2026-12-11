// Unit G19: MACloud, MAPrecipitation and the placed lights
// (docs/parity/G19-sky-lights.md). Each test names the original function
// whose rule it checks.
#include "../WorldTestSupport.h"
#include "SkyTestSupport.h"
#include "core/Pending.h"
#include "core/Random.h"
#include "core/X87.h"
#include "game/entity/MACorporal.h"
#include "game/gui/ComponentColor.h"
#include "game/world/sky/MACloud.h"
#include "game/world/sky/MAPrecipitation.h"
#include "game/world/sky/PlacedLights.h"
#include "moe/PropertyBag.h"

using namespace ma;
using namespace ma::game;
using namespace ma::game::test;
using engine::MoeEntity;
using moe::Variant;
namespace cf = corporal_flag;

namespace {

class CloudFixture : public SkyFixture {
protected:
    void SetUp() override {
        SkyFixture::SetUp();
        m_root = make("MARoot");
        m_library->setRoot(m_root);
        m_player = static_cast<MAPlayer*>(make("MAPlayer", m_root));
        PlayerList::add(m_player);
        m_cloud = static_cast<MACloud*>(make("MACloud", m_root));
        engine::gameTimer().reset(0.0);
        engine::gameTimer().step(0.1, 1.0);
        ASSERT_EQ(engine::gameTimer().frameDt(), 0.1);
    }

    // The cloud's drift over one frame as MA 0x0011cb20 computes it.
    Vec3 drifted(const Vec3& p) const {
        const float speed = m_cloud->windSpeed();
        const Vec3& d = m_cloud->windDirection();
        const auto dt = static_cast<float>(engine::gameTimer().frameDt());
        const X87 x = static_cast<X87>(speed) * d.x * dt;
        const X87 y = static_cast<X87>(static_cast<float>(static_cast<X87>(speed) * d.y)) * dt;
        const auto z =
            static_cast<float>(static_cast<X87>(static_cast<float>(static_cast<X87>(speed) * d.z)) * dt);
        return {static_cast<float>(x + p.x), static_cast<float>(y + p.y),
                static_cast<float>(static_cast<X87>(z) + p.z)};
    }

    MoeEntity* m_root = nullptr;
    MAPlayer* m_player = nullptr;
    MACloud* m_cloud = nullptr;
};

} // namespace

// --- MACloud -------------------------------------------------------------------------------

// MA 0x0011c870 MACloud::MACloud, 0x0011c800.
TEST_F(SkyFixture, MACloudDefaults) {
    MACloud cloud;
    EXPECT_STREQ(cloud.typeName(), "Cloud");
    EXPECT_EQ(cloud.classInfo()->name, "MACloud");
    EXPECT_EQ(cloud.layerMinY(), 45.0f);
    EXPECT_EQ(cloud.layerMaxY(), 50.0f);
    EXPECT_EQ(cloud.windSpeed(), 0.0f);
    EXPECT_EQ(cloud.windDirection(), (Vec3{}));
    EXPECT_TRUE(cloud.indestructible());
    EXPECT_FALSE(cloud.isCollidable());
    EXPECT_EQ(cloud.corporalFlags() & (cf::ForceLandHeight | cf::CastShadows | 0x4000u | cf::StaticModel),
              0u);
}

// MA 0x0011cf50 LoadProperties, 0x0011cdd0 SaveProperties, 0x0011c810
// CopyFrom (the layer only without keepIdentity).
TEST_F(SkyFixture, MACloudProperties) {
    MACloud cloud;
    moe::PropertyBag bag;
    bag.set("CloudLayerMinY", Variant::makeFloat(90.0f));
    bag.set("Corporal3DObj", Variant::makeString("\\cloud.node"));
    ASSERT_TRUE(cloud.loadProperties(bag));
    EXPECT_EQ(cloud.layerMinY(), 90.0f);
    EXPECT_EQ(cloud.layerMaxY(), 50.0f) << "never in the data: the constructor's 50";
    EXPECT_EQ(cloud.modelPath(), "\\cloud.node");
    moe::PropertyBag out;
    ASSERT_TRUE(cloud.saveProperties(out));
    EXPECT_EQ(out.get("CloudLayerMinY", Variant()).asFloat(), 90.0f);
    EXPECT_EQ(out.get("CloudLayerMaxY", Variant()).asFloat(), 50.0f);
    EXPECT_EQ(out.get("Corporal3DObj", Variant()).asString(), "\\cloud.node");

    MACloud kept;
    kept.copyFrom(cloud, true);
    EXPECT_EQ(kept.layerMinY(), 45.0f);
    MACloud copied;
    copied.copyFrom(cloud, false);
    EXPECT_EQ(copied.layerMinY(), 90.0f);
}

// MA 0x0011c990 MACloud::Activate: the height drawn from the game's random
// stream (RandFloatRange(min, max)), stored as a float; each MAEnvironment
// child of the library's root asked for the wind (MAEnvironment::GetWind,
// unit G18, pending: the still wind stays).
TEST_F(CloudFixture, ActivateDrawsTheHeight) {
    GameRandom::setSeedOverride(1234u);
    FakeTree fakes;
    MoeEntity* environment = fakes.add("MAEnvironment", "env", m_root);
    m_cloud->setPosition(Vec3{10.0f, 0.0f, 20.0f});
    m_cloud->setLayer(31.0f, 100.0f);
    ASSERT_TRUE(m_cloud->activate());
    MTRandom reference(1234u);
    const auto y = static_cast<float>(reference.randFloatRange(31.0f, 100.0f));
    EXPECT_EQ(m_cloud->position(), (Vec3{10.0f, y, 20.0f}));
    EXPECT_TRUE(ma::pending::wasReported(0x000d4eb0));
    EXPECT_EQ(m_cloud->windSpeed(), 0.0f);
    environment->unlink(); // out of the library's tree before the fake goes
}

// MA 0x0011cb20 MACloud::Update: within 500 of player 0's vehicle the cloud
// drifts with the wind by the frame time; from 500 to 700 it jumps 950
// against the wind's x and z; at 700 or more it stays where it is. Flag
// 0x1000 is cleared every time.
TEST_F(CloudFixture, DriftsJumpsAndFreezes) {
    auto* vehicle = static_cast<MACorporal*>(make("MACorporal", m_player));
    ASSERT_EQ(m_player->vehicleUid(), vehicle->uid());
    m_cloud->setWind(Vec3{1.0f, 0.25f, -0.5f}, 20.0f);

    const Vec3 start{0.0f, 100.0f, 0.0f};
    m_cloud->setPosition(start);
    vehicle->setPosition(Vec3{100.0f, 0.0f, 0.0f}); // 141 away
    m_cloud->setCorporalFlags(m_cloud->corporalFlags() | cf::StaticModel);
    m_cloud->update(100);
    const Vec3 once = drifted(start);
    EXPECT_EQ(m_cloud->position(), once);
    EXPECT_EQ(m_cloud->position(), (Vec3{2.0f, 100.5f, -1.0f}));
    EXPECT_EQ(m_cloud->corporalFlags() & cf::StaticModel, 0u);

    vehicle->setPosition(Vec3{600.0f, 100.0f, 0.0f}); // 598 away
    m_cloud->update(100);
    EXPECT_EQ(m_cloud->position(), (Vec3{once.x - 950.0f, once.y, once.z + 475.0f}));

    const Vec3 jumped = m_cloud->position();
    vehicle->setPosition(Vec3{jumped.x + 700.0f, jumped.y, jumped.z}); // exactly 700
    m_cloud->setCorporalFlags(m_cloud->corporalFlags() | cf::StaticModel);
    m_cloud->update(100);
    EXPECT_EQ(m_cloud->position(), jumped) << "frozen";
    EXPECT_EQ(m_cloud->corporalFlags() & cf::StaticModel, 0u);

    vehicle->setPosition(Vec3{jumped.x + 499.0f, jumped.y, jumped.z});
    m_cloud->update(100);
    EXPECT_EQ(m_cloud->position(), drifted(jumped));
}

// MA 0x0011cb20: without a vehicle the reference is the raw position (+0xa0)
// of the player's camera (MACamera, unit G15, pending: the origin), not made
// relative to the cloud; without a player too, a zero offset. Either way the
// cloud is "near" and drifts.
TEST_F(CloudFixture, WithoutAVehicle) {
    m_cloud->setWind(Vec3{0.0f, 0.0f, 1.0f}, 2.0f);
    m_cloud->setPosition(Vec3{5000.0f, 0.0f, 0.0f});
    MoeEntity* camera = make("MACameraFree"); // a stand-in until unit G15 lands
    m_player->setCameraUid(camera->uid());
    m_cloud->update(100);
    EXPECT_TRUE(ma::pending::wasReported(0x001409f0));
    EXPECT_EQ(m_cloud->position(), drifted(Vec3{5000.0f, 0.0f, 0.0f}));

    PlayerList::clear();
    const Vec3 before = m_cloud->position();
    m_cloud->update(100);
    EXPECT_EQ(m_cloud->position(), drifted(before));
}

// --- MAPrecipitation ----------------------------------------------------------------------

// MA 0x00126be0, 0x00126d30 Create, 0x00126d00, 0x00126c40 Activate: once
// active, indestructible, not collidable, no shadow, flag 0x1000 set and
// 0x400 cleared.
TEST_F(SkyFixture, MAPrecipitationActivate) {
    auto* rain = static_cast<MAPrecipitation*>(make("MAPrecipitation"));
    EXPECT_STREQ(rain->typeName(), "Precipitation");
    EXPECT_EQ(rain->classInfo()->name, "MAPrecipitation");
    EXPECT_FALSE(rain->indestructible());
    rain->setCollidable(true);
    rain->setCorporalFlags(rain->corporalFlags() | cf::ForceLandHeight | cf::CastShadows | 0x4000u);
    ASSERT_TRUE(rain->activate());
    EXPECT_TRUE(rain->indestructible());
    EXPECT_FALSE(rain->isCollidable());
    EXPECT_EQ(rain->corporalFlags() & (cf::ForceLandHeight | cf::CastShadows | 0x4000u), 0u);
    EXPECT_NE(rain->corporalFlags() & cf::StaticModel, 0u);
}

// --- the placed lights ---------------------------------------------------------------------

// MA 0x00131b30, 0x00132310, 0x00133560 (the constructors), the type names
// and class infos.
TEST_F(SkyFixture, LightDefaults) {
    const LightColour colour{0x96, 0xaa, 0xaf, 0xff};
    MAPointLight point;
    EXPECT_STREQ(point.typeName(), "Point Light");
    EXPECT_EQ(point.classInfo()->name, "MAPointLight");
    EXPECT_EQ(point.colour(), colour);
    EXPECT_EQ(point.radius(), 20.0f);
    EXPECT_TRUE(point.on());
    EXPECT_EQ(point.lightNode(), nullptr);
    EXPECT_NE(point.flags() & engine::moe_flag::Group, 0u);
    MASpotLight spot;
    EXPECT_STREQ(spot.typeName(), "Spot Light");
    EXPECT_EQ(spot.classInfo()->name, "MASpotLight");
    EXPECT_EQ(spot.colour(), colour);
    EXPECT_EQ(spot.radius(), 20.0f);
    MADirectionalLight sun;
    EXPECT_STREQ(sun.typeName(), "Directional Light");
    EXPECT_EQ(sun.classInfo()->name, "MADirectionalLight");
    EXPECT_EQ(sun.colour(), colour);
    EXPECT_TRUE(sun.on());
    Vec3 dir;
    Vec3 up;
    sun.direction().getDirectionUp(&dir, &up);
    EXPECT_EQ(dir, (Vec3{1.0f, -1.0f, 1.0f}));
    EXPECT_EQ(up, (Vec3{0.0f, 1.0f, 0.0f}));
}

// MA 0x00131f60 / 0x00132760 LoadProperties, 0x00131d70 / 0x00132570
// SaveProperties: LightOn (uint32), LightColor (a colour whose low byte is
// the first byte), LightRadius, then MADummyObj's ObjPosition.
TEST_F(SkyFixture, PointAndSpotLightProperties) {
    MAPointLight point;
    moe::PropertyBag out;
    ASSERT_TRUE(point.saveProperties(out));
    EXPECT_EQ(out.get("LightOn", Variant()).type(), moe::VariantType::UInt32);
    EXPECT_EQ(out.get("LightOn", Variant()).asUInt32(), 1u);
    EXPECT_EQ(out.get("LightColor", Variant()).type(), moe::VariantType::Colour);
    EXPECT_EQ(out.get("LightColor", Variant()).asColour(), 0xffafaa96u);
    EXPECT_EQ(out.get("LightRadius", Variant()).asFloat(), 20.0f);
    EXPECT_NE(out.find(moe::PropertyBag::hashKey("ObjPosition")), nullptr);

    moe::PropertyBag bag;
    bag.set("LightOn", Variant::makeUInt32(0));
    bag.set("LightColor", Variant::makeColour(0x11223344u));
    bag.set("LightRadius", Variant::makeFloat(7.5f));
    bag.set("ObjPosition", Variant::makeVec3(Vec3{1.0f, 2.0f, 3.0f}));
    MASpotLight spot;
    ASSERT_TRUE(spot.loadProperties(bag));
    EXPECT_FALSE(spot.on());
    EXPECT_EQ(spot.colour(), (LightColour{0x44, 0x33, 0x22, 0x11}));
    EXPECT_EQ(spot.radius(), 7.5f);
    EXPECT_EQ(spot.position(), (Vec3{1.0f, 2.0f, 3.0f}));

    MASpotLight copy;
    copy.copyFrom(spot, true);
    EXPECT_FALSE(copy.on());
    EXPECT_EQ(copy.colour(), spot.colour());
    EXPECT_EQ(copy.radius(), 7.5f);
}

// MA 0x00131a60 / 0x001321c0 (Activate), 0x001322a0 (the sync), 0x001321d0
// (OnRemove): the point light makes its node through the scene manager (none
// here, OpenMA: no node); the spot light never does.
TEST_F(SkyFixture, LightActivationWithoutAScene) {
    auto* point = static_cast<MAPointLight*>(make("MAPointLight"));
    auto* spot = static_cast<MASpotLight*>(make("MASpotLight"));
    auto* sun = static_cast<MADirectionalLight*>(make("MADirectionalLight"));
    EXPECT_TRUE(point->activate());
    EXPECT_TRUE(spot->activate());
    EXPECT_TRUE(sun->activate());
    EXPECT_EQ(point->lightNode(), nullptr);
    EXPECT_EQ(spot->lightNode(), nullptr);
    EXPECT_EQ(sun->lightNode(), nullptr);
    EXPECT_TRUE(point->syncModelToBody(33));
    EXPECT_TRUE(spot->syncModelToBody(33));
    EXPECT_TRUE(sun->syncModelToBody(33));
    point->update(33); // MAEntity's Update: the sync (slot 21)
    point->onRemove();
    spot->onRemove();
    sun->onRemove();
}

// MA 0x00133cc0 LoadProperties: LightDirection defaults to (1, -1, 1), not to
// the current direction, and is set with up (0, 1, 0); MA 0x00133ab0
// SaveProperties: the direction's forward vector; MA 0x00133960 CopyFrom.
TEST_F(SkyFixture, DirectionalLightProperties) {
    MADirectionalLight sun;
    moe::PropertyBag bag;
    bag.set("LightDirection", Variant::makeVec3(Vec3{0.0f, -1.0f, 0.0f}));
    bag.set("LightColor", Variant::makeColour(0x80402010u));
    bag.set("MAMaxHitPoints", Variant::makeInt32(5));
    ASSERT_TRUE(sun.loadProperties(bag));
    Vec3 dir;
    Vec3 up;
    sun.direction().getDirectionUp(&dir, &up);
    EXPECT_EQ(dir, (Vec3{0.0f, -1.0f, 0.0f}));
    EXPECT_EQ(up, (Vec3{0.0f, 1.0f, 0.0f}));
    EXPECT_EQ(sun.colour(), (LightColour{0x10, 0x20, 0x40, 0x80}));
    EXPECT_EQ(sun.maxHitPoints(), 5) << "MAEntity's keys too";

    MADirectionalLight copy;
    copy.copyFrom(sun, true);
    copy.direction().getDirectionUp(&dir, &up);
    EXPECT_EQ(dir, (Vec3{0.0f, -1.0f, 0.0f}));
    EXPECT_EQ(copy.colour(), sun.colour());

    moe::PropertyBag empty;
    ASSERT_TRUE(sun.loadProperties(empty));
    sun.direction().getDirectionUp(&dir, &up);
    EXPECT_EQ(dir, (Vec3{1.0f, -1.0f, 1.0f})) << "the default, not the current direction";

    moe::PropertyBag out;
    ASSERT_TRUE(sun.saveProperties(out));
    EXPECT_EQ(out.get("LightDirection", Variant()).asVec3(), (Vec3{1.0f, -1.0f, 1.0f}));
    EXPECT_EQ(out.get("LightOn", Variant()).asUInt32(), 1u);
    EXPECT_EQ(out.get("LightColor", Variant()).asColour(), 0x80402010u);
    EXPECT_NE(out.find(moe::PropertyBag::hashKey("MAMaxHitPoints")), nullptr);
}

// MA 0x001333c0: a directional light goes under an MATerrain or an MAGroup.
TEST_F(SkyFixture, DirectionalLightParents) {
    MADirectionalLight sun;
    EXPECT_FALSE(sun.isValidParent(nullptr));
    FakeTree fakes;
    EXPECT_TRUE(sun.isValidParent(fakes.add("MATerrain", "terrain", nullptr)));
    EXPECT_TRUE(sun.isValidParent(make("MAGroup")));
    EXPECT_FALSE(sun.isValidParent(make("MARoot")));
    EXPECT_FALSE(sun.isValidParent(make("MASky")));
}
