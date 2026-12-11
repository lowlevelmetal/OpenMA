// Unit G24: the elevator, diffuse, position and rotation recoil, position
// snap, heat sink and alpha falloff modifiers, on synthetic entities and
// scene nodes. Each test names the original function whose rule it checks;
// the reference values are worked out from the listing by hand (doubles
// standing for the x87 registers, each store to a dword rounded to float).
#include "SubObjTestSupport.h"
#include "core/Transform.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityModifier.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/render/VertexShaderRef.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/render/mgMesh.h"
#include "engine/scene/Object3D.h"
#include "game/entity/MACorporal.h"
#include "game/subobj/MAModMechHeatSink.h"
#include "game/subobj/MAModSubObjPosRecoil.h"
#include "game/subobj/MAModSubObjPosSnap.h"
#include "game/subobj/MAModSubObjRecoil.h"
#include "game/subobj/MAModSubObjRotRecoil.h"
#include "game/subobj/MAModSubObjectAlphaFalloff.h"
#include "game/subobj/MAModSubObjectDiffuse.h"
#include "game/subobj/MAModSubObjectElevator.h"
#include "game/world/GameRandom.h"
#include "moe/PropertyBag.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>

using namespace ma;
using namespace ma::engine;
using namespace ma::game;
using game::test::make;
using game::test::makeAs;
using game::test::Probe;
using moe::Variant;

namespace {

// The game clock at `ms` (Timer::Reset half a millisecond later, so that the
// truncation to whole milliseconds gives `ms`).
void setGameTime(std::uint32_t ms) {
    gameTimer().reset((static_cast<double>(ms) + 0.5) / 1000.0);
    ASSERT_EQ(gameTimer().gameTimeMs(), ms);
}

// One fixed step of 0.033 s (Timer::Step): frameDt 0.033, frameDtMs 33.
void step33() {
    gameTimer().step(0.033, 1.0);
    ASSERT_EQ(gameTimer().frameDt(), 0.033);
    ASSERT_EQ(gameTimer().frameDtMs(), 33u);
}

// Probes that reach the members the tests set up.
struct ElevatorProbe : Probe<MAModSubObjectElevator> {
    void moveTo(float next, float current) {
        m_state = kMoving;
        m_nextStop = next;
        m_curOffset = current;
    }
};

struct PosRecoilProbe : Probe<MAModSubObjPosRecoil> {
    void setup(const Vec3& snap, bool instant1, bool instant2) {
        m_snapTo = snap;
        m_snapInstant1 = instant1;
        m_snapInstant2 = instant2;
    }
    void setTriggered() { m_triggered = true; }
};

struct RotRecoilProbe : Probe<MAModSubObjRotRecoil> {
    void setup(const Vec3& snap, bool instant1, bool instant2, bool enableX) {
        m_snapTo = snap;
        m_snapInstant1 = instant1;
        m_snapInstant2 = instant2;
        m_enableX = enableX;
    }
};

// A material whose diffuse colour the test sets (bytes B, G, R, A).
class DiffuseMaterial : public mgMaterialBase {
public:
    explicit DiffuseMaterial(std::array<std::uint8_t, 4> bgra) : m_bgra(bgra) {}
    std::int32_t type() const override { return 1; }
    bool clone(mgMaterialBase** out) override {
        *out = nullptr;
        return false;
    }
    bool copyFrom(const mgMaterialBase&) override { return true; }
    bool setRenderState(const MaterialRenderState& state) override {
        m_state = state;
        return true;
    }
    const MaterialRenderState* renderState() const override { return &m_state; }
    bool setDiffuse(const std::uint8_t*) override { return true; }
    bool setSelfIllumination(const std::uint8_t*) override { return true; }
    bool setSpecular(float, float, const std::uint8_t*) override { return true; }
    void diffuse(std::uint8_t* bgra) const override {
        for (std::size_t i = 0; i < 4; ++i)
            bgra[i] = m_bgra[i];
    }
    std::int32_t textureCount() const override { return 0; }
    bool texture(std::int32_t, mgTexture**) override { return false; }
    int refCount() const override { return m_refs; }
    void addRef() override { ++m_refs; }
    int release() override { return --m_refs; }
    bool setParams(const void*) override { return true; }

private:
    std::array<std::uint8_t, 4> m_bgra;
    MaterialRenderState m_state;
    int m_refs = 1;
};

} // namespace

// MA 0x00235d30.. StaticInit_Register_*: the factories are attached in their
// classes' slots, and the library makes each class (not a stand-in).
TEST(SubObjModifiersB, FactoriesMakeTheirClasses) {
    game::test::registerUnits();
    const char* const names[] = {"MAModSubObjectElevator",    "MAModSubObjectDiffuse", "MAModSubObjPosRecoil",
                                 "MAModSubObjRotRecoil",      "MAModSubObjPosSnap",    "MAModMechHeatSink",
                                 "MAModSubObjectAlphaFalloff"};
    MoeEntityLibrary lib;
    for (const char* name : names) {
        EXPECT_NE(registry().moeFactory(classId(name)), nullptr) << name;
        MoeEntity* e = lib.createEntity(classId(name));
        ASSERT_TRUE(e) << name;
        EXPECT_TRUE(e->isExactly(classId(name))) << name;
        EXPECT_EQ(e->standInFor(), 0u) << name;
        EXPECT_TRUE(e->isKindOf(classId("MAModSubObject"))) << name;
    }
}

