// Unit G28: the mission triggers without game data: the constructors'
// values, the properties, Fire and its messages, each condition class's
// Update on scripted entity positions, times and states, and the helpers
// (docs/parity/G28-triggers.md). Each test names the original function whose
// rule it checks. The calls into units not ported yet answer their neutral
// values (game/mission/triggers/G28Pending.h): every mission variable is 1,
// the game is not a network game, the statistics are 0.
#include "core/Scalar.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeEntityReference.h"
#include "engine/moe/MoeEntitySet.h"
#include "engine/moe/MoeMsg.h"
#include "engine/scene/SceneNode.h"
#include "engine/spatial/LQTSDS.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/entity/MACorporal.h"
#include "game/entity/MADummyObj.h"
#include "game/entity/MAEntity.h"
#include "game/mission/MissionState.h"
#include "game/mission/triggers/MAMsg.h"
#include "game/mission/triggers/MATrigger.h"
#include "game/mission/triggers/MATriggerDestroyed.h"
#include "game/mission/triggers/MATriggerGameTime.h"
#include "game/mission/triggers/MATriggerHeight.h"
#include "game/mission/triggers/MATriggerNationRadius.h"
#include "game/mission/triggers/MATriggerPoint.h"
#include "game/mission/triggers/MATriggerRadius.h"
#include "game/mission/triggers/MATriggerStatCompare.h"
#include "game/mission/triggers/MATriggerTimer.h"
#include "game/mission/triggers/TriggerHelpers.h"
#include "game/world/Game.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::MoeEntity;
using moe::Variant;

namespace {

// The process registry with every unit's factories, once.
void registerUnits() {
    static const bool registered = [] {
        registerAll(engine::registry());
        return true;
    }();
    (void)registered;
}

// An entity of the class made by the library (its factory), with a UID in
// the library's UID map.
MoeEntity* make(engine::MoeEntityLibrary& library, std::string_view className) {
    MoeEntity* e = library.createEntity(classId(className));
    e->setUid(library.allocateUid());
    library.registerUid(*e);
    return e;
}

template <class T>
T* makeAs(engine::MoeEntityLibrary& library, std::string_view className) {
    MoeEntity* e = make(library, className);
    EXPECT_TRUE(e->isExactly(classId(className))) << className;
    return static_cast<T*>(e);
}

// A corporal at a position (its physics info, as loaded from CorporalPos).
MACorporal* corporalAt(engine::MoeEntityLibrary& library, const Vec3& position, std::int32_t nation = 0) {
    auto* c = makeAs<MACorporal>(library, "MACorporal");
    moe::PropertyBag bag;
    bag.set("CorporalPos", Variant::makeVec3(position));
    EXPECT_TRUE(c->loadProperties(bag));
    c->setNation(nation);
    return c;
}

// A MoeEntityReference child of `parent` naming `target`.
void refer(engine::MoeEntityLibrary& library, MoeEntity& parent, const MoeEntity& target) {
    auto* ref = makeAs<engine::MoeEntityReference>(library, "MoeEntityReference");
    ref->setReferenceUid(target.uid());
    ref->attachTo(&parent, true);
}

// A set listing the entities.
engine::MoeEntitySet* setOf(engine::MoeEntityLibrary& library, const std::vector<MoeEntity*>& members) {
    auto* set = makeAs<engine::MoeEntitySet>(library, "MoeEntitySet");
    for (MoeEntity* m : members)
        set->members().push_back(m->uid());
    return set;
}

// A corporal that reports the class MAMech (MAMech, unit G05, has not
// landed), made by the test and entered in a library's UID map.
class FakeMech : public MACorporal {
public:
    FakeMech(engine::MoeEntityLibrary& library, const Vec3& position, std::int32_t nation) {
        setLibrary(&library);
        setUid(library.allocateUid());
        library.registerUid(*this);
        moe::PropertyBag bag;
        bag.set("CorporalPos", Variant::makeVec3(position));
        loadProperties(bag);
        setNation(nation);
    }
    const moe::ClassInfo* classInfo() const override { return engine::moeClassInfo("MAMech"); }
};

// The messages on the queue, taken off it: (type, receiver, sender).
struct QueuedMsg {
    std::int32_t type;
    engine::MoeMsgReceiver* receiver;
    engine::MoeMsgReceiver* sender;
};
std::vector<QueuedMsg> drainQueue() {
    std::vector<QueuedMsg> out;
    auto& queue = engine::MoeMsgQueue::get();
    while (!queue.empty()) {
        const engine::MoeMsg* m = queue.front();
        out.push_back({m->type(), m->receiver(), m->sender()});
        queue.popFront();
    }
    return out;
}

// A network game: the time limit and the time left of the World's net hook.
class FakeNet final : public NetGameHook {
public:
    std::int32_t limit = 0;
    std::int32_t left = 0;
    bool host = true;
    std::vector<MoeEntity*> relayed;
    bool isHost() override { return host; }
    bool trackEntity(MoeEntity*, std::uint32_t) override { return false; }
    void untrackEntity(MoeEntity*, std::uint32_t) override {}
    std::uint32_t sendWeaponTrigger(MoeEntity*, const void*, std::int32_t, std::uint32_t, float) override {
        return 0;
    }
    std::uint32_t sendDamage(MoeEntity*, MoeEntity*, std::int32_t, std::int32_t, std::int32_t) override {
        return 0;
    }
    std::uint32_t sendDestroyed(MoeEntity*, std::int32_t, std::int32_t, std::int32_t, std::int32_t,
                                std::int32_t) override {
        return 0;
    }
    std::uint32_t sendSpawnEffect(std::int32_t, std::int32_t, const Vec3&, std::uint32_t,
                                  std::uint32_t) override {
        return 0;
    }
    std::uint32_t slot9(std::uint32_t, std::int32_t) override { return 0; }
    std::uint32_t sendKill(MoeEntity*, std::uint16_t, MoeEntity*, std::uint16_t) override { return 0; }
    std::uint32_t announceIt(MoeEntity*, std::uint8_t) override { return 0; }
    std::uint32_t sendDefense(MoeEntity*, std::uint8_t) override { return 0; }
    std::uint32_t sendTriggerFired(MoeEntity* trigger) override {
        relayed.push_back(trigger);
        return 1;
    }
    std::int32_t slot15() override { return left; }
    std::int32_t timeLimitSeconds() override { return limit; }
    void slot18(MoeEntity*, bool) override {}
};

// Registry, World, clock, message queue and HUD time reset around each test.
class G28Triggers : public ::testing::Test {
protected:
    void SetUp() override {
        registerUnits();
        World::destroy();
        game_state::reset();
        engine::gameTimer().reset(0.0);
        engine::MoeMsgQueue::get().clear();
        MATriggerTimer::setHudTimeLeft(MATriggerTimer::kNoHudTime);
        MissionState::get().reset(); // MA 0x000fc440: every variable 1
    }
    void TearDown() override {
        setTriggerSpatialDatabaseForTests(nullptr);
        engine::MoeMsgQueue::get().clear();
        database.reset();
        nodes.clear();
        World::destroy();
        game_state::reset();
        engine::gameTimer().reset(0.0);
        MATriggerTimer::setHudTimeLeft(MATriggerTimer::kNoHudTime);
    }

