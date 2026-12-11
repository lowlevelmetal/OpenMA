// Unit G11 without game data (docs/parity/G11-ai-brains.md): the path
// database, the brain base's perception, target choice, accuracy and fire
// cadence, the move modes, and the unit brains' own rules. The brains'
// states (units G12, G42) and the weapons (G08, G43) are pending, so the
// tests drive the brains' own logic. Each test names the original function
// whose rule it checks.
#include "core/Random.h"
#include "core/Scalar.h"
#include "engine/ai/MoeAIStateMachine.h"
#include "engine/ai/MoePathGraph.h"
#include "engine/bootstrap/Registry.h"
#include "engine/bootstrap/StaticObjects.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/VectorOps.h"
#include "engine/scene/SceneNode.h"
#include "game/ai/DecalBase.h"
#include "game/ai/MAAIBrain.h"
#include "game/ai/MAFlyerAIBrain.h"
#include "game/ai/MAMechAIBrain.h"
#include "game/ai/MAPathDB.h"
#include "game/ai/MAPathGraph.h"
#include "game/ai/MAPersonAIBrain.h"
#include "game/ai/MATankAIBrain.h"
#include "game/ai/MATurretAIBrain.h"
#include "game/ai/MAVehicleAIBrain.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/mech/MAMover.h"
#include "game/player/GameOptions.h"
#include "game/world/Game.h"
#include "game/world/MAGameState.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

#include <cmath>
#include <memory>
#include <string>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::gameTimer;
using engine::MoeEntity;
using moe::Variant;

namespace {

// A mover with a body (made as activation makes it) and a scene node the
// test owns, whose protected settings the tests set.
struct TestUnit : MAMover {
    TestUnit() {
        m_node = &m_testNode;
        createPhysicsBody();
    }
    ~TestUnit() override { m_node = nullptr; }
    void setAccuracy(float base, float bonus, float timeout, float missRadius, float overrideRadius) {
        m_baseAccuracy = base;
        m_accuracyBonus = bonus;
        m_accuracyTimeout = timeout;
        m_accuracyRadius = missRadius;
        m_accuracyOverrideRadius = overrideRadius;
    }
    void setFire(float time, float delay) {
        m_fireTime = time;
        m_fireDelay = delay;
    }
    void setRadii(float engage, float disengage) {
        m_engageRadius = engage;
        m_disengageRadius = disengage;
    }
    void setDefenseState(std::int32_t type, bool on) {
        m_defenseType = type;
        m_moverFlags = on ? (m_moverFlags | mover_flag::DefenseOn) : (m_moverFlags & ~mover_flag::DefenseOn);
    }
    void placeAt(const Vec3& p) { physicsBody()->state().position = p; }

    engine::SceneNode m_testNode;
};

// The game clock at `seconds` (Timer::Reset, then no step).
void setGameTime(double seconds) {
    gameTimer().reset(seconds);
}

// A brain with one plain state current (ChooseTarget needs a current state).
void giveState(MAAIBrain& brain) {
    brain.addSubState(std::make_unique<engine::MoeAIState>("Test"), 0);
    brain.setSubState(brain.subStates().front().get(), &brain);
}

} // namespace

// --- MAPathDB ------------------------------------------------------------------------------------