// The constructors MA 0x0014ed70, 0x0014fd80, 0x00150a60, 0x00151e90,
// 0x00153c50, 0x00154680, 0x001561d0.
TEST(SubObjModifiersB, ConstructorsSetTheOriginalDefaults) {
    MAModSubObjectElevator elevator;
    EXPECT_EQ(elevator.yOffset(), 0.0f);
    EXPECT_EQ(elevator.maxSpeed(), 10.0f);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(elevator.minSpeed()), 0x3d4ccccdu);
    EXPECT_EQ(elevator.floorStops(), 3);
    EXPECT_EQ(elevator.floorDelay(), 1500u);
    EXPECT_EQ(elevator.state(), MAModSubObjectElevator::kChoosing);
    EXPECT_EQ(elevator.axis(), 1);
    EXPECT_EQ(elevator.maxHeating(), 100);

    MAModSubObjectDiffuse diffuse;
    EXPECT_EQ(diffuse.startColor(), 0u);
    EXPECT_EQ(diffuse.rndOffset(), 0u);
    EXPECT_FALSE(diffuse.pingPong());

    MAModSubObjPosRecoil posRecoil;
    EXPECT_EQ(posRecoil.snapSpeed(), 4.0f);
    EXPECT_EQ(posRecoil.snapSpeed2(), 4.0f);
    EXPECT_FALSE(posRecoil.snapInstant1());
    EXPECT_TRUE(posRecoil.snapInstant2());
    EXPECT_FALSE(posRecoil.triggered());
    EXPECT_FALSE(posRecoil.recoiling());
    EXPECT_EQ(posRecoil.barrelBits(), 0u);

    MAModSubObjRotRecoil rotRecoil;
    EXPECT_TRUE(rotRecoil.enableX());
    EXPECT_TRUE(rotRecoil.enableY());
    EXPECT_TRUE(rotRecoil.enableZ());
    EXPECT_EQ(rotRecoil.snapSpeed(), 4.0f);
    EXPECT_EQ(rotRecoil.snapSpeed2(), 4.0f);
    EXPECT_FALSE(rotRecoil.snapInstant1());
    EXPECT_TRUE(rotRecoil.snapInstant2());
    EXPECT_EQ(rotRecoil.barrelBits(), 0u);

    MAModSubObjPosSnap posSnap;
    EXPECT_EQ(posSnap.snapSpeed(), 4.0f);
    EXPECT_FALSE(posSnap.snapped());

    MAModMechHeatSink heatSink;
    EXPECT_EQ(heatSink.heatScalingDelta(), 0.25f);
    EXPECT_EQ(heatSink.heatScalingRate(), 0.5f);
    EXPECT_EQ(heatSink.pulseSign(), 1.0f);
    EXPECT_EQ(heatSink.specularPower(), 1.0f);
    EXPECT_EQ(heatSink.maxScalingFactor(), 1.0f);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(heatSink.testHeatPercent()), 0x3e99999au);
    EXPECT_EQ(heatSink.minHeatColor(), (std::array<std::uint8_t, 4>{0x00, 0x70, 0xe0, 0xff}));
    EXPECT_EQ(heatSink.maxHeatColor(), (std::array<std::uint8_t, 4>{0x00, 0x00, 0xe0, 0xff}));
    EXPECT_EQ(heatSink.shader(), nullptr);
    EXPECT_FALSE(heatSink.bound());

    MAModSubObjectAlphaFalloff falloff;
    EXPECT_EQ(falloff.origScalingFactor(), 1.0f);
    EXPECT_EQ(falloff.currentScalingFactor(), 1.0f);
    EXPECT_EQ(falloff.specularPower(), 4.0f);
    EXPECT_EQ(falloff.scalingDelta(), 0.0f);
    EXPECT_EQ(falloff.scaleDeltaSign(), 1.0f);
    EXPECT_EQ(falloff.minScalingFactor(), 0.0f);
    EXPECT_EQ(falloff.maxScalingFactor(), 1.0f);
    EXPECT_EQ(falloff.coneAxis(), 0);
    EXPECT_EQ(falloff.posDPPower(), 2.0f);
    EXPECT_EQ(falloff.posDPFactor(), 1.0f);
    EXPECT_EQ(falloff.negDPPower(), 2.0f);
    EXPECT_EQ(falloff.negDPFactor(), 0.5f);
}

// The literal slots: type names (slot 4), target labels (slot 21) and help
// texts (slot 22; the recoil and snap classes keep the default MA 0x00069c50).
TEST(SubObjModifiersB, NamesLabelsAndHelpTexts) {
    MAModSubObjectElevator elevator;
    EXPECT_STREQ(elevator.typeName(), "MAModSubObjectElevator");
    EXPECT_STREQ(elevator.targetLabel(), "Elevator Translate - Node");
    EXPECT_STREQ(elevator.helpText(), "Simulates a moving elevator effect");
    MAModSubObjectDiffuse diffuse;
    EXPECT_STREQ(diffuse.typeName(), "MAModSubObjectDiffuse");
    EXPECT_STREQ(diffuse.targetLabel(), "Diffuse - Node");
    EXPECT_STREQ(diffuse.helpText(), "Modifier not implemented (Yet)");
    MAModSubObjPosRecoil posRecoil;
    EXPECT_STREQ(posRecoil.typeName(), "SubObject Recoil Position");
    EXPECT_STREQ(posRecoil.targetLabel(), "Recoil Pos - Node");
    EXPECT_STREQ(posRecoil.helpText(), "No description is available");
    MAModSubObjRotRecoil rotRecoil;
    EXPECT_STREQ(rotRecoil.typeName(), "SubObject Recoil Rotation");
    EXPECT_STREQ(rotRecoil.targetLabel(), "Recoil Rot - Node");
    MAModSubObjPosSnap posSnap;
    EXPECT_STREQ(posSnap.typeName(), "SubObject Snap Position");
    EXPECT_STREQ(posSnap.targetLabel(), "Snap Pos - Node");
    MAModMechHeatSink heatSink;
    EXPECT_STREQ(heatSink.typeName(), "MAModMechHeatSink");
    EXPECT_STREQ(heatSink.targetLabel(), "'Mech Heatsink (VS) - Node");
    EXPECT_STREQ(heatSink.helpText(),
                 "Provides alpha-blending falloff with based on heat level to make a 'heat "
                 "glow' for 'Mech heat sinks.");
    MAModSubObjectAlphaFalloff falloff;
    EXPECT_STREQ(falloff.typeName(), "MAModSubObjectAlphaFalloff");
    EXPECT_STREQ(falloff.targetLabel(), "AlphaFalloff (VS) - Node");
    EXPECT_STREQ(falloff.helpText(), "Drops alpha based on specular power formula");
}