    // A scene node owned by `owner`, filed at its position in a spatial
    // database the triggers query in the World's place (the World makes its
    // own only with a renderer).
    void file(MoeEntity& owner, const Vec3& position, float radius = 1.0f) {
        if (!database) {
            database = std::make_unique<engine::LQTSDS>(Vec3{0.0f, 0.0f, 0.0f}, 4096.0f, 8);
            setTriggerSpatialDatabaseForTests(database.get());
        }
        auto node = std::make_unique<engine::SceneNode>();
        node->setOwner(&owner);
        database->insert(node.get(), position, radius, 0);
        nodes.push_back(std::move(node));
    }

    engine::MoeEntityLibrary library;
    std::vector<std::unique_ptr<engine::SceneNode>> nodes;
    std::unique_ptr<engine::LQTSDS> database;
};

} // namespace

// --- MATrigger ------------------------------------------------------------------------------

// MA 0x00175d20 MATrigger::MATrigger: not fired, no auto reset, enabled,
// mission variable -1, state 0, no triggering entity, children not updated,
// flag 0x80 cleared over MoeEntity's 0x1a0.
TEST_F(G28Triggers, TriggerConstructor) {
    MATrigger t;
    EXPECT_FALSE(t.fired());
    EXPECT_FALSE(t.autoReset());
    EXPECT_TRUE(t.enabled());
    EXPECT_EQ(t.missionVariable(), -1);
    EXPECT_FALSE(t.variableState());
    EXPECT_EQ(t.triggeringEntityUid(), 0u);
    EXPECT_TRUE(t.targets().empty());
    EXPECT_FALSE(t.updatesChildren());
    EXPECT_EQ(t.flags(), engine::moe_flag::ConstructorDefault & ~engine::moe_flag::Templated);
    EXPECT_STREQ(t.typeName(), "Trigger (Generic)");
    EXPECT_EQ(t.classInfo()->name, "MATrigger");
}

// MA 0x00175950 MATrigger::IsIdle, MA 0x001759a0 SetEnabled.
TEST_F(G28Triggers, IdleAndEnabled) {
    MATrigger t;
    EXPECT_FALSE(t.isIdle());
    t.setEnabled(false);
    EXPECT_TRUE(t.isIdle());
    t.setEnabled(true);
    t.setFired(true);
    EXPECT_TRUE(t.isIdle());
}

// MA 0x00175ff0 / 0x00176340 MATrigger::Save/LoadProperties: five int32 keys;
// a missing key keeps the field.
TEST_F(G28Triggers, TriggerProperties) {
    MATrigger t;
    moe::PropertyBag bag;
    bag.set("TriggerAutoReset", Variant::makeInt32(1));
    bag.set("MissionVariable", Variant::makeInt32(7));
    bag.set("VariableState", Variant::makeInt32(2));
    ASSERT_TRUE(t.loadProperties(bag));
    EXPECT_TRUE(t.autoReset());
    EXPECT_TRUE(t.enabled()) << "kept";
    EXPECT_EQ(t.missionVariable(), 7);
    EXPECT_TRUE(t.variableState());
    moe::PropertyBag out;
    ASSERT_TRUE(t.saveProperties(out));
    EXPECT_EQ(out.get("TriggerFired", Variant()).asInt32(), 0);
    EXPECT_EQ(out.get("TriggerAutoReset", Variant()).asInt32(), 1);
    EXPECT_EQ(out.get("TriggerEnabled", Variant()).asInt32(), 1);
    EXPECT_EQ(out.get("MissionVariable", Variant()).asInt32(), 7);
    EXPECT_EQ(out.get("VariableState", Variant()).asInt32(), 1);
}

// MA 0x00175c10 MATrigger::Fire: fired unless Auto Reset; a fired trigger
// does not fire again unless forced; a mission variable in 1..29 that is not
// the required state holds it back (the variables read 1 until G27 lands);
// 0 and 30 are no variables.
TEST_F(G28Triggers, FireGates) {
    MATrigger t;
    t.fire(false);
    EXPECT_TRUE(t.fired());

    MATrigger reset;
    reset.setAutoReset(true);
    reset.fire(false);
    EXPECT_FALSE(reset.fired());

    MATrigger gated;
    gated.setMissionVariable(5);
    gated.setVariableState(false);
    gated.fire(false);
    EXPECT_FALSE(gated.fired()) << "variable 5 is 1, the state 0";
    gated.fire(true);
    EXPECT_TRUE(gated.fired()) << "forced";

    MATrigger open;
    open.setMissionVariable(5);
    open.setVariableState(true);
    open.fire(false);
    EXPECT_TRUE(open.fired());

    for (std::int32_t index : {0, 30, -1}) {
        MATrigger none;
        none.setMissionVariable(index);
        none.fire(false);
        EXPECT_TRUE(none.fired()) << index;
    }
}

// MA 0x00175c10 MATrigger::Fire on a network game: only the host fires, and
// it relays the trigger instead of running it (marked fired unless Auto
// Reset). Not reachable until GameOptions (G03) lands; the World's relay is
// checked through the hook.
TEST_F(G28Triggers, FireRelayNeedsNetworkOptions) {
    FakeNet net;
    World::get().setNetGame(&net);
    MATrigger t;
    t.fire(false);
    EXPECT_TRUE(t.fired());
    EXPECT_TRUE(net.relayed.empty()) << "not a network game while GameOptions is pending";
    World::get().setNetGame(nullptr);
}

// MA 0x00175c10 Fire and MA 0x00175b50 (slot 22): dead targets leave the
// list; each live target gets one MATriggerMsg (type 0x6a, from the
// trigger's message interface) per live target, so n targets get n each.
TEST_F(G28Triggers, FireMessagesTargets) {
    auto* t = makeAs<MATrigger>(library, "MATrigger");
    MoeEntity* a = make(library, "MAEntity");
    MoeEntity* b = make(library, "MAEntity");
    MoeEntity* gone = make(library, "MAEntity");
    t->addTarget(*a);
    t->addTarget(*gone);
    t->addTarget(*b);
    t->addTarget(*a);
    ASSERT_EQ(t->targets().size(), 3u) << "AddTarget keeps a UID once";
    library.eraseUid(*gone);
    t->fire(false);
    EXPECT_EQ(t->targets(), (std::vector<std::uint32_t>{a->uid(), b->uid()}));
    const auto msgs = drainQueue();
    ASSERT_EQ(msgs.size(), 4u);
    const engine::MoeMsgReceiver* ra = a;
    const engine::MoeMsgReceiver* rb = b;
    const engine::MoeMsgReceiver* rt = t;
    for (std::size_t i = 0; i < msgs.size(); ++i) {
        EXPECT_EQ(msgs[i].type, MATriggerMsg::kType);
        EXPECT_EQ(msgs[i].sender, rt);
        EXPECT_EQ(msgs[i].receiver, i % 2 == 0 ? ra : rb) << i;
    }
}