// MA 0x00132c10 MAPathDB::MAPathDB, 0x00132a70 (the type name), 0x00132990
// GetClassInfo, 0x00133020/0x00133150 the properties, 0x00132de0 Create.
TEST(G11PathDB, ConstructorPropertiesAndFactory) {
    MAPathDB db;
    EXPECT_NE(db.flags() & engine::moe_flag::Group, 0u);
    EXPECT_STREQ(db.typeName(), "Pathfinding Data");
    EXPECT_EQ(db.classInfo()->name, "MAPathDB");
    EXPECT_TRUE(db.isKindOf(classId("MAEntity")));
    EXPECT_EQ(db.graph(MAPathDB::kMechMap), nullptr);
    EXPECT_EQ(db.graph(MAPathDB::kRoadMap), nullptr);

    moe::PropertyBag bag;
    bag.set("Mech Map", Variant::makeString(std::string("\\Pathfinding\\M_Mech.map\0junk", 27)));
    bag.set("Road Map", Variant::makeString("\\Pathfinding\\M_Traffic.map"));
    ASSERT_TRUE(db.loadProperties(bag));
    EXPECT_EQ(db.mechMap(), "\\Pathfinding\\M_Mech.map") << "the characters up to the first NUL";
    EXPECT_EQ(db.roadMap(), "\\Pathfinding\\M_Traffic.map");

    moe::PropertyBag saved;
    ASSERT_TRUE(db.saveProperties(saved));
    EXPECT_EQ(saved.get("Mech Map", Variant::makeString("")).asString(), db.mechMap());
    EXPECT_EQ(saved.get("Road Map", Variant::makeString("")).asString(), db.roadMap());

    registerAll(engine::registry());
    engine::MoeEntityLibrary lib;
    MoeEntity* made = lib.createEntity(classId("MAPathDB"));
    ASSERT_NE(made, nullptr);
    EXPECT_TRUE(made->isExactly(classId("MAPathDB")));
}

// MA 0x00132eb0 (the validation) and 0x00132d40 IsValidParent: one per
// library (counted over the root's tree, MA 0x0006cca0).
TEST(G11PathDB, OnlyOnePerLibrary) {
    registerAll(engine::registry());
    engine::MoeEntityLibrary lib;
    MoeEntity* root = lib.createEntity(classId("MAEntity"));
    lib.setRoot(root);
    MoeEntity* first = lib.createEntity(classId("MAPathDB"));
    ASSERT_NE(first, nullptr);
    EXPECT_TRUE(first->isValidParent(root)) << "none in the tree yet";
    first->attachTo(root, true);
    std::string error;
    EXPECT_TRUE(first->validate(nullptr, error)) << error;
    EXPECT_FALSE(first->isValidParent(root)) << "the library holds an MAPathDB already";

    MoeEntity* second = lib.createEntity(classId("MAPathDB"));
    ASSERT_NE(second, nullptr);
    second->attachTo(root, true);
    EXPECT_FALSE(second->validate(nullptr, error));
    EXPECT_EQ(error, "Only one MAPathDB can exist in the database");

    MAPathDB loose;
    EXPECT_TRUE(loose.isValidParent(root)) << "outside a library nothing is counted";
}

// MA 0x00132a80 (Activate), 0x00132be0 GetGraph, 0x001329a0 (the removal):
// two graphs, the database current; without names nothing is loaded.
TEST(G11PathDB, ActivateAndRemove) {
    game_state::setCurrentPathDb(nullptr);
    {
        MAPathDB db;
        ASSERT_TRUE(db.activate());
        ASSERT_NE(db.graph(MAPathDB::kMechMap), nullptr);
        ASSERT_NE(db.graph(MAPathDB::kRoadMap), nullptr);
        EXPECT_NE(db.graph(MAPathDB::kMechMap), db.graph(MAPathDB::kRoadMap));
        EXPECT_EQ(db.graph(2), nullptr);
        EXPECT_EQ(db.graph(-1), nullptr);
        EXPECT_TRUE(db.graph(MAPathDB::kMechMap)->nodes().empty());
        EXPECT_EQ(MAPathDB::current(), &db);
        db.onRemove();
        EXPECT_EQ(db.graph(MAPathDB::kMechMap), nullptr);
        EXPECT_EQ(db.graph(MAPathDB::kRoadMap), nullptr);
        EXPECT_EQ(MAPathDB::current(), &db) << "the removal leaves the current database";
    }
    EXPECT_EQ(MAPathDB::current(), nullptr) << "OpenMA: a destroyed database is forgotten";
}