// MA 0x0014f7f0 / 0x0014f2d0 (Elevator), 0x00150490 / 0x001501e0 (Diffuse),
// 0x00151630 / 0x00151250 (PosRecoil), 0x00153450 / 0x00152ea0 (RotRecoil),
// 0x00154200 / 0x00154070 (PosSnap): the keys and their types.
TEST(SubObjModifiersB, LoadAndSaveTheKeys) {
    moe::PropertyBag in;
    in.set("ElevatorYOffset", Variant::makeFloat(12.5f));
    in.set("ElevatorFloorStop", Variant::makeInt32(5));
    in.set("ElevatorMaxSpeed", Variant::makeFloat(3.0f));
    in.set("ElevatorMinSpeed", Variant::makeFloat(0.25f));
    in.set("ElevatorFloorDelay", Variant::makeUInt32(2000));
    in.set("ElevatorAxis", Variant::makeInt32(2));
    in.set("SubObjectName", Variant::makeString("lift"));
    MAModSubObjectElevator elevator;
    ASSERT_TRUE(elevator.loadProperties(in));
    EXPECT_EQ(elevator.yOffset(), 12.5f);
    EXPECT_EQ(elevator.floorStops(), 5);
    EXPECT_EQ(elevator.maxSpeed(), 3.0f);
    EXPECT_EQ(elevator.minSpeed(), 0.25f);
    EXPECT_EQ(elevator.floorDelay(), 2000u);
    EXPECT_EQ(elevator.axis(), 2);
    EXPECT_EQ(elevator.subObjectName(), "lift");
    moe::PropertyBag out;
    ASSERT_TRUE(elevator.saveProperties(out));
    EXPECT_EQ(out.get("ElevatorYOffset", Variant()).type(), moe::VariantType::Float);
    EXPECT_EQ(out.get("ElevatorFloorStop", Variant()).type(), moe::VariantType::Int32);
    EXPECT_EQ(out.get("ElevatorFloorDelay", Variant()).type(), moe::VariantType::UInt32);
    EXPECT_EQ(out.get("ElevatorNextStop", Variant()).type(), moe::VariantType::Float);
    EXPECT_EQ(out.get("ElevatorCurOffset", Variant()).type(), moe::VariantType::Float);
    EXPECT_EQ(out.get("ElevatorAxis", Variant()).asInt32(), 2);

    moe::PropertyBag d;
    d.set("DiffuseStartColor", Variant::makeUInt32(0xff102030u));
    d.set("DiffuseRndOffset", Variant::makeUInt32(250));
    d.set("DiffusePingPong", Variant::makeInt32(7));
    MAModSubObjectDiffuse diffuse;
    ASSERT_TRUE(diffuse.loadProperties(d));
    EXPECT_EQ(diffuse.startColor(), 0xff102030u);
    EXPECT_EQ(diffuse.endColor(), 0u);
    EXPECT_EQ(diffuse.rndOffset(), 250u);
    EXPECT_TRUE(diffuse.pingPong());
    moe::PropertyBag dOut;
    diffuse.saveProperties(dOut);
    EXPECT_EQ(dOut.get("DiffusePingPong", Variant()).type(), moe::VariantType::Int32);
    EXPECT_EQ(dOut.get("DiffusePingPong", Variant()).asInt32(), 1);

    moe::PropertyBag r;
    r.set("SnapTo", Variant::makeVec3(Vec3{0.0f, 45.0f, 0.0f}));
    r.set("SnapSpeed", Variant::makeFloat(10.0f));
    r.set("SnapInstant2", Variant::makeBool(true));
    r.set("EnableX", Variant::makeBool(false));
    r.set("EnableZ", Variant::makeBool(false));
    r.set("BarrelBits", Variant::makeUInt32(0x1f8c));
    MAModSubObjRotRecoil rot;
    ASSERT_TRUE(rot.loadProperties(r));
    EXPECT_EQ(rot.snapTo().y, 45.0f);
    EXPECT_EQ(rot.snapSpeed(), 10.0f);
    EXPECT_EQ(rot.snapSpeed2(), 4.0f);
    EXPECT_FALSE(rot.enableX());
    EXPECT_TRUE(rot.enableY());
    EXPECT_FALSE(rot.enableZ());
    EXPECT_EQ(rot.barrelBits(), 0x1f8cu);
    moe::PropertyBag rOut;
    rot.saveProperties(rOut);
    EXPECT_EQ(rOut.get("SnapTo", Variant()).type(), moe::VariantType::Vec3);
    EXPECT_EQ(rOut.get("EnableX", Variant()).type(), moe::VariantType::Bool);
    EXPECT_EQ(rOut.get("BarrelBits", Variant()).asUInt32(), 0x1f8cu);

    MAModSubObjPosRecoil pos;
    ASSERT_TRUE(pos.loadProperties(r));
    EXPECT_EQ(pos.snapTo().y, 45.0f);
    EXPECT_EQ(pos.barrelBits(), 0x1f8cu);
    MAModSubObjPosSnap snap;
    ASSERT_TRUE(snap.loadProperties(r));
    EXPECT_EQ(snap.snapTo().y, 45.0f);
    EXPECT_EQ(snap.snapSpeed(), 10.0f);
}