// MA 0x00175c10 Fire: the children that are kind of MAAction perform; a
// stand-in of MAAction (unit G29 not ported) is none, nor is a reference.
TEST_F(G28Triggers, FireSkipsNonActions) {
    auto* t = makeAs<MATrigger>(library, "MATrigger");
    MoeEntity* action = make(library, "MAActionNationWin");
    action->attachTo(t, true);
    refer(library, *t, *action);
    t->fire(false);
    EXPECT_TRUE(t->fired());
}

// MA 0x00175980 GetTriggeringEntity, MA 0x00175970 (the setter).
TEST_F(G28Triggers, TriggeringEntity) {
    auto* t = makeAs<MATrigger>(library, "MATrigger");
    EXPECT_EQ(t->triggeringEntity(), nullptr);
    MoeEntity* e = make(library, "MAEntity");
    t->setTriggeringEntityUid(e->uid());
    EXPECT_EQ(t->triggeringEntity(), e);
}

// MA 0x00175be0 (slot 12): the first target follows a replaced UID; a list
// whose first entry is another UID is left alone (the original spins).
TEST_F(G28Triggers, ReplaceSetMember) {
    MATrigger t;
    MAEntity a, b;
    a.setUid(11);
    b.setUid(12);
    t.addTarget(a);
    t.addTarget(b);
    t.replaceSetMember(11, 21);
    EXPECT_EQ(t.targets(), (std::vector<std::uint32_t>{21, 12}));
    t.replaceSetMember(12, 22);
    EXPECT_EQ(t.targets(), (std::vector<std::uint32_t>{21, 12}));
}

// MA 0x001758e0 MATrigger::CopyFrom: the five fields unless keepIdentity.
TEST_F(G28Triggers, TriggerCopyFrom) {
    MATrigger src;
    src.setAutoReset(true);
    src.setFired(true);
    src.setEnabled(false);
    src.setMissionVariable(3);
    src.setVariableState(true);
    MATrigger keep;
    keep.copyFrom(src, true);
    EXPECT_FALSE(keep.autoReset());
    MATrigger copy;
    copy.copyFrom(src, false);
    EXPECT_TRUE(copy.autoReset());
    EXPECT_TRUE(copy.fired());
    EXPECT_FALSE(copy.enabled());
    EXPECT_EQ(copy.missionVariable(), 3);
    EXPECT_TRUE(copy.variableState());
}

// MA 0x00175df0 MATrigger::IsValidParent (and its copies): an MAGroup or an
// MARoot, nothing else.
TEST_F(G28Triggers, ValidParents) {
    MATrigger t;
    MATriggerRadius r;
    EXPECT_FALSE(t.isValidParent(nullptr));
    MoeEntity* group = make(library, "MAGroup");
    MoeEntity* root = make(library, "MARoot");
    MoeEntity* entity = make(library, "MAEntity");
    for (MATrigger* trigger : {&t, static_cast<MATrigger*>(&r)}) {
        EXPECT_EQ(trigger->isValidParent(group), group->isKindOf(classId("MAGroup")));
        EXPECT_EQ(trigger->isValidParent(root), root->isKindOf(classId("MARoot")));
        EXPECT_FALSE(trigger->isValidParent(entity));
    }
}

// --- the messages ---------------------------------------------------------------------------

// MA 0x00195110 MATriggerMsg::MATriggerMsg, MA 0x001951b0 Post, MA
// 0x00195180 MAMsg::IsValid.
TEST_F(G28Triggers, TriggerMessage) {
    MAEntity receiver, sender;
    MATriggerMsg msg(&receiver, &sender);
    EXPECT_EQ(msg.type(), 0x6a);
    EXPECT_EQ(msg.receiver(), static_cast<engine::MoeMsgReceiver*>(&receiver));
    EXPECT_EQ(msg.sender(), static_cast<engine::MoeMsgReceiver*>(&sender));
    EXPECT_TRUE(msg.isValid());
    msg.post();
    auto& queue = engine::MoeMsgQueue::get();
    ASSERT_EQ(queue.size(), 1u);
    const engine::MoeMsg* posted = queue.front();
    EXPECT_NE(posted, &msg) << "a copy";
    EXPECT_EQ(posted->type(), 0x6a);
    EXPECT_EQ(posted->receiver(), msg.receiver());
    EXPECT_EQ(posted->sender(), msg.sender());
    EXPECT_EQ(posted->marker(), engine::MoeMsg::kAliveMarker);
    EXPECT_TRUE(posted->isValid());
}

// --- MATriggerPoint -------------------------------------------------------------------------

// MA 0x00175150 (the constructor), MA 0x00175440 / 0x001755d0 Save/Load.
TEST_F(G28Triggers, Point) {
    MATriggerPoint p;
    EXPECT_EQ(p.point(), Vec3{});
    EXPECT_TRUE(p.forceUpToLandHeight());
    EXPECT_STREQ(p.typeName(), "Trigger Point (Generic)");
    moe::PropertyBag bag;
    bag.set("TriggerPoint", Variant::makeVec3(Vec3{1.0f, 2.0f, 3.0f}));
    bag.set("TriggerForceUpToLandHeight", Variant::makeInt32(0));
    bag.set("TriggerAutoReset", Variant::makeInt32(1));
    ASSERT_TRUE(p.loadProperties(bag));
    EXPECT_EQ(p.point(), (Vec3{1.0f, 2.0f, 3.0f}));
    EXPECT_FALSE(p.forceUpToLandHeight());
    EXPECT_TRUE(p.autoReset()) << "MATrigger's keys too";
    moe::PropertyBag out;
    ASSERT_TRUE(p.saveProperties(out));
    EXPECT_EQ(out.get("TriggerPoint", Variant()).asVec3(), (Vec3{1.0f, 2.0f, 3.0f}));
    EXPECT_EQ(out.get("TriggerForceUpToLandHeight", Variant()).asInt32(), 0);
}

// --- MATriggerTimer -------------------------------------------------------------------------

// MA 0x00102650 MATriggerTimer::MATriggerTimer: 2.5 minutes, flag 0x8.
TEST_F(G28Triggers, TimerConstructor) {
    MATriggerTimer t;
    EXPECT_FALSE(t.started());
    EXPECT_EQ(t.startTime(), 0.0f);
    EXPECT_EQ(t.duration(), 2.5f);
    EXPECT_FALSE(t.displayOnHud());
    EXPECT_TRUE(t.hasFlag(engine::moe_flag::Group));
    EXPECT_STREQ(t.typeName(), "Trigger Timer");
}

