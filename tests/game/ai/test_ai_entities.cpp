// Unit G13's AI entities without game data (docs/parity/G13-ai-roads.md):
// the AI behaviours, events and groups, the waypoints and their groups.
// Each test names the original function whose rule it checks.
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "game/ai/MAAIGroup.h"
#include "game/ai/MAAttack.h"
#include "game/ai/MABehavior.h"
#include "game/ai/MADefend.h"
#include "game/ai/MAEvent.h"
#include "game/ai/MAFollow.h"
#include "game/ai/MAPatrol.h"
#include "game/ai/MAWaypoint.h"
#include "game/ai/MAWaypointGroup.h"
#include "game/entity/MACorporal.h"
#include "game/mission/triggers/MAMsg.h"
#include "game/mission/triggers/MATrigger.h"
#include "game/world/WorldTestSupport.h"
#include "game/world/roads/MARoad.h"
#include "game/world/roads/MARoadGroup.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

#include <array>
#include <string>
#include <string_view>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::MoeEntity;
using engine::MoeEntityLibrary;
using moe::Variant;

namespace {

class AiEntities : public game::test::WorldTest {
protected:
    // An entity of the class made by the library (its factory), with a UID.
    template <class T>
    T* make(std::string_view className, MoeEntity* parent = nullptr) {
        MoeEntity* e = m_lib.createEntity(classId(className));
        e->setUid(m_lib.allocateUid());
        m_lib.registerUid(*e);
        if (parent != nullptr)
            e->attachTo(parent, true);
        EXPECT_TRUE(e->isExactly(classId(className))) << className;
        return static_cast<T*>(e);
    }

    MoeEntityLibrary m_lib;
};

} // namespace
// MA 0x00124780, 0x00124dc0, 0x001254f0, 0x00125d90, 0x00126620, 0x001260a0,
// 0x00126980: the constructors' values and flags.
TEST_F(AiEntities, BehaviourConstructors) {
    MAFollow f;
    EXPECT_EQ(f.followUid(), 0u);
    EXPECT_EQ(f.followRadius(), 50.0f);
    EXPECT_TRUE(f.hasFlag(engine::moe_flag::Group));
    MADefend d;
    EXPECT_EQ(d.defendUid(), 0u);
    EXPECT_EQ(d.defendRadius(), 100.0f);
    EXPECT_TRUE(d.hasFlag(engine::moe_flag::Group));
    MAAttack a;
    EXPECT_EQ(a.attackUid(), 0u);
    EXPECT_EQ(a.attackSet(), 0u);
    EXPECT_EQ(a.attackTimeout(), 3.0f);
    EXPECT_EQ(a.attackPlayer(), 0u);
    EXPECT_TRUE(a.hasFlag(engine::moe_flag::Group));
    MAPatrol p;
    EXPECT_TRUE(p.hasFlag(engine::moe_flag::Group));
    MABehavior b;
    EXPECT_FALSE(b.hasFlag(engine::moe_flag::Group));
    MAEvent e;
    EXPECT_FALSE(e.triggered());
    EXPECT_EQ(e.triggerId(), 0u);
    EXPECT_EQ(e.priority(), 0);
    EXPECT_TRUE(e.hasFlag(engine::moe_flag::Group));
    MAAIGroup g;
    EXPECT_EQ(g.activeEvent(), nullptr);
    EXPECT_EQ(g.behavior(), nullptr);
    EXPECT_FALSE(g.changed());
    EXPECT_TRUE(g.hasFlag(engine::moe_flag::Group));

    // MA 0x00124680, 0x00124cd0, 0x00125380, 0x00125d50, 0x001266a0,
    // 0x00125f20, 0x00126820
    EXPECT_STREQ(f.typeName(), "AI Behavior - Follow");
    EXPECT_STREQ(d.typeName(), "AI Behavior - Defend");
    EXPECT_STREQ(a.typeName(), "AI Behavior - Attack");
    EXPECT_STREQ(p.typeName(), "AI Behavior - Patrol");
    EXPECT_STREQ(b.typeName(), "AI Behavior");
    EXPECT_STREQ(e.typeName(), "AI Event");
    EXPECT_STREQ(g.typeName(), "AI Orders");
}