// MA 0x00155620 / 0x00154eb0 (MAModMechHeatSink) and MA 0x001575b0 /
// 0x00156c70 (MAModSubObjectAlphaFalloff): the colours load as bytes by
// channel; the alpha falloff's ScalingFactor and MaxScalingFactor both load
// the maximum, and CurrentScalingFactor defaults to the maximum.
TEST(SubObjModifiersB, HeatSinkAndAlphaFalloffKeys) {
    moe::PropertyBag h;
    h.set("MinimumHeatColorRed", Variant::makeUInt8(0x11));
    h.set("MinimumHeatColorGreen", Variant::makeUInt8(0x22));
    h.set("MaximumHeatColorBlue", Variant::makeUInt8(0x33));
    h.set("Test Heat Percent", Variant::makeFloat(0.75f));
    h.set("Specular Power", Variant::makeFloat(8.0f));
    MAModMechHeatSink heat;
    ASSERT_TRUE(heat.loadProperties(h));
    EXPECT_EQ(heat.minHeatColor(), (std::array<std::uint8_t, 4>{0x00, 0x22, 0x11, 0xff}));
    EXPECT_EQ(heat.maxHeatColor(), (std::array<std::uint8_t, 4>{0x33, 0x00, 0xe0, 0xff}));
    EXPECT_EQ(heat.testHeatPercent(), 0.75f);
    EXPECT_EQ(heat.specularPower(), 8.0f);
    moe::PropertyBag hOut;
    heat.saveProperties(hOut);
    EXPECT_EQ(hOut.get("MinimumHeatColorRed", Variant()).type(), moe::VariantType::UInt8);
    EXPECT_EQ(hOut.get("MinimumHeatColorRed", Variant()).asUInt8(), 0x11);
    EXPECT_EQ(hOut.get("HeatCurrentScaleDeltaSign", Variant()).asFloat(), 1.0f);

    moe::PropertyBag a;
    a.set("ScalingFactor", Variant::makeFloat(3.0f));
    a.set("ScalingPingPong", Variant::makeInt32(1));
    a.set("ConeAxis", Variant::makeInt32(2));
    MAModSubObjectAlphaFalloff falloff;
    ASSERT_TRUE(falloff.loadProperties(a));
    EXPECT_EQ(falloff.maxScalingFactor(), 3.0f);
    EXPECT_EQ(falloff.currentScalingFactor(), 3.0f); // the maximum as the default
    EXPECT_EQ(falloff.origScalingFactor(), 1.0f);
    EXPECT_TRUE(falloff.pingPong());
    EXPECT_FALSE(falloff.loop());
    EXPECT_EQ(falloff.coneAxis(), 2);
    a.set("MaxScalingFactor", Variant::makeFloat(5.0f));
    a.set("CurrentScalingFactor", Variant::makeFloat(0.5f));
    MAModSubObjectAlphaFalloff second;
    ASSERT_TRUE(second.loadProperties(a));
    EXPECT_EQ(second.maxScalingFactor(), 5.0f);
    EXPECT_EQ(second.currentScalingFactor(), 0.5f);
    moe::PropertyBag aOut;
    second.saveProperties(aOut);
    EXPECT_EQ(aOut.get("MaxScalingFactor", Variant()).asFloat(), 5.0f);
    EXPECT_EQ(aOut.get("ScalingPingPong", Variant()).type(), moe::VariantType::Int32);
    EXPECT_EQ(aOut.get("ChangeScalingStartTime", Variant()).type(), moe::VariantType::UInt32);
    EXPECT_EQ(aOut.get("ScalingFactor", Variant::makeFloat(-1.0f)).asFloat(), -1.0f); // not saved
}

// MA 0x0014ecd0 (the elevator copies whatever keepIdentity says) and MA
// 0x001509c0 / 0x00151dd0 / 0x00153be0 (the recoil and snap classes copy only
// without keepIdentity).
TEST(SubObjModifiersB, CopyFromFollowsKeepIdentity) {
    MAModSubObjectElevator a;
    moe::PropertyBag bag;
    bag.set("ElevatorYOffset", Variant::makeFloat(7.0f));
    bag.set("SnapSpeed", Variant::makeFloat(9.0f));
    a.loadProperties(bag);
    MAModSubObjectElevator b;
    b.copyFrom(a, true);
    EXPECT_EQ(b.yOffset(), 7.0f);

    MAModSubObjRotRecoil r;
    r.loadProperties(bag);
    MAModSubObjRotRecoil kept;
    kept.copyFrom(r, true);
    EXPECT_EQ(kept.snapSpeed(), 4.0f);
    MAModSubObjRotRecoil copied;
    copied.copyFrom(r, false);
    EXPECT_EQ(copied.snapSpeed(), 9.0f);

    MAModSubObjPosSnap s;
    s.loadProperties(bag);
    MAModSubObjPosSnap sKept;
    sKept.copyFrom(s, true);
    EXPECT_EQ(sKept.snapSpeed(), 4.0f);
    MAModSubObjPosSnap sCopied;
    sCopied.copyFrom(s, false);
    EXPECT_EQ(sCopied.snapSpeed(), 9.0f);
}