// MA 0x001026c0 Activate starts the clock; MA 0x00102800 Update fires once
// the game time is duration * 60 past the start, not before.
TEST_F(G28Triggers, TimerFiresAfterDuration) {
    auto* t = makeAs<MATriggerTimer>(library, "MATriggerTimer");
    t->setDuration(0.5f);
    engine::gameTimer().reset(100.25);
    ASSERT_TRUE(t->activate());
    EXPECT_TRUE(t->started());
    EXPECT_EQ(t->startTime(), 100.25f);
    engine::gameTimer().reset(130.24);
    t->update(33);
    EXPECT_FALSE(t->fired());
    engine::gameTimer().reset(130.25);
    t->update(33);
    EXPECT_TRUE(t->fired()) << "elapsed == duration * 60 fires";
}

// MA 0x001026c0: a started timer keeps its start; MA 0x001028f0 (slot 21)
// restarts it whenever the enabled state changes.
TEST_F(G28Triggers, TimerRestartsOnEnable) {
    auto* t = makeAs<MATriggerTimer>(library, "MATriggerTimer");
    engine::gameTimer().reset(10.0);
    ASSERT_TRUE(t->activate());
    engine::gameTimer().reset(20.0);
    ASSERT_TRUE(t->activate());
    EXPECT_EQ(t->startTime(), 10.0f);
    t->setEnabled(true);
    EXPECT_EQ(t->startTime(), 10.0f) << "no change of state";
    t->setEnabled(false);
    EXPECT_EQ(t->startTime(), 20.0f);
    engine::gameTimer().reset(30.0);
    t->setEnabled(true);
    EXPECT_EQ(t->startTime(), 30.0f);
}

// MA 0x00102800: on the HUD the smallest time left is published (rounded to
// a float), and cleared when the timer fires.
TEST_F(G28Triggers, TimerHudTime) {
    MATriggerTimer a, b;
    a.setDuration(1.0f);
    b.setDuration(2.0f);
    a.setDisplayOnHud(true);
    b.setDisplayOnHud(true);
    engine::gameTimer().reset(0.0);
    a.activate();
    b.activate();
    engine::gameTimer().reset(10.1);
    b.update(33);
    EXPECT_EQ(MATriggerTimer::hudTimeLeft(), static_cast<float>(120.0 - 10.1));
    a.update(33);
    EXPECT_EQ(MATriggerTimer::hudTimeLeft(), static_cast<float>(60.0 - 10.1));
    b.update(33);
    EXPECT_EQ(MATriggerTimer::hudTimeLeft(), static_cast<float>(60.0 - 10.1))
        << "only a smaller time replaces it";
    engine::gameTimer().reset(60.0);
    a.update(33);
    EXPECT_TRUE(a.fired());
    EXPECT_EQ(MATriggerTimer::hudTimeLeft(), -1.0f);
}

// MA 0x00102800: with a mission variable the clock restarts the first time
// the variable has the required state, and that frame ends; a variable that
// is not the required state holds the timer.
TEST_F(G28Triggers, TimerMissionVariable) {
    MATriggerTimer t;
    t.setDuration(0.0f);
    t.setMissionVariable(4);
    t.setVariableState(true);
    engine::gameTimer().reset(5.0);
    t.update(33);
    EXPECT_TRUE(t.startedByVariable());
    EXPECT_EQ(t.startTime(), 5.0f);
    EXPECT_FALSE(t.fired());
    t.update(33);
    EXPECT_TRUE(t.fired());

    MATriggerTimer held;
    held.setDuration(0.0f);
    held.setMissionVariable(4);
    held.setVariableState(false);
    held.update(33);
    held.update(33);
    EXPECT_FALSE(held.startedByVariable());
    EXPECT_FALSE(held.fired());
}

// MA 0x001029c0 / 0x00102c70 Save/Load.
TEST_F(G28Triggers, TimerProperties) {
    MATriggerTimer t;
    moe::PropertyBag bag;
    bag.set("TriggerStarted", Variant::makeInt32(1));
    bag.set("TrgTimerStart", Variant::makeFloat(12.5f));
    bag.set("TrgTimerDuration", Variant::makeFloat(4.0f));
    bag.set("TrgTimerDisplayOnHUD", Variant::makeInt32(1));
    ASSERT_TRUE(t.loadProperties(bag));
    EXPECT_TRUE(t.started());
    EXPECT_EQ(t.startTime(), 12.5f);
    EXPECT_EQ(t.duration(), 4.0f);
    EXPECT_TRUE(t.displayOnHud());
    moe::PropertyBag out;
    ASSERT_TRUE(t.saveProperties(out));
    EXPECT_EQ(out.get("TrgTimerDuration", Variant()).asFloat(), 4.0f);
    EXPECT_EQ(out.get("TriggerStarted", Variant()).asInt32(), 1);
    MATriggerTimer copy;
    copy.copyFrom(t, false); // MA 0x00102550
    EXPECT_TRUE(copy.started());
    EXPECT_EQ(copy.startTime(), 12.5f);
    EXPECT_EQ(copy.duration(), 4.0f);
    EXPECT_TRUE(copy.displayOnHud());
}

// --- MATriggerStatCompare -------------------------------------------------------------------

// MA 0x0016fe70 MATriggerStatCompare::Compare.
TEST_F(G28Triggers, StatCompare) {
    EXPECT_TRUE(MATriggerStatCompare::compare(1, 2, 0));
    EXPECT_FALSE(MATriggerStatCompare::compare(2, 2, 0));
    EXPECT_TRUE(MATriggerStatCompare::compare(2, 2, 1));
    EXPECT_TRUE(MATriggerStatCompare::compare(3, 2, 2));
    EXPECT_FALSE(MATriggerStatCompare::compare(2, 3, 2));
    EXPECT_TRUE(MATriggerStatCompare::compare(2, 3, 3));
    EXPECT_FALSE(MATriggerStatCompare::compare(2, 3, 4));
    EXPECT_FALSE(MATriggerStatCompare::compare(2, 2, -1));
}

// MA 0x0016fee0 (the constructor) and MA 0x001700e0 Update: a negative index
// reads no statistic; the statistics read 0 until G27 lands.
TEST_F(G28Triggers, StatCompareUpdate) {
    MATriggerStatCompare t;
    EXPECT_EQ(t.stat(), -1);
    EXPECT_EQ(t.globalStat(), -1);
    EXPECT_EQ(t.value(), 0);
    EXPECT_EQ(t.comparison(), MATriggerStatCompare::kEqual);
    EXPECT_EQ(t.nation(), 1);
    t.update(33);
    EXPECT_FALSE(t.fired()) << "no statistic";
    t.setGlobalStat(3);
    t.setComparison(MATriggerStatCompare::kLess);
    t.update(33);
    EXPECT_FALSE(t.fired()) << "0 < 0";
    t.setComparison(MATriggerStatCompare::kEqual);
    t.update(33);
    EXPECT_TRUE(t.fired());

    MATriggerStatCompare nation;
    nation.setStat(5);
    nation.setValue(1);
    nation.setComparison(MATriggerStatCompare::kLess);
    nation.update(33);
    EXPECT_TRUE(nation.fired());
}