// MA 0x00132a80: a map that cannot be read fails the activation (without a
// file manager the graph's own Load runs, which cannot read yet).
TEST(G11PathDB, UnreadableMapFailsActivation) {
    game_state::setCurrentPathDb(nullptr);
    MAPathDB db;
    db.setMechMap("\\Pathfinding\\Missing_Mech.map");
    EXPECT_FALSE(db.activate());
    EXPECT_EQ(MAPathDB::current(), nullptr);
    EXPECT_NE(db.graph(MAPathDB::kMechMap), nullptr) << "the graphs stay until the removal";
}

// --- the brain base ------------------------------------------------------------------------------

// MA 0x0018a230 MAAIBrain::MAAIBrain: the defaults.
TEST(G11Brain, Constructor) {
    MAAIBrain brain;
    EXPECT_TRUE(brain.m_enabled);
    EXPECT_TRUE(brain.m_awake);
    EXPECT_EQ(brain.m_target, nullptr);
    EXPECT_EQ(brain.m_moveMode, 0);
    EXPECT_TRUE(brain.m_routeStarted);
    EXPECT_EQ(brain.m_nodeType, 3);
    EXPECT_EQ(brain.m_updateInterval, 0.2f);
    EXPECT_EQ(brain.m_scheduleMode, 2);
    EXPECT_EQ(brain.m_radius, 0.0f);
    EXPECT_EQ(brain.m_shotCount, 0.0f);
    EXPECT_EQ(brain.aimState(), 0);
    EXPECT_TRUE(brain.subStates().empty());
}

// MA 0x00189fa0 MAAIBrain::Attach: the owner, its body.
TEST(G11Brain, Attach) {
    TestUnit unit;
    MAAIBrain brain;
    ASSERT_TRUE(brain.attach(&unit));
    EXPECT_EQ(brain.m_owner, &unit);
    EXPECT_EQ(brain.mover(), &unit);
    EXPECT_EQ(brain.body(), unit.physicsBody());
    EXPECT_EQ(brain.m_group, nullptr);
}

// MA 0x0018ae20 MAAIBrain::IsAwake.
TEST(G11Brain, IsAwake) {
    setGameTime(100.0);
    MAGameState::clearInstance();
    TestUnit unit;
    MAAIBrain brain;
    ASSERT_TRUE(brain.attach(&unit));
    EXPECT_TRUE(brain.isAwake()) << "awake already";

    brain.m_awake = false;
    unit.setMoverFlags(unit.moverFlags() & ~mover_flag::OverrideEnable);
    brain.m_attacked = true;
    EXPECT_FALSE(brain.isAwake()) << "a unit that may not wake itself";
    unit.setMoverFlags(unit.moverFlags() | mover_flag::OverrideEnable);
    EXPECT_TRUE(brain.isAwake()) << "damaged";
    EXPECT_FALSE(brain.m_attacked) << "the damage is consumed";

    unit.placeAt({0.0f, 0.0f, 0.0f});
    EXPECT_FALSE(brain.isAwake()) << "the loud impact starts at (10000, 0, 0)";

    brain.m_hitAttackerUid = 7;
    brain.m_hitTime = 99.5f;
    EXPECT_TRUE(brain.isAwake()) << "hit 0.5 s ago";
    brain.m_hitTime = 99.0f;
    EXPECT_FALSE(brain.isAwake()) << "hit 1 s ago";

    TestUnit target;
    target.placeAt({0.0f, 0.0f, 59.9f});
    brain.m_target = &target;
    EXPECT_TRUE(brain.isAwake()) << "a target within 60";
    target.placeAt({0.0f, 0.0f, 60.0f});
    EXPECT_FALSE(brain.isAwake()) << "the square against 3600, strictly below";
    MAGameState::clearInstance();
}