// MA 0x0014eb60 (the elevator's Reset) and MA 0x0014f000
// MAModSubObjectElevator::Update: the rest position, a moving step (the
// remaining distance per second times frameDtMs * 0.001f), the arrival
// within MinSpeed, the wait of FloorDelay and the next random stop.
TEST(SubObjModifiersB, ElevatorMovesBetweenFloors) {
    GameRandom::setSeedOverride(1234u);
    setGameTime(10000);
    SceneNode node;
    node.setPosition(Vec3{1.0f, 2.0f, 3.0f});
    MoeEntityLibrary lib;
    ElevatorProbe m;
    m.join(lib);
    m.bindTo(&node);
    moe::PropertyBag bag;
    bag.set("ElevatorYOffset", Variant::makeFloat(9.0f));
    bag.set("ElevatorFloorDelay", Variant::makeUInt32(500));
    m.loadProperties(bag);
    ASSERT_TRUE(m.activate());
    EXPECT_EQ(m.rest(), (Vec3{1.0f, 2.0f, 3.0f}));

    // A move from 0 to 6 at frameDtMs 33: seconds = float(33 * 0.001f),
    // speed 6 (under MaxSpeed), offset = float(6 * seconds).
    step33();
    m.moveTo(6.0f, 0.0f);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(m.state(), MAModSubObjectElevator::kMoving);
    EXPECT_EQ(m.speed(), 6.0f);
    EXPECT_EQ(m.curOffset(), 0x1.958106p-3f);
    EXPECT_EQ(node.position().x, 1.0f);
    EXPECT_EQ(node.position().y, 0x1.195810p+1f);
    EXPECT_EQ(node.position().z, 3.0f);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(m.curOffset(), 0x1.8ed02cp-2f);

    // Far away the speed is clamped to MaxSpeed (10).
    m.moveTo(100.0f, 0.0f);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(m.speed(), 10.0f);
    // Moving, the distance is above MinSpeed, so the MinSpeed floor (less
    // than MinSpeed away) never applies: the speed is the distance.
    m.moveTo(-0.06f, 0.0f);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(m.speed(), -0.06f);

    // Within MinSpeed: arrived, waiting from now; the node is at the stop.
    m.moveTo(6.0f, 5.96f);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(m.state(), MAModSubObjectElevator::kWaiting);
    EXPECT_EQ(m.curOffset(), 6.0f);
    EXPECT_EQ(m.stopTime(), gameTimer().gameTimeMs());
    EXPECT_EQ(node.position().y, 8.0f);
    // Waiting: nothing moves until FloorDelay has passed.
    const std::uint32_t arrived = gameTimer().gameTimeMs();
    setGameTime(arrived + 499);
    node.setPosition(Vec3{});
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(m.state(), MAModSubObjectElevator::kWaiting);
    EXPECT_EQ(node.position(), (Vec3{}));
    // Then the next stop is a random floor: a multiple of 9 / 3.
    setGameTime(arrived + 500);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_NE(m.state(), MAModSubObjectElevator::kChoosing);
    const float floor = m.nextStop() / 3.0f;
    EXPECT_TRUE(floor == 0.0f || floor == 1.0f || floor == 2.0f) << m.nextStop();
    GameRandom::setSeedOverride(std::nullopt);
}

// MA 0x00150010 MAModSubObjectDiffuse::Reset and MA 0x001501c0 (Update): the
// reset time is now; without a random offset the begin time is StartTime.
TEST(SubObjModifiersB, DiffuseResetSchedules) {
    setGameTime(4000);
    MoeEntityLibrary lib;
    Probe<MAModSubObjectDiffuse> m;
    m.join(lib);
    m.setStartTime(300);
    ASSERT_TRUE(m.activate());
    EXPECT_EQ(m.resetTime(), 4000u);
    EXPECT_EQ(m.beginTime(), 300u);
    moe::PropertyBag bag;
    bag.set("DiffuseRndOffset", Variant::makeUInt32(100));
    m.loadProperties(bag);
    ASSERT_TRUE(m.activate());
    EXPECT_GE(m.beginTime(), 300u);
    EXPECT_LT(m.beginTime(), 400u);
    SceneNode node;
    m.bindTo(&node);
    EXPECT_TRUE(m.isActiveNow());
}

// MA 0x00151d60 MAModSubObjRecoil::SignCrossed and MA 0x00150e80 (the
// position recoil's dot product test).
TEST(SubObjModifiersB, SignCrossedTests) {
    EXPECT_FALSE(MAModSubObjRecoil::signCrossed(1.0f, 2.0f, 3.0f, 1.0f, 1.0f, 1.0f));
    EXPECT_FALSE(MAModSubObjRecoil::signCrossed(0.0f, -2.0f, 0.0f, 1.0f, 0.0f, 1.0f));
    EXPECT_TRUE(MAModSubObjRecoil::signCrossed(1.0f, 2.0f, -3.0f, 1.0f, 1.0f, 1.0f));
    const float nan = std::numeric_limits<float>::quiet_NaN();
    EXPECT_FALSE(MAModSubObjRecoil::signCrossed(nan, nan, nan, 1.0f, 1.0f, 1.0f));

    // (f*c + e*b) + d*a at most zero.
    EXPECT_TRUE(MAModSubObjPosRecoil::signCrossed(1.0f, 1.0f, 0.0f, -1.0f, 1.0f, 5.0f));
    EXPECT_TRUE(MAModSubObjPosRecoil::signCrossed(1.0f, 0.0f, 0.0f, -1.0f, 0.0f, 0.0f));
    EXPECT_FALSE(MAModSubObjPosRecoil::signCrossed(1.0f, 0.0f, 0.0f, 0.5f, 0.0f, 0.0f));
    EXPECT_FALSE(MAModSubObjPosRecoil::signCrossed(nan, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f));
}

// MA 0x00152090 MAModSubObjRecoil::ParseBarrelType (with MA 0x00151cd0) and
// MA 0x00152370: the 15 barrel types by bit, compared without case.
TEST(SubObjModifiersB, BarrelTypesNameTheBits) {
    std::uint32_t bits = 0;
    EXPECT_TRUE(MAModSubObjRecoil::setBarrelType(bits, "AutoCannon Light", true));
    EXPECT_TRUE(MAModSubObjRecoil::setBarrelType(bits, "laser med", true));
    EXPECT_TRUE(MAModSubObjRecoil::setBarrelType(bits, "Gause Heavy", true));
    EXPECT_TRUE(MAModSubObjRecoil::setBarrelType(bits, "Laser Pulse", true));
    EXPECT_EQ(bits, (1u << 1) | (1u << 5) | (1u << 9) | (1u << 15));
    EXPECT_FALSE(MAModSubObjRecoil::setBarrelType(bits, "Gauss Heavy", true));
    EXPECT_TRUE(MAModSubObjRecoil::setBarrelType(bits, "LASER MED", false));
    EXPECT_EQ(bits, (1u << 1) | (1u << 9) | (1u << 15));
    std::uint32_t on = 7;
    EXPECT_TRUE(MAModSubObjRecoil::barrelType(bits, "PPC Heavy", on));
    EXPECT_EQ(on, 0u);
    EXPECT_TRUE(MAModSubObjRecoil::barrelType(bits, "gause heavy", on));
    EXPECT_EQ(on, 1u);
    EXPECT_FALSE(MAModSubObjRecoil::barrelType(bits, "Flamer", on));
    // The retail BarrelBits 0x1f8c: AutoCannon Med and Heavy, Gauss Light to
    // PPC Heavy.
    EXPECT_TRUE(MAModSubObjRecoil::barrelType(0x1f8cu, "AutoCannon Med", on));
    EXPECT_EQ(on, 1u);
    EXPECT_TRUE(MAModSubObjRecoil::barrelType(0x1f8cu, "Laser Light", on));
    EXPECT_EQ(on, 0u);
}