// --- MATriggerGameTime ----------------------------------------------------------------------

// MA 0x001717e0 (the constructor) and MA 0x00171780 Update: nothing without
// a time limit; fires when left * 100 / limit (integers) is below the
// percentage.
TEST_F(G28Triggers, GameTime) {
    MATriggerGameTime t;
    EXPECT_EQ(t.percentLeft(), 10);
    t.update(33);
    EXPECT_FALSE(t.fired()) << "no network game";
    FakeNet net;
    World::get().setNetGame(&net);
    net.limit = 600;
    net.left = 60;
    t.update(33);
    EXPECT_FALSE(t.fired()) << "60 * 100 / 600 = 10";
    net.left = 65;
    t.update(33);
    EXPECT_FALSE(t.fired());
    net.left = 59;
    t.update(33);
    EXPECT_TRUE(t.fired()) << "5900 / 600 = 9";
    World::get().setNetGame(nullptr);
}

// --- MATriggerHeight ------------------------------------------------------------------------

// MA 0x00171d50 (the constructor), MA 0x00171ce0 (the test): a corporal's y
// strictly below (or above) the height.
TEST_F(G28Triggers, HeightPasses) {
    MATriggerHeight t;
    EXPECT_EQ(t.combineMethod(), 1);
    EXPECT_EQ(t.heightSet(), 0u);
    EXPECT_EQ(t.height(), 0.0f);
    EXPECT_TRUE(t.belowHeight());
    t.setHeight(10.0f);
    EXPECT_FALSE(t.passes(nullptr));
    EXPECT_FALSE(t.passes(make(library, "MAEntity"))) << "no corporal";
    EXPECT_TRUE(t.passes(corporalAt(library, Vec3{0, 9.5f, 0})));
    EXPECT_FALSE(t.passes(corporalAt(library, Vec3{0, 10.0f, 0})));
    t.setBelowHeight(false);
    EXPECT_TRUE(t.passes(corporalAt(library, Vec3{0, 10.5f, 0})));
    EXPECT_FALSE(t.passes(corporalAt(library, Vec3{0, 10.0f, 0})));
}

// MA 0x00171f00 MATriggerHeight::Update: any referenced corporal below fires
// and becomes the triggering entity; combining all, one above holds it.
TEST_F(G28Triggers, HeightUpdate) {
    auto* any = makeAs<MATriggerHeight>(library, "MATriggerHeight");
    any->setHeight(10.0f);
    MACorporal* high = corporalAt(library, Vec3{0, 20, 0});
    MACorporal* low = corporalAt(library, Vec3{0, 5, 0});
    refer(library, *any, *high);
    refer(library, *any, *low);
    any->update(33);
    EXPECT_TRUE(any->fired());
    EXPECT_EQ(any->triggeringEntityUid(), low->uid());

    auto* all = makeAs<MATriggerHeight>(library, "MATriggerHeight");
    all->setHeight(10.0f);
    all->setCombineMethod(MATriggerHeight::kCombineAll);
    refer(library, *all, *low);
    refer(library, *all, *high);
    all->update(33);
    EXPECT_FALSE(all->fired());
    high->setPosition(Vec3{0, 1, 0});
    all->update(33);
    EXPECT_TRUE(all->fired());
    EXPECT_EQ(all->triggeringEntityUid(), 0u) << "the set's UID (none)";
}

// MA 0x00171f00 on a set: members held by a spawner are passed over; a set
// without members counts as passed; combining all, the set is the
// triggering entity.
TEST_F(G28Triggers, HeightSet) {
    MACorporal* low = corporalAt(library, Vec3{0, 5, 0});
    MACorporal* held = corporalAt(library, Vec3{0, 50, 0});
    MoeEntity* spawner = make(library, "MASpawner");
    held->attachTo(spawner, true);
    auto* t = makeAs<MATriggerHeight>(library, "MATriggerHeight");
    t->setHeight(10.0f);
    t->setCombineMethod(MATriggerHeight::kCombineAll);
    engine::MoeEntitySet* set = setOf(library, {low, held});
    t->setHeightSet(set->uid());
    t->update(33);
    if (spawner->isKindOf(classId("MASpawner"))) {
        EXPECT_TRUE(t->fired()) << "the held member is not looked at";
        EXPECT_EQ(t->triggeringEntityUid(), set->uid());
    } else {
        EXPECT_FALSE(t->fired()) << "MASpawner (G20) is a stand-in: the high member counts";
    }

    auto* empty = makeAs<MATriggerHeight>(library, "MATriggerHeight");
    empty->setCombineMethod(MATriggerHeight::kCombineAll);
    empty->setHeightSet(setOf(library, {})->uid());
    empty->update(33);
    EXPECT_TRUE(empty->fired());

    // Unlike MATriggerDestroyed (0x00172b70), an empty set only counts as
    // passed: combining any, nothing fires.
    auto* emptyAny = makeAs<MATriggerHeight>(library, "MATriggerHeight");
    emptyAny->setCombineMethod(MATriggerHeight::kCombineAny);
    emptyAny->setHeightSet(setOf(library, {})->uid());
    emptyAny->update(33);
    EXPECT_FALSE(emptyAny->fired());
}

// MA 0x00172120 / 0x001723c0: Save writes "HeightSet", Load reads
// "DestroySet"; BelowHeight is a Bool.
TEST_F(G28Triggers, HeightProperties) {
    MATriggerHeight t;
    t.setHeightSet(42);
    t.setHeight(3.5f);
    t.setBelowHeight(false);
    moe::PropertyBag out;
    ASSERT_TRUE(t.saveProperties(out));
    EXPECT_EQ(out.get("HeightSet", Variant()).asUInt32(), 42u);
    EXPECT_EQ(out.get("BelowHeight", Variant()).type(), moe::VariantType::Bool);
    MATriggerHeight again;
    ASSERT_TRUE(again.loadProperties(out));
    EXPECT_EQ(again.heightSet(), 0u) << "HeightSet is not read back";
    EXPECT_EQ(again.height(), 3.5f);
    EXPECT_FALSE(again.belowHeight());
    moe::PropertyBag bag;
    bag.set("DestroySet", Variant::makeUInt32(7));
    ASSERT_TRUE(again.loadProperties(bag));
    EXPECT_EQ(again.heightSet(), 7u);
}

// --- MATriggerDestroyed ---------------------------------------------------------------------