// MA 0x00124990/0x00124b10, 0x00125040/0x001251c0, 0x001257b0/0x00125a50,
// 0x00126300/0x00126480: the keys, and the current values as defaults.
TEST_F(AiEntities, BehaviourProperties) {
    moe::PropertyBag bag;
    bag.set("FollowUID", Variant::makeUInt32(0x1234));
    bag.set("FollowRadius", Variant::makeFloat(12.5f));
    bag.set("DefendUID", Variant::makeUInt32(0x55));
    bag.set("AttackUID", Variant::makeUInt32(7));
    bag.set("AttackSet", Variant::makeUInt32(8));
    bag.set("AttackPlayer", Variant::makeUInt32(1));
    bag.set("TriggerID", Variant::makeUInt32(0x99));
    bag.set("Priority", Variant::makeUInt32(4));
    MAFollow f;
    ASSERT_TRUE(f.loadProperties(bag));
    EXPECT_EQ(f.followUid(), 0x1234u);
    EXPECT_EQ(f.followRadius(), 12.5f);
    MADefend d;
    ASSERT_TRUE(d.loadProperties(bag));
    EXPECT_EQ(d.defendUid(), 0x55u);
    EXPECT_EQ(d.defendRadius(), 100.0f); // "Radius" missing
    MAAttack a;
    ASSERT_TRUE(a.loadProperties(bag));
    EXPECT_EQ(a.attackUid(), 7u);
    EXPECT_EQ(a.attackSet(), 8u);
    EXPECT_EQ(a.attackTimeout(), 3.0f);
    EXPECT_EQ(a.attackPlayer(), 1u);
    MAEvent e;
    ASSERT_TRUE(e.loadProperties(bag));
    EXPECT_EQ(e.triggerId(), 0x99u);
    EXPECT_EQ(e.priority(), 4);

    moe::PropertyBag out;
    ASSERT_TRUE(a.saveProperties(out));
    EXPECT_EQ(out.get("AttackUID", Variant()).type(), moe::VariantType::UInt32);
    EXPECT_EQ(out.get("AttackTimeout", Variant()).type(), moe::VariantType::Float);
    EXPECT_EQ(out.get("AttackTimeout", Variant()).asFloat(), 3.0f);
    EXPECT_EQ(out.get("AttackPlayer", Variant()).asUInt32(), 1u);
    moe::PropertyBag outE;
    ASSERT_TRUE(e.saveProperties(outE));
    EXPECT_EQ(outE.get("Priority", Variant()).type(), moe::VariantType::UInt32);
    EXPECT_EQ(outE.get("TriggerID", Variant()).asUInt32(), 0x99u);
}

// MA 0x00124730 (keepIdentity keeps the fields), 0x00124d70 (copies
// whatever keepIdentity says), 0x00125490, 0x00126020
TEST_F(AiEntities, BehaviourCopyFrom) {
    moe::PropertyBag bag;
    bag.set("FollowUID", Variant::makeUInt32(3));
    bag.set("FollowRadius", Variant::makeFloat(9.0f));
    bag.set("DefendUID", Variant::makeUInt32(4));
    bag.set("Radius", Variant::makeFloat(8.0f));
    MAFollow f;
    f.loadProperties(bag);
    MAFollow f2;
    f2.copyFrom(f, true);
    EXPECT_EQ(f2.followUid(), 0u);
    EXPECT_EQ(f2.followRadius(), 50.0f);
    f2.copyFrom(f, false);
    EXPECT_EQ(f2.followUid(), 3u);
    EXPECT_EQ(f2.followRadius(), 9.0f);
    MADefend d;
    d.loadProperties(bag);
    MADefend d2;
    d2.copyFrom(d, true);
    EXPECT_EQ(d2.defendUid(), 4u);
    EXPECT_EQ(d2.defendRadius(), 8.0f);
}

// MA 0x00126660 (behaviours under an event), 0x00125ee0 (events under an AI
// group), 0x0013ca90 (an AI group anywhere), 0x00176770, 0x00176fd0
TEST_F(AiEntities, ValidParents) {
    auto* group = make<MAAIGroup>("MAAIGroup");
    auto* event = make<MAEvent>("MAEvent", group);
    auto* patrol = make<MAPatrol>("MAPatrol", event);
    auto* wg = make<MAWaypointGroup>("MAWaypointGroup", event);
    auto* w = make<MAWaypoint>("MAWaypoint", wg);

    EXPECT_TRUE(patrol->isValidParent(event));
    EXPECT_FALSE(patrol->isValidParent(group));
    EXPECT_FALSE(patrol->isValidParent(nullptr));
    EXPECT_TRUE(event->isValidParent(group));
    EXPECT_FALSE(event->isValidParent(event));
    EXPECT_TRUE(group->isValidParent(patrol));
    EXPECT_FALSE(group->isValidParent(nullptr));
    EXPECT_TRUE(wg->isValidParent(event));
    EXPECT_FALSE(wg->isValidParent(group));
    EXPECT_TRUE(w->isValidParent(wg));
    EXPECT_FALSE(w->isValidParent(event));
}