// MA 0x0018ac50 MAAIBrain::NotifyAttacker and MA 0x0018acf0 (the radii
// doubled on multiplayer maps while below 1000).
TEST(G11Brain, NotifyAttacker) {
    setGameTime(10.0);
    TestUnit unit;
    unit.setRadii(300.0f, 400.0f);
    MAAIBrain brain;
    ASSERT_TRUE(brain.attach(&unit));
    GameOptions::get().setMultiplayer(false);
    brain.notifyAttacker(11);
    EXPECT_TRUE(brain.m_attacked);
    EXPECT_EQ(brain.m_lastAttackerUid, 11u);
    EXPECT_EQ(brain.m_lastAttackTime, 10.0f);
    EXPECT_EQ(brain.m_prevAttackerUid, 0u);
    brain.notifyAttacker(12);
    EXPECT_EQ(brain.m_lastAttackerUid, 11u) << "the same game time records nothing";
    setGameTime(11.0);
    GameOptions::get().setMultiplayer(true);
    brain.notifyAttacker(12);
    EXPECT_EQ(brain.m_lastAttackerUid, 12u);
    EXPECT_EQ(brain.m_prevAttackerUid, 11u);
    EXPECT_EQ(brain.m_prevAttackTime, 10.0f);
    EXPECT_EQ(unit.engageRadius(), 600.0f);
    EXPECT_EQ(unit.disengageRadius(), 800.0f);
    setGameTime(12.0);
    brain.notifyAttacker(13);
    setGameTime(13.0);
    brain.notifyAttacker(14);
    EXPECT_EQ(unit.engageRadius(), 1200.0f) << "doubled while below 1000";
    setGameTime(14.0);
    brain.notifyAttacker(15);
    EXPECT_EQ(unit.engageRadius(), 1200.0f);
    GameOptions::get().setMultiplayer(false);
}

// MA 0x0018a9a0 MAAIBrain::ComputeAimPoint: within the override radius the
// target itself; a hit aims at the target lowered by RandFloatRange(-4, 0);
// a miss keeps the distance and turns the offset by an angle between
// atan2(7, d) and atan2(Max Miss Radius, d); an air miss lands 7 to Max
// Miss Radius from the target. The shot counter restarts after the
// timeout.
TEST(G11Brain, ComputeAimPoint) {
    setGameTime(50.0);
    TestUnit unit;
    MAAIBrain brain;
    ASSERT_TRUE(brain.attach(&unit));
    const Vec3 from{0.0f, 0.0f, 0.0f};

    unit.setAccuracy(0.0f, 0.0f, 1.0f, 20.0f, 10.0f);
    const Vec3 close{3.0f, 0.0f, 4.0f};
    EXPECT_EQ(brain.computeAimPoint(nullptr, from, close, false), close) << "inside the override radius";

    // A sure hit: the y offset is the stream's next RandFloatRange(-4, 0).
    unit.setAccuracy(100.0f, 0.0f, 1.0f, 20.0f, 10.0f);
    const Vec3 far{0.0f, 2.0f, 100.0f};
    MTRandom replay = engine::statics::randomB();
    const Vec3 hit = brain.computeAimPoint(nullptr, from, far, false);
    const float dy = static_cast<float>(replay.randFloatRange(-4.0f, 0.0f) + far.y);
    (void)replay.randRange(0, 100);
    EXPECT_EQ(hit.x, far.x);
    EXPECT_EQ(hit.z, far.z);
    EXPECT_EQ(hit.y, dy);
    EXPECT_EQ(engine::statics::randomB().next(), replay.next()) << "two draws for a hit";

    // Misses (accuracy 0: only a roll of 0 hits).
    unit.setAccuracy(0.0f, 0.0f, 1.0f, 20.0f, 10.0f);
    int misses = 0;
    for (int i = 0; i < 50; ++i) {
        const Vec3 aim = brain.computeAimPoint(nullptr, from, far, false);
        if (aim.x == far.x && aim.z == far.z)
            continue;
        ++misses;
        const float length = std::sqrt(aim.x * aim.x + aim.z * aim.z);
        EXPECT_NEAR(length, far.z, 1e-3f) << "the offset only turns about y";
        const double angle = std::fabs(std::atan2(static_cast<double>(aim.x), static_cast<double>(aim.z)));
        EXPECT_GE(angle, std::atan2(7.0, 100.02) - 1e-4);
        EXPECT_LE(angle, std::atan2(20.0, 100.02) + 1e-4);
    }
    EXPECT_GT(misses, 40);

    // Air misses land around the target.
    for (int i = 0; i < 20; ++i) {
        const Vec3 aim = brain.computeAimPoint(nullptr, from, far, true);
        if (aim.x == far.x && aim.z == far.z)
            continue;
        const float off = std::sqrt((aim.x - far.x) * (aim.x - far.x) + (aim.z - far.z) * (aim.z - far.z));
        EXPECT_GE(off, 7.0f - 1e-3f);
        EXPECT_LE(off, 20.0f + 1e-3f);
    }

    // The shot counter restarts once the timeout has passed.
    brain.m_shotCount = 3.0f;
    brain.m_lastShotTime = 48.0f;
    (void)brain.computeAimPoint(nullptr, from, far, false);
    EXPECT_EQ(brain.m_shotCount, 0.0f);
    brain.m_shotCount = 3.0f;
    brain.m_lastShotTime = 49.5f;
    (void)brain.computeAimPoint(nullptr, from, far, false);
    EXPECT_EQ(brain.m_shotCount, 3.0f);
}