// MA 0x001729a0 (IsDestroyed): none is destroyed; only an MAEntity without
// flag 0x100; hit points / maximum * 100 <= the level (an unsigned int).
TEST_F(G28Triggers, DestroyedTest) {
    MATriggerDestroyed t;
    EXPECT_EQ(t.combineMethod(), 1);
    EXPECT_EQ(t.destroySet(), 0u);
    EXPECT_EQ(t.damageLevel(), 0u);
    EXPECT_TRUE(t.isDestroyed(nullptr));
    MAEntity plain; // keeps MoeEntity's flag 0x100
    plain.setHitPoints(0);
    EXPECT_FALSE(t.isDestroyed(&plain));
    engine::MoeEntity other;
    EXPECT_FALSE(t.isDestroyed(&other));
    MADummyObj d;
    d.setMaxHitPoints(100);
    d.setHitPoints(20);
    EXPECT_FALSE(t.isDestroyed(&d));
    t.setDamageLevel(20);
    EXPECT_TRUE(t.isDestroyed(&d)) << "20 <= 20";
    t.setDamageLevel(19);
    EXPECT_FALSE(t.isDestroyed(&d));
    t.setDamageLevel(0xffffffffu);
    EXPECT_TRUE(t.isDestroyed(&d)) << "read as unsigned";
    d.setHitPoints(0);
    t.setDamageLevel(0);
    EXPECT_TRUE(t.isDestroyed(&d));
}

// MA 0x00172b70 MATriggerDestroyed::Update: any destroyed reference fires
// (without a triggering entity); combining all, every one must be; a removed
// entity counts as destroyed.
TEST_F(G28Triggers, DestroyedUpdate) {
    auto* a = makeAs<MADummyObj>(library, "MADummyObj");
    auto* b = makeAs<MADummyObj>(library, "MADummyObj");
    auto* all = makeAs<MATriggerDestroyed>(library, "MATriggerDestroyed");
    all->setCombineMethod(MATriggerDestroyed::kCombineAll);
    refer(library, *all, *a);
    refer(library, *all, *b);
    auto* any = makeAs<MATriggerDestroyed>(library, "MATriggerDestroyed");
    refer(library, *any, *a);
    refer(library, *any, *b);
    all->update(33);
    any->update(33);
    EXPECT_FALSE(all->fired());
    EXPECT_FALSE(any->fired());
    a->setHitPoints(0);
    all->update(33);
    any->update(33);
    EXPECT_FALSE(all->fired());
    EXPECT_TRUE(any->fired());
    EXPECT_EQ(any->triggeringEntityUid(), 0u);
    library.eraseUid(*b);
    all->update(33);
    EXPECT_TRUE(all->fired());
}

// MA 0x00172b70 on a set: an entity that is no set ends the frame; a set
// without members fires at once combining any.
TEST_F(G28Triggers, DestroyedSet) {
    auto* t = makeAs<MATriggerDestroyed>(library, "MATriggerDestroyed");
    t->setDestroySet(make(library, "MAEntity")->uid());
    t->update(33);
    EXPECT_FALSE(t->fired());
    t->setDestroySet(setOf(library, {})->uid());
    t->update(33);
    EXPECT_TRUE(t->fired());
}

// MA 0x00172ee0 (slot 2): a set UID the library does not find fails.
TEST_F(G28Triggers, DestroyedValidate) {
    auto* t = makeAs<MATriggerDestroyed>(library, "MATriggerDestroyed");
    std::string error;
    EXPECT_TRUE(t->validate(nullptr, error));
    t->setDestroySet(9999);
    EXPECT_FALSE(t->validate(nullptr, error));
    EXPECT_EQ(error, "Destroyed set does not exist");
    t->setDestroySet(make(library, "MAEntity")->uid());
    EXPECT_TRUE(t->validate(nullptr, error));
}

// MA 0x00172800 (slot 12) and MA 0x00172cd0 / 0x00172f50 Save/Load.
TEST_F(G28Triggers, DestroyedRemapAndProperties) {
    MATriggerDestroyed t;
    t.setDestroySet(5);
    t.replaceSetMember(5, 6);
    EXPECT_EQ(t.destroySet(), 6u);
    t.setDamageLevel(30);
    moe::PropertyBag out;
    ASSERT_TRUE(t.saveProperties(out));
    EXPECT_EQ(out.get("DestroySet", Variant()).asUInt32(), 6u);
    EXPECT_EQ(out.get("DamageLevel", Variant()).asUInt32(), 30u);
    MATriggerDestroyed again;
    ASSERT_TRUE(again.loadProperties(out));
    EXPECT_EQ(again.destroySet(), 6u);
    EXPECT_EQ(again.damageLevel(), 30u);
}

// --- MATriggerRadius ------------------------------------------------------------------------

// MA 0x00173590 MATriggerRadius::MATriggerRadius.
TEST_F(G28Triggers, RadiusConstructor) {
    MATriggerRadius t;
    EXPECT_EQ(t.radius(), 50.0f);
    EXPECT_EQ(t.combineMethod(), 1);
    EXPECT_EQ(t.radiusState(), 0);
    EXPECT_EQ(t.inRadiusCheck(), 1);
    EXPECT_TRUE(t.stateChangeOnly());
    EXPECT_FALSE(t.nationInverse());
    EXPECT_EQ(t.radiusSet(), 0u);
    EXPECT_EQ(t.nationCompare(), -1);
    EXPECT_FALSE(t.useRandomReset());
    EXPECT_EQ(t.radiusEntity(), 0u);
    EXPECT_TRUE(t.forceUpToLandHeight());
    EXPECT_TRUE(t.hasFlag(engine::moe_flag::Group));
    EXPECT_STREQ(t.typeName(), "Trigger Radius");
}

// MA 0x00173c80 MATriggerRadius::Update measures with Math::FastLength3: a
// corporal at (3, 4, 0) is 5 away but FastLength3 makes it 4.9271, inside a
// radius of 4.95 (numerics.md 3).
TEST_F(G28Triggers, RadiusUsesFastLength) {
    ASSERT_LT(math::fastLength3(3.0f, 4.0f, 0.0f), 4.95);
    auto* t = makeAs<MATriggerRadius>(library, "MATriggerRadius");
    t->setRadius(4.95f);
    refer(library, *t, *corporalAt(library, Vec3{3, 4, 0}));
    t->update(33);
    EXPECT_TRUE(t->fired());
}

// MA 0x00173c80 and MA 0x00173a10 (fire on a change of state): with Auto
// Reset, a corporal that stays inside fires once; leaving clears the state
// and coming back fires again. The out check fires on leaving.
TEST_F(G28Triggers, RadiusStateChange) {
    auto* t = makeAs<MATriggerRadius>(library, "MATriggerRadius");
    t->setAutoReset(true);
    t->setRadius(10.0f);
    MACorporal* c = corporalAt(library, Vec3{1, 0, 1});
    refer(library, *t, *c);
    int fires = 0;
    auto step = [&] {
        const std::int32_t stateBefore = t->radiusState();
        t->update(33);
        if (stateBefore != t->radiusState() && t->radiusState() == t->inRadiusCheck())
            ++fires;
    };
    step();
    EXPECT_EQ(fires, 1);
    EXPECT_EQ(t->triggeringEntityUid(), c->uid());
    step();
    EXPECT_EQ(fires, 1) << "still inside";
    c->setPosition(Vec3{20, 0, 0});
    step();
    EXPECT_EQ(t->radiusState(), 0);
    c->setPosition(Vec3{0, 0, 0});
    step();
    EXPECT_EQ(fires, 2);

    auto* out = makeAs<MATriggerRadius>(library, "MATriggerRadius");
    out->setRadius(10.0f);
    out->setInRadiusCheck(MATriggerRadius::kOutside);
    refer(library, *out, *c);
    out->update(33);
    EXPECT_FALSE(out->fired());
    c->setPosition(Vec3{0, 0, 10.5f});
    out->update(33);
    EXPECT_FALSE(out->fired()) << "FastLength3 makes 10.5 straight ahead 9.87";
    c->setPosition(Vec3{0, 0, 12.0f});
    out->update(33);
    EXPECT_TRUE(out->fired());
}