// OpenMA's MAModSubObjRecoil::easeToward, the step inlined in MA 0x00152b10,
// 0x00152ca0 and 0x00153e30: x rounds the scaled difference and the step, y
// rounds only the step, z rounds the difference and keeps the step. The
// inputs make each component differ from the exact form (one rounding) or
// from rounding every operation.
TEST(SubObjModifiersB, EaseTowardRoundsAsTheListing) {
    step33();
    Vec3 current{-0x1.38f73ap+5f, -0x1.e5e7ecp-1f, 0x1.e7b3a8p+4f};
    MAModSubObjRecoil::easeToward(current, Vec3{0x1.758038p+5f, -0x1.e440d6p+4f, -0x1.2aae02p+5f}, 10.0f);
    EXPECT_EQ(current.x, -0x1.59ba1cp+3f); // exact form: -0x1.59ba1ep+3, every op rounded: -0x1.59ba20p+3
    EXPECT_EQ(current.y, -0x1.53f458p+3f); // every op rounded: -0x1.53f456p+3
    EXPECT_EQ(current.z, 0x1.03435cp+3f);  // exact form: 0x1.03435ep+3
}

// MA 0x00150930 / 0x00151cf0 (ShouldRun): an MACorporal target runs the
// recoil while it fired this frame (+0x108 bit 1) a barrel whose bit
// (+0x10c) BarrelBits has.
TEST(SubObjModifiersB, RecoilRunsOnTheFiredBarrel) {
    game::test::registerUnits();
    MoeEntityLibrary lib;
    auto* corporal = makeAs<MACorporal>(lib, "MACorporal");
    Probe<MAModSubObjRotRecoil> rot;
    rot.join(lib);
    rot.setTarget(corporal);
    moe::PropertyBag bag;
    bag.set("BarrelBits", Variant::makeUInt32(0x1f8c));
    rot.loadProperties(bag);
    Probe<MAModSubObjPosRecoil> pos;
    pos.join(lib);
    pos.setTarget(corporal);
    pos.loadProperties(bag);

    corporal->setWeaponBits(0, ~0u, 3); // not fired
    EXPECT_FALSE(rot.shouldRun());
    EXPECT_FALSE(pos.shouldRun());
    corporal->setWeaponBits(2, 2, 3); // fired barrel 3 (bit 3 of 0x1f8c)
    EXPECT_TRUE(rot.shouldRun());
    EXPECT_TRUE(pos.shouldRun());
    corporal->setWeaponBits(2, 2, 4); // barrel 4: not in the bits
    EXPECT_FALSE(rot.shouldRun());
    corporal->setWeaponBits(2, 2, 35); // the index taken mod 32: barrel 3
    EXPECT_TRUE(pos.shouldRun());
    // Without a target, MAModSubObject's gate (enabled and no target: yes).
    Probe<MAModSubObjRotRecoil> lone;
    lone.join(lib);
    EXPECT_TRUE(lone.shouldRun());
    lone.setEnabled(false);
    EXPECT_FALSE(lone.shouldRun());
}

// MA 0x00150ec0 MAModSubObjPosRecoil::SnapOut and MA 0x001510c0 (Tick): the
// snap out along SnapTo normalized at SnapSpeed2 (x's step unrounded, y and z
// rounded) until -SnapTo . (current - target) <= 0, then the return.
TEST(SubObjModifiersB, PosRecoilSnapsOutAndReturns) {
    setGameTime(1000);
    step33();
    SceneNode node;
    node.setPosition(Vec3{1.0f, 2.0f, 3.0f});
    MoeEntityLibrary lib;
    PosRecoilProbe m;
    m.join(lib);
    m.bindTo(&node);
    m.setup(Vec3{0.3f, -0.4f, 1.2f}, false, false);
    ASSERT_TRUE(m.activate());
    EXPECT_EQ(m.rest(), (Vec3{1.0f, 2.0f, 3.0f}));
    EXPECT_EQ(m.current(), m.rest());
    m.setEnabled(false); // MAModSubObject's gate says no
    m.setTriggered();
    m.update(33);
    EXPECT_EQ(m.current(), (Vec3{0x1.07cc54p+0f, 0x1.f59a3ap+0f, 0x1.8f98a8p+1f}));
    EXPECT_EQ(node.position(), m.current());
    EXPECT_TRUE(m.triggered());
    int frames = 1;
    while (m.triggered() && frames < 40) {
        m.update(33);
        ++frames;
    }
    EXPECT_EQ(frames, 10);
    EXPECT_TRUE(m.recoiling());
    const Vec3 target{0x1.4cccccp+0f, 0x1.99999ap+0f, 0x1.0cccccp+2f};
    EXPECT_EQ(m.current(), target);
    // Back: the gate still says no, so the node returns and stops at the rest.
    while (m.recoiling() && frames < 80) {
        m.update(33);
        ++frames;
    }
    EXPECT_FALSE(m.recoiling());
    EXPECT_EQ(m.current(), m.rest());
    EXPECT_EQ(node.position(), m.rest());

    // SnapInstant2 / SnapInstant1: at once.
    m.setup(Vec3{0.0f, 0.0f, 2.0f}, true, true);
    m.setTriggered();
    m.update(33);
    EXPECT_EQ(m.current(), (Vec3{1.0f, 2.0f, 5.0f}));
    EXPECT_TRUE(m.recoiling());
    m.update(33);
    EXPECT_EQ(m.current(), m.rest());
    EXPECT_FALSE(m.recoiling());
}