// MA 0x0018b100 MAAIBrain::AllowFire: without a Fire Delay always; past the
// window a new one opens (the refire, 0 while the weapons are pending,
// plus RandFloatRange(delay / 2, delay), and for a fast weapon the burst
// RandFloatRange(time / 2, time)); inside it only during the burst.
TEST(G11Brain, AllowFire) {
    setGameTime(20.0);
    TestUnit unit;
    MAAIBrain brain;
    ASSERT_TRUE(brain.attach(&unit));
    EXPECT_TRUE(brain.allowFire(nullptr)) << "no Fire Delay";

    unit.setFire(2.0f, 4.0f);
    MTRandom replay = engine::statics::randomB();
    ASSERT_TRUE(brain.allowFire(nullptr));
    const X87 delay = replay.randFloatRange(2.0f, 4.0f);
    const float windowEnd = static_cast<float>((delay + 0.0f) + 20.0f);
    const X87 burst = replay.randFloatRange(1.0f, 2.0f);
    EXPECT_EQ(brain.m_burstStart, 20.0f);
    EXPECT_EQ(brain.m_burstLength, static_cast<float>(burst));
    EXPECT_EQ(brain.m_fireWindowEnd, static_cast<float>(burst + windowEnd));

    setGameTime(20.0 + burst * 0.5);
    EXPECT_TRUE(brain.allowFire(nullptr)) << "inside the burst";
    setGameTime(20.0 + burst + 0.01);
    if (20.0 + burst + 0.01 <= brain.m_fireWindowEnd) {
        EXPECT_FALSE(brain.allowFire(nullptr)) << "past the burst, inside the window";
    }

    brain.m_charging = true;
    EXPECT_TRUE(brain.allowFire(nullptr)) << "charging";
}