// MA 0x00124620: a target that is no corporal, or none, is dropped.
TEST_F(AiEntities, BehaviourTargetMustBeACorporal) {
    auto* corporal = make<MACorporal>("MACorporal");
    auto* other = make<MoeEntity>("MAGroup");
    auto* follow = make<MAFollow>("MAFollow");
    moe::PropertyBag bag;
    bag.set("FollowUID", Variant::makeUInt32(corporal->uid()));
    follow->loadProperties(bag);
    EXPECT_TRUE(follow->activate());
    EXPECT_EQ(follow->followUid(), corporal->uid());

    auto* defend = make<MADefend>("MADefend");
    bag.set("DefendUID", Variant::makeUInt32(other->uid()));
    defend->loadProperties(bag);
    EXPECT_TRUE(defend->activate());
    EXPECT_EQ(defend->defendUid(), 0u);

    auto* attack = make<MAAttack>("MAAttack");
    bag.set("AttackUID", Variant::makeUInt32(0x7fff0000));
    attack->loadProperties(bag);
    EXPECT_TRUE(attack->activate());
    EXPECT_EQ(attack->attackUid(), 0u);
}

// MA 0x00125ff0 (a trigger message sets the flag), 0x00126070, 0x00126100
TEST_F(AiEntities, EventTriggerAndRemap) {
    auto* trigger = make<MATrigger>("MATrigger");
    auto* event = make<MAEvent>("MAEvent");
    moe::PropertyBag bag;
    bag.set("TriggerID", Variant::makeUInt32(trigger->uid()));
    event->loadProperties(bag);
    EXPECT_TRUE(event->activate());
    ASSERT_EQ(trigger->targets().size(), 1u);
    EXPECT_EQ(trigger->targets()[0], event->uid());

    MATriggerMsg msg(nullptr, nullptr);
    EXPECT_FALSE(event->triggered());
    event->handleMessage(msg);
    EXPECT_TRUE(event->triggered());

    event->replaceSetMember(trigger->uid(), 0x4242);
    EXPECT_EQ(event->triggerId(), 0x4242u);
    event->replaceSetMember(0x1111, 0x2222);
    EXPECT_EQ(event->triggerId(), 0x4242u);
}

// MA 0x001269e0, 0x00126910 (the first event without a trigger), 0x00126a40
// (a fired event replaces the active one unless its priority is lower),
// 0x001268a0
TEST_F(AiEntities, AiGroupSwitchesOrders) {
    auto* group = make<MAAIGroup>("MAAIGroup");
    auto* triggered = make<MAEvent>("MAEvent", group);
    auto* initial = make<MAEvent>("MAEvent", group);
    auto* low = make<MAEvent>("MAEvent", group);
    auto* attack = make<MAAttack>("MAAttack", triggered);
    auto* patrol = make<MAPatrol>("MAPatrol", initial);
    // (A bag keeps the first value of a key: one bag per event.)
    const auto load = [](MAEvent* e, std::uint32_t trigger, std::uint32_t priority) {
        moe::PropertyBag bag;
        bag.set("TriggerID", Variant::makeUInt32(trigger));
        bag.set("Priority", Variant::makeUInt32(priority));
        e->loadProperties(bag);
    };
    load(triggered, 0x10, 2);
    load(low, 0x11, 1);
    load(initial, 0, 2);

    initial->setTriggered(true);
    ASSERT_TRUE(group->activate());
    EXPECT_EQ(group->activeEvent(), initial);
    EXPECT_FALSE(initial->triggered());
    EXPECT_EQ(group->behavior(), patrol);
    EXPECT_TRUE(group->changed());

    group->setChanged(false);
    group->update(33);
    EXPECT_FALSE(group->changed());

    // A fired event of equal priority takes over.
    triggered->setTriggered(true);
    group->update(33);
    EXPECT_FALSE(triggered->triggered());
    EXPECT_EQ(group->activeEvent(), triggered);
    EXPECT_EQ(group->behavior(), attack);
    EXPECT_TRUE(group->changed());

    // One of lower priority is consumed and ignored; an event without a
    // behaviour child keeps the previous behaviour.
    group->setChanged(false);
    low->setTriggered(true);
    group->update(33);
    EXPECT_FALSE(low->triggered());
    EXPECT_EQ(group->activeEvent(), triggered);
    EXPECT_FALSE(group->changed());
    group->setActiveEvent(low);
    EXPECT_EQ(group->activeEvent(), low);
    EXPECT_EQ(group->behavior(), attack);
    EXPECT_TRUE(group->changed());
}