// MA 0x00151ac0 (Reset: the node's Euler angles), MA 0x00151db0 (Update:
// triggered), MA 0x00152b10 (SnapOut), MA 0x001529d0 (ApplyAngles: the
// enabled axes from degrees) and MA 0x00152ca0 (Tick: the return).
TEST(SubObjModifiersB, RotRecoilSnapsTheAnglesAndReturns) {
    setGameTime(2000);
    step33();
    SceneNode node;
    Transform start;
    start.setEuler(0.25f, 0.0f, 0.0f);
    node.setRotation(start);
    MoeEntityLibrary lib;
    RotRecoilProbe m;
    m.join(lib);
    m.bindTo(&node);
    m.setup(Vec3{10.0f, 45.0f, 0.0f}, false, true, false);
    ASSERT_TRUE(m.activate());
    EXPECT_EQ(m.rest(), (Vec3{0.25f, 0.0f, 0.0f}));
    EXPECT_EQ(m.current(), m.rest());

    // In the time window the modifier is triggered; the next tick snaps.
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_TRUE(m.triggered());
    m.setEnabled(false);
    m.update(33);
    EXPECT_FALSE(m.triggered());
    EXPECT_TRUE(m.recoiling());
    EXPECT_EQ(m.current(), (Vec3{10.0f, 45.0f, 0.0f}));
    float yaw = 0.0f;
    float pitch = 0.0f;
    float roll = 0.0f;
    node.rotation().getEuler(&yaw, &pitch, &roll);
    EXPECT_EQ(yaw, 0.25f); // EnableX off: the node's own angle
    EXPECT_EQ(pitch, static_cast<float>(45.0 * double(MAModSubObjRotRecoil::kDegToRad)));
    EXPECT_EQ(roll, 0.0f);

    // The return eases at SnapSpeed (4) towards the rest and snaps there.
    m.update(33);
    Vec3 expect{10.0f, 45.0f, 0.0f};
    step33();
    MAModSubObjRecoil::easeToward(expect, Vec3{0.25f, 0.0f, 0.0f}, 4.0f);
    EXPECT_EQ(m.current(), expect);
    int frames = 0;
    while (m.recoiling() && frames < 200) {
        m.update(33);
        ++frames;
    }
    EXPECT_FALSE(m.recoiling());
    EXPECT_EQ(m.current(), m.rest());
}

// MA 0x001509a0 and MA 0x00151db0 (Update): outside the time window the
// recoil is not triggered, and the answer is true in and out of the window.
TEST(SubObjModifiersB, RecoilUpdateAnswersTrue) {
    setGameTime(3000);
    step33();
    SceneNode node;
    MoeEntityLibrary lib;
    PosRecoilProbe pos;
    pos.join(lib);
    pos.bindTo(&node);
    RotRecoilProbe rot;
    rot.join(lib);
    rot.bindTo(&node);
    for (MAModSubObject* m : {static_cast<MAModSubObject*>(&pos), static_cast<MAModSubObject*>(&rot)}) {
        m->setTimingFlags(MoeEntityModifier::kUseStartTime);
        m->setStartTime(100000);
        ASSERT_TRUE(m->activate());
        EXPECT_TRUE(m->isActiveNow());
    }
    EXPECT_FALSE(pos.triggered());
    EXPECT_FALSE(rot.triggered());
    for (MAModSubObject* m : {static_cast<MAModSubObject*>(&pos), static_cast<MAModSubObject*>(&rot)}) {
        m->setStartTime(0);
        ASSERT_TRUE(m->activate());
        EXPECT_TRUE(m->isActiveNow());
    }
    EXPECT_TRUE(pos.triggered());
    EXPECT_TRUE(rot.triggered());
}

// MA 0x00153f70 (Update: snap to SnapTo), MA 0x00153e30 (Tick: ease back to
// +0xec, the parent's origin, within 0.0872665) and MA 0x00153ae0 (Reset).
TEST(SubObjModifiersB, PosSnapSnapsAndEasesBackToTheOrigin) {
    setGameTime(3000);
    step33();
    SceneNode node;
    node.setPosition(Vec3{0.5f, 0.5f, 0.5f});
    MoeEntityLibrary lib;
    Probe<MAModSubObjPosSnap> m;
    m.join(lib);
    m.bindTo(&node);
    moe::PropertyBag bag;
    bag.set("SnapTo", Variant::makeVec3(Vec3{0.0f, 2.0f, 0.0f}));
    bag.set("SnapSpeed", Variant::makeFloat(20.0f));
    m.loadProperties(bag);
    ASSERT_TRUE(m.activate());
    EXPECT_EQ(m.current(), (Vec3{0.5f, 0.5f, 0.5f}));
    EXPECT_EQ(m.home(), (Vec3{}));
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_TRUE(m.snapped());
    EXPECT_EQ(node.position(), (Vec3{0.0f, 2.0f, 0.0f}));
    m.setEnabled(false);
    int frames = 0;
    while (m.snapped() && frames < 100) {
        m.update(33);
        ++frames;
    }
    EXPECT_FALSE(m.snapped());
    EXPECT_EQ(node.position(), (Vec3{}));
}