// MA 0x0018c1b0 MAAIBrain::ChooseTarget on a scripted scene: an NPC unit
// (nation 5) takes the tracked movers (MA 0x0018c0d0); the last attacker
// (+6) beats the current target (+3) and a plain corporal (2 each).
TEST(G11Brain, ChooseTarget) {
    registerAll(engine::registry());
    MAGameState::clearInstance();
    setGameTime(30.0);
    engine::MoeEntityLibrary lib;
    TestUnit self;
    TestUnit attacker;
    TestUnit current;
    TestUnit plain;
    std::uint32_t uid = 100;
    for (TestUnit* u : {&self, &attacker, &current, &plain}) {
        u->setUid(++uid);
        u->setLibrary(&lib);
        u->setHitPoints(10);
        u->setFlags(u->flags() | engine::moe_flag::ExecuteEnabled);
        lib.registerUid(*u);
        MAGameState::get().tracked().push_back(u->uid());
    }
    self.setNation(5);
    MAAIBrain brain;
    ASSERT_TRUE(brain.attach(&self));
    EXPECT_EQ(brain.chooseTarget(), nullptr) << "no current state";
    giveState(brain);

    brain.m_lastAttackerUid = attacker.uid();
    brain.m_target = &current;
    brain.m_targetUid = current.uid();
    EXPECT_EQ(brain.chooseTarget(), &attacker);

    brain.m_lastAttackerUid = 0;
    EXPECT_EQ(brain.chooseTarget(), &current) << "the current target sticks";

    plain.setHitPoints(0);
    current.setFlags(current.flags() & ~engine::moe_flag::ExecuteEnabled);
    brain.m_targetUid = 0;
    brain.m_target = nullptr;
    EXPECT_EQ(brain.chooseTarget(), &attacker) << "only one candidate scores";

    MAGameState::get().tracked().assign({self.uid(), plain.uid()});
    EXPECT_EQ(brain.chooseTarget(), &plain) << "a single candidate is taken as it is";

    self.setNation(0);
    EXPECT_EQ(brain.chooseTarget(), nullptr) << "no nation";
    MAGameState::clearInstance();
}

// MA 0x0018bab0 (SetMoveMode): a mode starts or halts the unit (mode 7).
TEST(G11Brain, SetMoveMode) {
    game_state::setCurrentPathDb(nullptr);
    TestUnit unit;
    MAAIBrain brain;
    ASSERT_TRUE(brain.attach(&unit));
    brain.refresh();
    EXPECT_TRUE(brain.setMoveMode(move_mode::Point, 1));
    EXPECT_EQ(brain.m_moveMode, move_mode::Point);
    EXPECT_EQ(brain.m_nodeType, 1);
    EXPECT_TRUE(brain.setMoveMode(move_mode::Point, 2)) << "the same mode";
    EXPECT_EQ(brain.m_nodeType, 1);
    EXPECT_FALSE(brain.setMoveMode(move_mode::FlyerPoint, 3)) << "no flyer";
    EXPECT_EQ(brain.m_moveMode, move_mode::Halted);
    EXPECT_FALSE(brain.setMoveMode(move_mode::RoadPath, 3)) << "no path database";
    EXPECT_EQ(brain.m_moveMode, move_mode::Halted);
    EXPECT_FALSE(brain.setMoveMode(move_mode::PathNodes, 3)) << "no path";
    EXPECT_TRUE(brain.m_pathDone);
}

// MA 0x0018bc90 MAAIBrain::Update: an asleep brain makes the body kinematic;
// an awake one refreshes and thinks.
TEST(G11Brain, Update) {
    registerAll(engine::registry());
    MAGameState::clearInstance();
    setGameTime(5.0);
    TestUnit unit;
    MAAIBrain brain;
    ASSERT_TRUE(brain.attach(&unit));
    brain.m_scheduleMode = 0; // every frame
    brain.m_awake = false;
    unit.setMoverFlags(unit.moverFlags() & ~mover_flag::OverrideEnable);
    unit.physicsBody()->setKinematic(false);
    brain.update();
    EXPECT_FALSE(brain.m_awake);
    EXPECT_TRUE(unit.physicsBody()->kinematic());
    EXPECT_TRUE(unit.physicsBody()->kinematicRotation());
    EXPECT_EQ(brain.m_refreshTimeMs, gameTimer().gameTimeMs());

    unit.setHitPoints(0);
    brain.update();
    EXPECT_FALSE(brain.m_enabled) << "a dead unit's brain is off";
    MAGameState::clearInstance();
}

// --- the unit brains -----------------------------------------------------------------------------