// MA 0x00126a40: the priorities are compared signed (JG), so a Priority of
// 0xffffffff is -1 and does not take over from an event of priority 0.
TEST_F(AiEntities, AiGroupComparesPrioritiesSigned) {
    auto* group = make<MAAIGroup>("MAAIGroup");
    auto* initial = make<MAEvent>("MAEvent", group);
    auto* negative = make<MAEvent>("MAEvent", group);
    auto* positive = make<MAEvent>("MAEvent", group);
    make<MAPatrol>("MAPatrol", initial);
    const auto load = [](MAEvent* e, std::uint32_t trigger, std::uint32_t priority) {
        moe::PropertyBag bag;
        bag.set("TriggerID", Variant::makeUInt32(trigger));
        bag.set("Priority", Variant::makeUInt32(priority));
        e->loadProperties(bag);
    };
    load(initial, 0, 0);
    load(negative, 0x10, 0xffffffffu);
    load(positive, 0x11, 1);
    ASSERT_TRUE(group->activate());
    ASSERT_EQ(group->activeEvent(), initial);

    negative->setTriggered(true);
    group->update(33);
    EXPECT_FALSE(negative->triggered());
    EXPECT_EQ(group->activeEvent(), initial);

    positive->setTriggered(true);
    group->update(33);
    EXPECT_EQ(group->activeEvent(), positive);
}

// MA 0x00176880, 0x00176a40 (both positions), 0x00176b30/0x00176d50 (Jump 0
// by default, not the current value), 0x00176820
TEST_F(AiEntities, WaypointFieldsAndProperties) {
    MAWaypoint w;
    EXPECT_FALSE(w.hasFlag(ma_flag::Flag400));
    EXPECT_TRUE(w.hasFlag(ma_flag::NoDamage));
    EXPECT_TRUE(w.hasFlag(engine::moe_flag::Group));
    EXPECT_STREQ(w.typeName(), "Waypoint");
    moe::PropertyBag bag;
    bag.set("ObjPosition", Variant::makeVec3({1.0f, 2.0f, 3.0f}));
    bag.set("WptPauseTime", Variant::makeFloat(2.5f));
    bag.set("WptSpeed", Variant::makeFloat(14.0f));
    bag.set("Jump", Variant::makeInt32(1));
    ASSERT_TRUE(w.loadProperties(bag));
    EXPECT_EQ(w.position(), Vec3(1.0f, 2.0f, 3.0f));
    EXPECT_EQ(w.pathNode().m_position, Vec3(1.0f, 2.0f, 3.0f));
    EXPECT_EQ(w.pauseTime(), 2.5f);
    EXPECT_EQ(w.speed(), 14.0f);
    EXPECT_TRUE(w.jump());
    moe::PropertyBag none;
    ASSERT_TRUE(w.loadProperties(none));
    EXPECT_FALSE(w.jump());
    EXPECT_EQ(w.speed(), 14.0f);

    w.loadProperties(bag);
    moe::PropertyBag out;
    ASSERT_TRUE(w.saveProperties(out));
    EXPECT_EQ(out.get("Jump", Variant()).type(), moe::VariantType::Int32);
    EXPECT_EQ(out.get("Jump", Variant()).asInt32(), 1);

    MAWaypoint copy;
    copy.copyFrom(w, true);
    EXPECT_EQ(copy.pauseTime(), 2.5f);
    EXPECT_EQ(copy.speed(), 0.0f);
    EXPECT_FALSE(copy.jump());
    copy.copyFrom(w, false);
    EXPECT_EQ(copy.speed(), 14.0f);
    EXPECT_EQ(copy.pathNode().m_position, Vec3(1.0f, 2.0f, 3.0f));
    EXPECT_FALSE(copy.jump()); // never copied
}