// MA 0x00173c80 combining all over a set: a member outside clears the state;
// all inside fires with the set as the triggering entity, and the state is
// cleared after.
TEST_F(G28Triggers, RadiusSetAll) {
    MACorporal* a = corporalAt(library, Vec3{0, 0, 0});
    MACorporal* b = corporalAt(library, Vec3{30, 0, 0});
    engine::MoeEntitySet* set = setOf(library, {a, b});
    auto* t = makeAs<MATriggerRadius>(library, "MATriggerRadius");
    t->setRadius(10.0f);
    t->setCombineMethod(MATriggerRadius::kCombineAll);
    t->setRadiusSet(set->uid());
    t->update(33);
    EXPECT_FALSE(t->fired());
    b->setPosition(Vec3{5, 0, 0});
    t->update(33);
    EXPECT_TRUE(t->fired());
    EXPECT_EQ(t->triggeringEntityUid(), set->uid());
    EXPECT_EQ(t->radiusState(), 0) << "cleared after firing";
}

// MA 0x00173a10: with a random reset the state is cleared once the game time
// passes now + a draw in [min, max], so a corporal that stays fires again.
TEST_F(G28Triggers, RadiusRandomReset) {
    auto* t = makeAs<MATriggerRadius>(library, "MATriggerRadius");
    t->setAutoReset(true);
    t->setRadius(10.0f);
    t->setRandomReset(true, 2.0f, 3.0f);
    refer(library, *t, *corporalAt(library, Vec3{0, 0, 0}));
    engine::gameTimer().reset(100.0);
    t->update(33);
    EXPECT_EQ(t->radiusState(), 1);
    EXPECT_GE(t->resetTime(), 102.0f);
    EXPECT_LE(t->resetTime(), 103.0f);
    engine::gameTimer().reset(static_cast<double>(t->resetTime()));
    t->update(33);
    EXPECT_EQ(t->radiusState(), 1) << "not past the reset time yet: no new fire";
    const float firstReset = t->resetTime();
    engine::gameTimer().reset(static_cast<double>(firstReset) + 0.5);
    t->update(33);
    EXPECT_EQ(t->radiusState(), 1);
    EXPECT_GT(t->resetTime(), firstReset) << "fired again and drew a new reset time";
}

// MA 0x00174780 (slot 2): the error is given when the set exists (the
// original's test, kept).
TEST_F(G28Triggers, RadiusValidateIsInverted) {
    auto* t = makeAs<MATriggerRadius>(library, "MATriggerRadius");
    std::string error;
    t->setRadiusSet(9999);
    EXPECT_TRUE(t->validate(nullptr, error));
    t->setRadiusSet(setOf(library, {})->uid());
    EXPECT_FALSE(t->validate(nullptr, error));
    EXPECT_EQ(error, "Radius set does not exist");
}

// MA 0x00173640 (Activate): the point moves to the radius entity's
// position; an entity that is no corporal is dropped.
TEST_F(G28Triggers, RadiusActivate) {
    auto* t = makeAs<MATriggerRadius>(library, "MATriggerRadius");
    t->setRadiusEntity(corporalAt(library, Vec3{7, 8, 9})->uid());
    ASSERT_TRUE(t->activate());
    EXPECT_EQ(t->point(), (Vec3{7, 8, 9}));
    t->setRadiusEntity(make(library, "MAEntity")->uid());
    ASSERT_TRUE(t->activate());
    EXPECT_EQ(t->radiusEntity(), 0u);
}

// MA 0x001747f0 / 0x00174000 Load/Save and MA 0x00173560 (slot 12).
TEST_F(G28Triggers, RadiusProperties) {
    MATriggerRadius t;
    moe::PropertyBag bag;
    bag.set("EncounterRadius", Variant::makeFloat(12.0f));
    bag.set("CombineMethod", Variant::makeInt32(2));
    bag.set("RadiusSet", Variant::makeUInt32(33));
    bag.set("InRadiusCheck", Variant::makeInt32(2));
    bag.set("NationCompare", Variant::makeInt32(1));
    bag.set("UseRndReset", Variant::makeInt32(1));
    bag.set("RndResetTimeMin", Variant::makeFloat(1.0f));
    bag.set("RndResetTimeMax", Variant::makeFloat(4.0f));
    bag.set("NationInverse", Variant::makeInt32(1));
    bag.set("RadiusEntity", Variant::makeUInt32(44));
    bag.set("TriggerPoint", Variant::makeVec3(Vec3{1, 1, 1}));
    ASSERT_TRUE(t.loadProperties(bag));
    EXPECT_EQ(t.radius(), 12.0f);
    EXPECT_EQ(t.combineMethod(), 2);
    EXPECT_EQ(t.radiusSet(), 33u);
    EXPECT_EQ(t.inRadiusCheck(), 2);
    EXPECT_EQ(t.nationCompare(), 1);
    EXPECT_TRUE(t.useRandomReset());
    EXPECT_EQ(t.resetTimeMax(), 4.0f);
    EXPECT_TRUE(t.nationInverse());
    EXPECT_EQ(t.radiusEntity(), 44u);
    EXPECT_EQ(t.point(), (Vec3{1, 1, 1}));
    t.replaceSetMember(33, 34);
    EXPECT_EQ(t.radiusSet(), 34u);
    moe::PropertyBag out;
    ASSERT_TRUE(t.saveProperties(out));
    MATriggerRadius again;
    ASSERT_TRUE(again.loadProperties(out));
    EXPECT_EQ(again.radiusSet(), 34u);
    EXPECT_EQ(again.resetTimeMin(), 1.0f);
    MATriggerRadius copy;
    copy.copyFrom(t, false); // MA 0x001731d0
    EXPECT_EQ(copy.radius(), 12.0f);
    EXPECT_EQ(copy.radiusEntity(), 44u);
    EXPECT_EQ(copy.point(), (Vec3{1, 1, 1}));
}