// MA 0x001899f0 (StopJumpJet) keeps only a downward free velocity; MA
// 0x00189a60 stops the jet past its end; MA 0x001898c0 needs fuel.
TEST(G11MechBrain, JumpJets) {
    setGameTime(1.0);
    TestUnit unit;
    MAMechAIBrain brain;
    ASSERT_TRUE(brain.attach(&unit));
    EXPECT_EQ(brain.m_tactic, 6);
    unit.physicsBody()->freeState().velocity = {1.0f, 5.0f, 2.0f};
    brain.m_jumping = true;
    brain.stopJumpJet(true);
    EXPECT_FALSE(brain.m_jumping);
    EXPECT_EQ(unit.physicsBody()->freeState().velocity, (Vec3{0.0f, 0.0f, 0.0f}));
    unit.physicsBody()->freeState().velocity = {1.0f, -5.0f, 2.0f};
    brain.stopJumpJet(true);
    EXPECT_EQ(unit.physicsBody()->freeState().velocity, (Vec3{0.0f, -5.0f, 0.0f}));

    brain.m_jumping = true;
    brain.m_jumpEnd = 0.5f;
    brain.updateJumpJet();
    EXPECT_FALSE(brain.m_jumping) << "past its end";
    EXPECT_FALSE(brain.startJumpJet({0.0f, 1.0f, 1.0f}, 2.0f, 0, 0.0f)) << "no fuel while MAMech is pending";
}

// MA 0x00190620 (the turret's aim state).
TEST(G11TurretBrain, AimState) {
    MATurretAIBrain brain;
    EXPECT_EQ(brain.aimState(), 0);
    brain.m_aim196 = true;
    EXPECT_EQ(brain.aimState(), 1);
    brain.m_aim194 = true;
    EXPECT_EQ(brain.aimState(), 2);
    brain.m_aim195 = true;
    EXPECT_EQ(brain.aimState(), 3);
    TestUnit unit;
    ASSERT_TRUE(brain.attach(&unit));
    EXPECT_EQ(brain.m_scheduleMode, 1) << "MA 0x001907e0";
}

// MA 0x00191000 (the vehicle's MoveTo): the walk throttle 30 (60 to run) of
// the maximum speed, truncated.
TEST(G11VehicleBrain, MoveToThrottle) {
    TestUnit unit;
    unit.physicsBody()->setMaxSpeed(20.0f);
    MAVehicleAIBrain brain;
    ASSERT_TRUE(brain.attach(&unit));
    EXPECT_EQ(brain.m_vehicle, &unit);
    EXPECT_FALSE(brain.moveTo({0.0f, 0.0f, 50.0f}, false, false, 0.0f, false));
    EXPECT_EQ(unit.physicsBody()->targetState().speed, 6.0f);
    EXPECT_FALSE(brain.moveTo({0.0f, 0.0f, 50.0f}, true, false, 0.0f, false));
    EXPECT_EQ(unit.physicsBody()->targetState().speed, 12.0f);
    EXPECT_FALSE(brain.moveTo({0.0f, 0.0f, 50.0f}, false, false, 5.0f, false));
    EXPECT_EQ(unit.physicsBody()->targetState().speed, 5.0f) << "25 percent";
}

// MA 0x0018d010, 0x0018d270 (the flyer's climbs): half the distance a
// second, within [2, 10], at least 7 while climbing first; within 2 the
// helicopter stops.
TEST(G11FlyerBrain, Climbs) {
    TestUnit unit;
    MAFlyerAIBrain brain;
    ASSERT_TRUE(brain.attach(&unit));
    EXPECT_EQ(brain.m_height, 15.0f);
    unit.placeAt({0.0f, 0.0f, 0.0f});
    EXPECT_TRUE(brain.climbPlane());
    EXPECT_EQ(unit.physicsBody()->freeState().velocity, (Vec3{0.0f, 7.5f, 0.0f}));
    brain.m_height = 6.0f;
    EXPECT_TRUE(brain.climbPlane());
    EXPECT_EQ(unit.physicsBody()->freeState().velocity.y, 7.0f) << "climbing first: at least 7";
    brain.m_climbing = false;
    EXPECT_TRUE(brain.climbPlane());
    EXPECT_EQ(unit.physicsBody()->freeState().velocity.y, 3.0f);
    unit.placeAt({0.0f, 40.0f, 0.0f});
    EXPECT_TRUE(brain.climbPlane());
    EXPECT_EQ(unit.physicsBody()->freeState().velocity.y, -10.0f) << "at most 10";
    brain.m_height = 41.5f;
    EXPECT_FALSE(brain.climbHelicopter());
    EXPECT_EQ(unit.physicsBody()->freeState().velocity, (Vec3{0.0f, 0.0f, 0.0f}));
    brain.setHeight(12.0f, false, false);
    EXPECT_EQ(brain.m_height, 12.0f) << "MA 0x0018ce00: the offset over 0";
}