// MA 0x00177230, 0x001777c0/0x001775d0 (GroupColor as the four bytes)
TEST_F(AiEntities, WaypointGroupProperties) {
    MAWaypointGroup g;
    EXPECT_EQ(g.traverseType(), MAWaypointGroup::Normal);
    EXPECT_EQ(g.groupColor(), (std::array<std::uint8_t, 4>{0xff, 0xff, 0x00, 0xff}));
    EXPECT_FALSE(g.stayOnPath());
    EXPECT_TRUE(g.forward());
    EXPECT_STREQ(g.typeName(), "Waypoint Group");
    moe::PropertyBag bag;
    bag.set("TraverseType", Variant::makeInt32(4));
    bag.set("GroupColor", Variant::makeColour(0x11223344u));
    bag.set("StayOnPath", Variant::makeInt32(5));
    ASSERT_TRUE(g.loadProperties(bag));
    EXPECT_EQ(g.traverseType(), MAWaypointGroup::PingPong);
    EXPECT_EQ(g.groupColor(), (std::array<std::uint8_t, 4>{0x44, 0x33, 0x22, 0x11}));
    EXPECT_TRUE(g.stayOnPath());
    moe::PropertyBag out;
    ASSERT_TRUE(g.saveProperties(out));
    EXPECT_EQ(out.get("GroupColor", Variant()).asColour(), 0x11223344u);
    EXPECT_EQ(out.get("StayOnPath", Variant()).asInt32(), 1);

    // MA 0x00177420: the traverse type whatever keepIdentity says.
    MAWaypointGroup copy;
    copy.copyFrom(g, true);
    EXPECT_EQ(copy.traverseType(), MAWaypointGroup::PingPong);
    EXPECT_FALSE(copy.stayOnPath());
}

// MA 0x001772b0, 0x00177200, 0x00177110: the route by traverse type.
TEST_F(AiEntities, WaypointRoutes) {
    auto* g = make<MAWaypointGroup>("MAWaypointGroup");
    auto* w1 = make<MAWaypoint>("MAWaypoint", g);
    make<MAPatrol>("MAPatrol", g); // not a waypoint: skipped
    auto* w2 = make<MAWaypoint>("MAWaypoint", g);
    auto* w3 = make<MAWaypoint>("MAWaypoint", g);
    const auto route = [&](std::int32_t type, int steps) {
        moe::PropertyBag bag;
        bag.set("TraverseType", Variant::makeInt32(type));
        g->loadProperties(bag);
        std::vector<MoeEntity*> seen;
        EXPECT_TRUE(g->startRoute());
        seen.push_back(g->currentWaypoint());
        for (int i = 0; i < steps; ++i) {
            if (!g->nextWaypoint()) {
                EXPECT_EQ(g->currentWaypoint(), nullptr);
                seen.push_back(nullptr);
                break;
            }
            seen.push_back(g->currentWaypoint());
        }
        return seen;
    };
    using V = std::vector<MoeEntity*>;
    EXPECT_EQ(route(MAWaypointGroup::Normal, 8), (V{w1, w2, w3, nullptr}));
    EXPECT_EQ(route(MAWaypointGroup::None, 8), (V{w1, w2, w3, nullptr}));
    EXPECT_EQ(route(MAWaypointGroup::Loop, 5), (V{w1, w2, w3, w1, w2, w3}));
    EXPECT_EQ(route(MAWaypointGroup::Reverse, 8), (V{w1, w2, w3, w2, w1, nullptr}));
    EXPECT_EQ(route(MAWaypointGroup::PingPong, 7), (V{w1, w2, w3, w2, w1, w2, w3, w2}));

    ASSERT_TRUE(g->activate());
    EXPECT_EQ(g->currentWaypoint(), w1);
    EXPECT_TRUE(g->forward());

    // MA 0x00177550: the waypoints' positions in order.
    w1->setPosition({1, 0, 0});
    w2->setPosition({2, 0, 0});
    w3->setPosition({3, 0, 0});
    std::vector<Vec3> positions;
    EXPECT_TRUE(g->collectPositions(positions));
    EXPECT_EQ(positions, (std::vector<Vec3>{{1, 0, 0}, {2, 0, 0}, {3, 0, 0}}));
    MAWaypointGroup empty;
    EXPECT_FALSE(empty.collectPositions(positions));
}