// MA 0x00173b20 (AnyOfNationInRadius) through MA 0x00173c80: combining any
// and checking inside with a nation, a corporal of that nation filed in the
// World's spatial database fires, whatever its exact distance.
TEST_F(G28Triggers, RadiusNationCompare) {
    MACorporal* enemy = corporalAt(library, Vec3{2, 0, 0}, 2);
    MACorporal* friendly = corporalAt(library, Vec3{3, 0, 0}, 1);
    file(*enemy, Vec3{2, 0, 0});
    file(*friendly, Vec3{3, 0, 0});
    EXPECT_TRUE(MATriggerRadius::anyOfNationInRadius(Vec3{0, 0, 0}, 10.0f, 2, false));
    EXPECT_EQ(MATriggerRadius::lastNationHit(), enemy->uid());
    EXPECT_FALSE(MATriggerRadius::anyOfNationInRadius(Vec3{0, 0, 0}, 10.0f, 3, false));
    EXPECT_TRUE(MATriggerRadius::anyOfNationInRadius(Vec3{0, 0, 0}, 10.0f, 2, true));
    EXPECT_EQ(MATriggerRadius::lastNationHit(), friendly->uid());

    auto* t = makeAs<MATriggerRadius>(library, "MATriggerRadius");
    t->setRadius(10.0f);
    t->setNationCompare(2);
    t->update(33);
    EXPECT_TRUE(t->fired());
    EXPECT_EQ(t->triggeringEntityUid(), enemy->uid());
}

// --- MATriggerNationRadius ------------------------------------------------------------------

// MA 0x00170af0 (the constructor) and MA 0x00171010 / 0x001713b0 Save/Load.
TEST_F(G28Triggers, NationRadiusProperties) {
    MATriggerNationRadius t;
    EXPECT_EQ(t.radius(), 50.0f);
    EXPECT_EQ(t.nation(), -1);
    EXPECT_TRUE(t.exclusive());
    EXPECT_EQ(t.constantFireTime(), 2.0f);
    EXPECT_EQ(t.lastFireTime(), 0.0f);
    EXPECT_STREQ(t.typeName(), "Trigger Nation Radius");
    moe::PropertyBag bag;
    bag.set("m_fRadius", Variant::makeFloat(25.0f));
    bag.set("m_nNation", Variant::makeInt32(3));
    bag.set("m_fConstantFireTime", Variant::makeFloat(5.0f));
    bag.set("m_bExclusive", Variant::makeInt32(0));
    ASSERT_TRUE(t.loadProperties(bag));
    EXPECT_EQ(t.radius(), 25.0f);
    EXPECT_EQ(t.nation(), 3);
    EXPECT_EQ(t.constantFireTime(), 5.0f);
    EXPECT_FALSE(t.exclusive());
    moe::PropertyBag out;
    ASSERT_TRUE(t.saveProperties(out));
    EXPECT_EQ(out.get("m_fRadius", Variant()).asFloat(), 25.0f);
    EXPECT_EQ(out.get("m_bExclusive", Variant()).asInt32(), 0);
}

// MA 0x00170dc0 (CollectMechsInRadius): 'Mechs within the FastLength3
// radius; of the nation unless exclusive; exclusive, all of one nation or
// none.
TEST_F(G28Triggers, NationRadiusCollect) {
    FakeMech a(library, Vec3{1, 0, 0}, 1);
    FakeMech b(library, Vec3{0, 0, 2}, 2);
    FakeMech far(library, Vec3{9, 0, 0}, 1);
    MACorporal* plain = corporalAt(library, Vec3{0, 0, 0}, 1); // no 'Mech
    file(a, a.position());
    file(b, b.position());
    file(far, far.position());
    file(*plain, Vec3{0, 0, 0});
    std::vector<std::uint32_t> out{77};
    MATriggerNationRadius::collectMechsInRadius(Vec3{0, 0, 0}, 5.0f, out, -1, false);
    EXPECT_EQ(out.size(), 2u);
    MATriggerNationRadius::collectMechsInRadius(Vec3{0, 0, 0}, 5.0f, out, 2, false);
    EXPECT_EQ(out, (std::vector<std::uint32_t>{b.uid()}));
    MATriggerNationRadius::collectMechsInRadius(Vec3{0, 0, 0}, 5.0f, out, -1, true);
    EXPECT_TRUE(out.empty()) << "two nations";
    MATriggerNationRadius::collectMechsInRadius(Vec3{0, 0, 0}, 5.0f, out, 2, true);
    EXPECT_TRUE(out.empty()) << "the nation asked for does not matter";
    MATriggerNationRadius::collectMechsInRadius(Vec3{1, 0, 0}, 1.5f, out, 7, true);
    EXPECT_EQ(out, (std::vector<std::uint32_t>{a.uid()}));
}

// MA 0x001712c0 MATriggerNationRadius::Update: the first 'Mech found sets it
// off; with Auto Reset it fires again only after more than the constant
// fire time.
TEST_F(G28Triggers, NationRadiusUpdate) {
    FakeMech a(library, Vec3{1, 0, 0}, 1);
    file(a, a.position());
    auto* t = makeAs<MATriggerNationRadius>(library, "MATriggerNationRadius");
    t->setAutoReset(true);
    t->setRadius(5.0f);
    ASSERT_TRUE(t->activate());
    engine::gameTimer().reset(10.0);
    t->update(33);
    EXPECT_EQ(t->lastFireTime(), 10.0f);
    EXPECT_EQ(t->triggeringEntityUid(), a.uid());
    engine::gameTimer().reset(12.0);
    t->update(33);
    EXPECT_EQ(t->lastFireTime(), 10.0f) << "2 s is not more than 2 s";
    engine::gameTimer().reset(12.25);
    t->update(33);
    EXPECT_EQ(t->lastFireTime(), 12.25f);
}

// --- helpers --------------------------------------------------------------------------------

// MA 0x00103070 / 0x00103080: the stat names; MA 0x00103090: no players
// until G03 lands.
TEST_F(G28Triggers, StatNames) {
    EXPECT_EQ(globalStatName(0), "Global Stat User1");
    EXPECT_EQ(globalStatName(9), "Global Stat Alive");
    EXPECT_EQ(globalStatName(11), "");
    EXPECT_EQ(nationStatName(0), "Unknown");
    EXPECT_EQ(nationStatName(4), "Frags (Enemy - Friendly - Suicide)");
    EXPECT_EQ(nationStatName(24), "Nation Objectives");
    EXPECT_EQ(nationStatName(-1), "");
    EXPECT_EQ(countAlivePlayerMechs(), 0);
}

// The registration (G28.regunit): each class's factory makes the class.
TEST_F(G28Triggers, Factories) {
    for (std::string_view name :
         {"MATrigger", "MATriggerPoint", "MATriggerTimer", "MATriggerStatCompare", "MATriggerNationRadius",
          "MATriggerGameTime", "MATriggerHeight", "MATriggerDestroyed", "MATriggerRadius"}) {
        MoeEntity* e = library.createEntity(classId(name));
        ASSERT_NE(e, nullptr) << name;
        EXPECT_TRUE(e->isExactly(classId(name))) << name;
        EXPECT_EQ(e->standInFor(), 0u) << name;
        EXPECT_NE(asTrigger(e), nullptr) << name;
    }
}