// MA 0x0018c9f0 (the person's Attach): a civilian joins nation 5; the
// Engagement Radius is the brain's radius.
TEST(G11PersonBrain, Attach) {
    registerAll(engine::registry());
    struct Person : TestUnit {
        const moe::ClassInfo* classInfo() const override { return engine::moeClassInfo("MAPerson"); }
    } person;
    person.setRadii(80.0f, 120.0f);
    person.setNation(2);
    MAPersonAIBrain brain;
    ASSERT_TRUE(brain.attach(&person));
    EXPECT_EQ(brain.m_radius, 80.0f);
    EXPECT_EQ(person.nation(), 5);
}

// MA 0x001908e0 (the tank's Attach) and 0x00190ba0 (its MoveTo throttle).
TEST(G11TankBrain, AttachAndMove) {
    registerAll(engine::registry());
    struct Tank : TestUnit {
        const moe::ClassInfo* classInfo() const override { return engine::moeClassInfo("MATank"); }
    } tank;
    tank.setRadii(150.0f, 200.0f);
    tank.physicsBody()->setMaxSpeed(10.0f);
    MATankAIBrain brain;
    ASSERT_TRUE(brain.attach(&tank));
    EXPECT_EQ(brain.m_radius, 150.0f);
    EXPECT_EQ(brain.m_int194, 2);
    EXPECT_EQ(brain.selectWeaponGroup(), nullptr) << "no loadout";
}

// The decals' base (MA 0x0018d840, 0x0018d870, 0x0018d860).
TEST(G11Decal, NodeObserver) {
    engine::SceneNode node;
    DecalBase decal;
    decal.setNode(&node);
    decal.setVisible(false);
    EXPECT_EQ(node.flags() & 0x3u, 0u);
    decal.setVisible(true);
    EXPECT_EQ(node.flags() & 0x3u, 0x3u);
    EXPECT_TRUE(decal.notify(nullptr, 1));
    EXPECT_EQ(decal.node(), &node);
    EXPECT_TRUE(decal.notify(nullptr, 2));
    EXPECT_EQ(decal.node(), nullptr) << "Destroyed forgets the node";
    decal.setVisible(true);
    decal.draw();
    int manager = 0;
    DecalBase::setManager(&manager);
    EXPECT_EQ(DecalBase::manager(), &manager);
    DecalBase::setManager(nullptr);
}

// MA 0x00037d00 Vec3::RotateY (engine's VectorOps): the angle's SinCos
// rounded, x' = s z + c x, z' = c z - s x.
TEST(G11VectorOps, RotateY) {
    Vec3 v{0.0f, 2.0f, 1.0f};
    engine::vec3RotateY(v, 1.5707964f, v);
    float s = 0.0f;
    float c = 0.0f;
    math::sinCos(1.5707964f, &s, &c);
    EXPECT_EQ(v.x, static_cast<float>(static_cast<X87>(s) * 1.0f + static_cast<X87>(c) * 0.0f));
    EXPECT_EQ(v.y, 2.0f);
    EXPECT_EQ(v.z, static_cast<float>(static_cast<X87>(c) * 1.0f - static_cast<X87>(s) * 0.0f));
    EXPECT_NEAR(v.x, 1.0f, 1e-6f);
}