// MA 0x00154760 (Reset), MA 0x00154c50 MAModMechHeatSink::Update: a target
// that is no 'Mech glows at Test Heat Percent: scale 0.3 * MaxScalingFactor,
// each channel min + ftol((max - min) * 0.3f); the pulse steps from 0 at
// HeatScalingRate and flips at its ends. The shader is unit G23's
// ModifierShaderA.
TEST(SubObjModifiersB, HeatSinkGlowsAtTheTestHeat) {
    setGameTime(5000);
    step33();
    SceneNode node;
    MoeEntityLibrary lib;
    Probe<MAModMechHeatSink> m;
    m.join(lib);
    m.bindTo(&node);
    ASSERT_TRUE(m.activate());
    EXPECT_TRUE(m.resetPending());
    EXPECT_NE(m.shader(), nullptr) << "a ModifierShaderA (MA 0x00194750)";
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_FALSE(m.resetPending());
    EXPECT_TRUE(m.bound());
    EXPECT_EQ(m.heatScale(), 0.3f);
    EXPECT_EQ(m.color()[2], 0xe0);
    EXPECT_EQ(m.color()[1], 0x4f); // 0x70 + ftol(-112 * 0.3f) = 0x70 - 33
    EXPECT_EQ(m.color()[0], 0x00);
    // StepClamp(0 + 0.033 * 0.5 * 1) is above the maximum 0: 0, sign -1.
    EXPECT_EQ(m.pulse(), 0.0f);
    EXPECT_EQ(m.pulseSign(), -1.0f);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(m.pulse(), -0x1.0e5604p-6f);
    // Without a node the answer is false; outside the window it unbinds.
    Probe<MAModMechHeatSink> lone;
    lone.join(lib);
    EXPECT_FALSE(lone.isActiveNow());
    m.setTimingFlags(MoeEntityModifier::kUseStartTime);
    m.setStartTime(100000);
    ASSERT_TRUE(m.activate());
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_FALSE(m.bound());
}

// MA 0x001562a0 (Reset: the original factor becomes the maximum) and MA
// 0x00156a10 MAModSubObjectAlphaFalloff::Update: the factor waits for
// ChangeScalingStartTime, then steps between Min and Max, ping-pong flipping
// the sign and a loop restarting at the original.
TEST(SubObjModifiersB, AlphaFalloffAnimatesItsScalingFactor) {
    setGameTime(6000);
    step33();
    SceneNode node;
    MoeEntityLibrary lib;
    Probe<MAModSubObjectAlphaFalloff> m;
    m.join(lib);
    m.bindTo(&node);
    moe::PropertyBag bag;
    bag.set("MaxScalingFactor", Variant::makeFloat(1.0f));
    bag.set("MinScalingFactor", Variant::makeFloat(0.0f));
    bag.set("ScalingDelta", Variant::makeFloat(10.0f));
    bag.set("CurrentScaleDeltaSign", Variant::makeFloat(-1.0f));
    bag.set("ChangeScalingStartTime", Variant::makeUInt32(100));
    bag.set("ScalingPingPong", Variant::makeInt32(1));
    m.loadProperties(bag);
    ASSERT_TRUE(m.activate());
    EXPECT_EQ(m.origScalingFactor(), 1.0f);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_TRUE(m.bound());
    const std::uint32_t start = gameTimer().gameTimeMs() + 100;
    EXPECT_EQ(m.changeTime(), start);
    EXPECT_EQ(m.currentScalingFactor(), 1.0f); // not yet
    setGameTime(start - 33);
    step33();
    ASSERT_EQ(gameTimer().gameTimeMs(), start);
    EXPECT_TRUE(m.isActiveNow());
    // 1 + 0.033 * 10 * -1, rounded.
    EXPECT_EQ(m.currentScalingFactor(), static_cast<float>(0.033 * 10.0 * -1.0 + 1.0));
    for (int i = 0; i < 3; ++i)
        m.isActiveNow();
    // 1 - 4 * 0.33 is below 0: clamped to 0, the sign flips.
    EXPECT_EQ(m.currentScalingFactor(), 0.0f);
    EXPECT_EQ(m.scaleDeltaSign(), 1.0f);
    // Without ping-pong a loop restarts at the original.
    moe::PropertyBag loop;
    loop.set("ScalingPingPong", Variant::makeInt32(0));
    loop.set("ScalingLoop", Variant::makeInt32(1));
    m.loadProperties(loop);
    for (int i = 0; i < 4; ++i)
        m.isActiveNow();
    EXPECT_EQ(m.currentScalingFactor(), 1.0f);
}

// MA 0x00156830 MAModSubObjectAlphaFalloff::BindShaderToMeshes: each mesh
// takes the shader; without a scene manager or an environment the global and
// directional colours are 0, so each of B, G, R is clamp(diffuse - 128).
// MA 0x00154b80 MAModMechHeatSink::BindShaderToMeshes takes the diffuse
// colour as it is.
TEST(SubObjModifiersB, BindShaderToMeshes) {
    auto* object = new Object3D(nullptr);
    auto* mesh = new IndexedTriangleListMesh(nullptr);
    mesh->addRef();
    DiffuseMaterial material({0x10, 0x90, 0xff, 0x40});
    mesh->setMaterial(&material);
    ASSERT_TRUE(object->addMesh(mesh, true));
    auto* shader = new VertexShaderRef();
    shader->addRef();

    Probe<MAModSubObjectAlphaFalloff> falloff;
    falloff.bindShaderToMeshes(object, shader);
    VertexShaderRef* bound = nullptr;
    ASSERT_TRUE(mesh->vertexShader(&bound));
    EXPECT_EQ(bound, shader);
    if (bound)
        bound->release();
    EXPECT_EQ(falloff.color()[0], 0x00); // 0x10 - 128 clamped
    EXPECT_EQ(falloff.color()[1], 0x10); // 0x90 - 128
    EXPECT_EQ(falloff.color()[2], 0x7f); // 0xff - 128
    EXPECT_EQ(falloff.color()[3], 0x00); // kept

    Probe<MAModMechHeatSink> heat;
    heat.bindShaderToMeshes(object, shader);
    EXPECT_EQ(heat.color(), (std::array<std::uint8_t, 4>{0x10, 0x90, 0xff, 0x40}));

    mesh->setVertexShader(nullptr);
    mesh->setMaterial(nullptr);
    object->destroyTree();
    shader->release();
}
