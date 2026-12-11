// Unit G29: MAAction and its 19 action classes on synthetic entities in a
// library (docs/parity/G29-actions.md). Each test names the original
// function whose rule it checks; the reference values are worked out from
// the listing by hand. Calls into units not ported yet go through pending
// stubs (game/mission/actions/G29Pending.h), whose neutral answers the tests
// take into account.
#include "ActionTestSupport.h"
#include "core/Pending.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityReference.h"
#include "engine/moe/MoeMsg.h"
#include "engine/scene/SceneNode.h"
#include "game/camera/CameraManager.h"
#include "game/camera/MACameraPan.h"
#include "game/entity/MACorporal.h"
#include "game/entity/MAEntity.h"
#include "game/mech/MAMover.h"
#include "game/mission/actions/MAAction.h"
#include "game/mission/actions/MAActionAI.h"
#include "game/mission/actions/MAActionAttribute.h"
#include "game/mission/actions/MAActionBroadcast.h"
#include "game/mission/actions/MAActionCamera.h"
#include "game/mission/actions/MAActionDropShip.h"
#include "game/mission/actions/MAActionGameCondition.h"
#include "game/mission/actions/MAActionLights.h"
#include "game/mission/actions/MAActionMissionVariableSet.h"
#include "game/mission/actions/MAActionMoeEFX.h"
#include "game/mission/actions/MAActionMovie.h"
#include "game/mission/actions/MAActionNation.h"
#include "game/mission/actions/MAActionNationWin.h"
#include "game/mission/actions/MAActionNewZone.h"
#include "game/mission/actions/MAActionPopupMenu.h"
#include "game/mission/actions/MAActionRemoveEntity.h"
#include "game/mission/actions/MAActionResponse.h"
#include "game/mission/actions/MAActionSound.h"
#include "game/mission/actions/MAActionStatInc.h"
#include "game/mission/actions/MAActionSwitchModel.h"
#include "game/mission/triggers/MATriggerTimer.h"
#include "game/player/GameOptions.h"
#include "game/units/MAFlyer.h"
#include "game/structures/MASpawner.h"
#include "game/world/MAGameState.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

#include <bit>
#include <cmath>
#include <limits>
#include <string>

using namespace ma;
using namespace ma::engine;
using namespace ma::game;
using game::test::g29::FakeEntity;
using game::test::g29::join;
using game::test::g29::make;
using game::test::g29::makeAs;
using game::test::g29::makeSet;
using game::test::g29::RecordingApp;
using moe::Variant;

namespace {

const char* const kActionClasses[] = {
    "MAActionNationWin",    "MAActionSwitchModel",   "MAActionBroadcast", "MAActionStatInc",
    "MAActionDropShip",     "MAActionNation",        "MAActionPopupMenu", "MAActionMissionVariableSet",
    "MAActionRemoveEntity", "MAActionMoeEFX",        "MAActionCamera",    "MAActionAI",
    "MAActionResponse",     "MAActionGameCondition", "MAActionLights",    "MAActionSound",
    "MAActionMovie",        "MAActionNewZone",       "MAActionAttribute"};

// A corporal whose protected state the tests set.
struct CorporalProbe : MACorporal {
    void setNode(SceneNode* node) { m_node = node; }
    void setRespond(std::int32_t state) { m_respondState = state; }
    std::int32_t requested() const { return m_respondRequested; }
};

// A scene node of a given type.
struct NodeProbe : SceneNode {
    explicit NodeProbe(SceneNodeType type) { m_type = static_cast<std::int32_t>(type); }
};

std::uint32_t bits(float f) {
    return std::bit_cast<std::uint32_t>(f);
}

} // namespace

// MA 0x00235510, 0x00235fb0..0x00236210 StaticInit_Register_*: the factories
// make each class (not a stand-in), every one kind of MAAction; MA
// 0x0016f220 and the subclasses' constructors: flag 0x8 on the subclasses
// only.
TEST(Actions, FactoriesMakeTheirClasses) {
    game::test::g29::registerUnits();
    MoeEntityLibrary lib;
    for (const char* name : kActionClasses) {
        EXPECT_NE(registry().moeFactory(classId(name)), nullptr) << name;
        MoeEntity* e = lib.createEntity(classId(name));
        ASSERT_TRUE(e) << name;
        EXPECT_TRUE(e->isExactly(classId(name))) << name;
        EXPECT_EQ(e->standInFor(), 0u) << name;
        EXPECT_TRUE(e->isKindOf(classId("MAAction"))) << name;
        EXPECT_TRUE(e->hasFlag(moe_flag::Group)) << name;
    }
    MoeEntity* base = lib.createEntity(classId("MAAction"));
    ASSERT_TRUE(base);
    EXPECT_TRUE(base->isExactly(classId("MAAction")));
    EXPECT_FALSE(base->hasFlag(moe_flag::Group));
}

// The type names (slot 4) of MA 0x0016f290 and the subclasses' slots.
TEST(Actions, TypeNames) {
    EXPECT_STREQ(MAAction().typeName(), "Action (Generic)");
    EXPECT_STREQ(MAActionNationWin().typeName(), "Action - Nation Win");
    EXPECT_STREQ(MAActionSwitchModel().typeName(), "Action - Switch Model");
    EXPECT_STREQ(MAActionBroadcast().typeName(), "Action - Broadcast msg");
    EXPECT_STREQ(MAActionStatInc().typeName(), "Action - Stat Increment");
    EXPECT_STREQ(MAActionDropShip().typeName(), "Action - DropShip TakeOff/Land");
    EXPECT_STREQ(MAActionNation().typeName(), "Action - Nation Set");
    EXPECT_STREQ(MAActionPopupMenu().typeName(), "Popup Menu");
    EXPECT_STREQ(MAActionMissionVariableSet().typeName(), "Action - Set Mission Variable");
    EXPECT_STREQ(MAActionRemoveEntity().typeName(), "Action Remove Entity");
    EXPECT_STREQ(MAActionMoeEFX().typeName(), "Action Moe EFX");
    EXPECT_STREQ(MAActionCamera().typeName(), "Action - Activate Camera");
    EXPECT_STREQ(MAActionAI().typeName(), "Action - Entity Enable/Disable");
    EXPECT_STREQ(MAActionResponse().typeName(), "Action - Object Response");
    EXPECT_STREQ(MAActionGameCondition().typeName(), "Action - Game Conditions");
    EXPECT_STREQ(MAActionLights().typeName(), "Lights");
    EXPECT_STREQ(MAActionSound().typeName(), "Action Sound");
    EXPECT_STREQ(MAActionMovie().typeName(), "Action Movie");
    EXPECT_STREQ(MAActionNewZone().typeName(), "Action New Zone");
    EXPECT_STREQ(MAActionAttribute().typeName(), "Action Attribute");
}

// The constructors' defaults (MA 0x00166600: 3 seconds; 0x00168b60: +0x7c
// set; 0x00169a30: ShowKillEffect; 0x0016b800: activate; 0x0016c6c0: action
// 2; 0x0016ce60: interruptible, interrupting, not stopping the music).
TEST(Actions, ConstructorDefaults) {
    EXPECT_EQ(MAActionBroadcast().seconds(), 3);
    EXPECT_EQ(MAActionBroadcast().textId(), 0u);
    EXPECT_TRUE(MAActionPopupMenu().flag7c());
    EXPECT_EQ(MAActionPopupMenu().captionTextId(), 0u);
    EXPECT_TRUE(MAActionRemoveEntity().showKillEffect());
    EXPECT_TRUE(MAActionResponse().activateResponse());
    EXPECT_FALSE(MAActionAI().enable());
    EXPECT_EQ(MAActionLights().action(), 2);
    const MAActionSound sound;
    EXPECT_TRUE(sound.soundEvent().empty());
    EXPECT_TRUE(sound.interruptible());
    EXPECT_TRUE(sound.interrupts());
    EXPECT_FALSE(sound.stopsMusic());
    EXPECT_EQ(MAActionCamera().delay(), 0.0f);
    EXPECT_TRUE(MAActionCamera().cameras().empty());
    EXPECT_EQ(MAActionMoeEFX().effectId(), 0u);
    EXPECT_EQ(MAActionAttribute().modifier(), 0u);
    EXPECT_EQ(MAActionAttribute().delta(), 0.0f);
}

// MA 0x0016f390 MAAction::IsValidParent (and its copy 0x00104520): a group
// or a trigger; null and anything else refused.
TEST(Actions, ValidParentIsAGroupOrATrigger) {
    MAActionAI action;
    FakeEntity group("MAGroup");
    MATriggerTimer trigger; // kind of MATrigger
    FakeEntity mover("MAMover");
    MoeEntity plain;
    EXPECT_TRUE(action.isValidParent(&group));
    EXPECT_TRUE(action.isValidParent(&trigger));
    EXPECT_FALSE(action.isValidParent(&mover));
    EXPECT_FALSE(action.isValidParent(&plain));
    EXPECT_FALSE(action.isValidParent(nullptr));
}

// The LoadProperties of every class read their keys with the field as the
// default; SaveProperties write the same keys with the same types (the
// Save/Load pairs listed in the parity record).
TEST(Actions, PropertiesRoundTrip) {
    moe::PropertyBag bag;
    bag.set("ActionSet", Variant::makeUInt32(0x201));
    bag.set("ActionEntity", Variant::makeUInt32(0x202));
    bag.set("Modifier", Variant::makeUInt32(3));
    bag.set("ModifierDelta", Variant::makeFloat(2.5f));
    MAActionAttribute attribute;
    EXPECT_TRUE(attribute.loadProperties(bag));
    EXPECT_EQ(attribute.setUid(), 0x201u);
    EXPECT_EQ(attribute.entityUid(), 0x202u);
    EXPECT_EQ(attribute.modifier(), 3u);
    EXPECT_EQ(attribute.delta(), 2.5f);
    moe::PropertyBag saved;
    EXPECT_TRUE(attribute.saveProperties(saved));
    EXPECT_EQ(saved.size(), 4u);
    EXPECT_EQ(saved.get("ModifierDelta", Variant()).type(), moe::VariantType::Float);
    EXPECT_EQ(saved.get("Modifier", Variant()).type(), moe::VariantType::UInt32);

    // A missing key keeps the constructor's value.
    MAActionBroadcast broadcast;
    moe::PropertyBag onlyText;
    onlyText.set("m_nTextID", Variant::makeUInt32(0x7d1f));
    EXPECT_TRUE(broadcast.loadProperties(onlyText));
    EXPECT_EQ(broadcast.textId(), 0x7d1fu);
    EXPECT_EQ(broadcast.seconds(), 3);

    // Booleans load as int32 != 0 and save as 0/1.
    moe::PropertyBag ship;
    ship.set("TakeOff", Variant::makeInt32(5));
    ship.set("Land", Variant::makeInt32(0));
    ship.set("Crash", Variant::makeInt32(1));
    ship.set("ActionEntity", Variant::makeUInt32(0x300));
    MAActionDropShip dropShip;
    EXPECT_TRUE(dropShip.loadProperties(ship));
    EXPECT_TRUE(dropShip.takeOff());
    EXPECT_FALSE(dropShip.land());
    EXPECT_TRUE(dropShip.crash());
    EXPECT_EQ(dropShip.entityUid(), 0x300u);
    moe::PropertyBag shipOut;
    dropShip.saveProperties(shipOut);
    EXPECT_EQ(shipOut.get("TakeOff", Variant()).asInt32(), 1);
    EXPECT_EQ(shipOut.get("Land", Variant()).type(), moe::VariantType::Int32);

    // Strings: up to the first NUL.
    moe::PropertyBag sound;
    sound.set("SoundEvent", Variant::makeString(std::string("RadioChatter\0junk", 17)));
    sound.set("InterruptableSound", Variant::makeInt32(0));
    sound.set("StopsMusic", Variant::makeInt32(1));
    MAActionSound action;
    EXPECT_TRUE(action.loadProperties(sound));
    EXPECT_EQ(action.soundEvent(), "RadioChatter");
    EXPECT_FALSE(action.interruptible());
    EXPECT_TRUE(action.interrupts());
    EXPECT_TRUE(action.stopsMusic());
    // MA 0x0016d570: the sound's flags default to the constants 1, 1 and 0,
    // not to their current values, so a bag without them resets them.
    moe::PropertyBag soundNameOnly;
    soundNameOnly.set("SoundEvent", Variant::makeString("Other"));
    action.setInterrupts(false);
    EXPECT_TRUE(action.loadProperties(soundNameOnly));
    EXPECT_TRUE(action.interruptible());
    EXPECT_TRUE(action.interrupts());
    EXPECT_FALSE(action.stopsMusic());

    moe::PropertyBag movie;
    movie.set("Movie", Variant::makeString("Movie\\Clip.mgv"));
    movie.set("Target", Variant::makeString("Screen"));
    MAActionMovie m;
    m.loadProperties(movie);
    EXPECT_EQ(m.movie(), "Movie\\Clip.mgv");
    EXPECT_EQ(m.target(), "Screen");
    moe::PropertyBag zone;
    zone.set("NextMission", Variant::makeString("\\Missions\\Mission02.wdf"));
    MAActionNewZone z;
    z.loadProperties(zone);
    EXPECT_EQ(z.nextMission(), "\\Missions\\Mission02.wdf");

    moe::PropertyBag camera;
    camera.set("Delay", Variant::makeFloat(1.5f));
    MAActionCamera c;
    c.loadProperties(camera);
    EXPECT_EQ(c.delay(), 1.5f);

    // The response's save order differs from its load order; both name the
    // same keys.
    MAActionResponse response;
    response.setSetUid(7);
    response.setEntityUid(8);
    response.setActivateResponse(false);
    moe::PropertyBag r;
    response.saveProperties(r);
    ASSERT_EQ(r.entries().size(), 3u);
    EXPECT_EQ(r.entries()[0].hash, moe::PropertyBag::hashKey("ResponseSet"));
    EXPECT_EQ(r.entries()[1].hash, moe::PropertyBag::hashKey("ResponseActivate"));
    EXPECT_EQ(r.entries()[2].hash, moe::PropertyBag::hashKey("ActionEntity"));
    MAActionResponse back;
    back.loadProperties(r);
    EXPECT_EQ(back.setUid(), 7u);
    EXPECT_EQ(back.entityUid(), 8u);
    EXPECT_FALSE(back.activateResponse());
}

// CopyFrom (slot 14): most classes copy their fields only without
// keepIdentity; MA 0x00169190, 0x0016a1f0, 0x0016c000, 0x0016db10 and
// 0x0016e1e0 copy them whatever keepIdentity says; MA 0x0016a750 copies
// nothing of its own; MA 0x00169820 sets ShowKillEffect from src's entity
// UID.
TEST(Actions, CopyFromRules) {
    MAActionAI src;
    src.setSetUid(1);
    src.setEntityUid(2);
    src.setEnable(true);
    MAActionAI kept;
    kept.copyFrom(src, true);
    EXPECT_EQ(kept.setUid(), 0u);
    EXPECT_FALSE(kept.enable());
    MAActionAI copied;
    copied.copyFrom(src, false);
    EXPECT_EQ(copied.setUid(), 1u);
    EXPECT_EQ(copied.entityUid(), 2u);
    EXPECT_TRUE(copied.enable());

    MAActionMissionVariableSet var;
    var.setVariable(4);
    var.setState(true);
    MAActionMissionVariableSet varCopy;
    varCopy.copyFrom(var, true);
    EXPECT_EQ(varCopy.variable(), 4);
    EXPECT_TRUE(varCopy.state());

    MAActionMoeEFX fx;
    fx.setEffectId(0x55);
    MAActionMoeEFX fxCopy;
    fxCopy.copyFrom(fx, true);
    EXPECT_EQ(fxCopy.effectId(), 0x55u);

    MAActionGameCondition cond;
    cond.setCondition(2);
    MAActionGameCondition condCopy;
    condCopy.copyFrom(cond, true);
    EXPECT_EQ(condCopy.condition(), 2);

    MAActionMovie movie;
    movie.setMovie("a.mgv");
    movie.setTarget("t");
    MAActionMovie movieCopy;
    movieCopy.copyFrom(movie, true);
    EXPECT_EQ(movieCopy.movie(), "a.mgv");
    EXPECT_EQ(movieCopy.target(), "t");

    MAActionSound sound;
    sound.setSoundEvent("Event");
    sound.setInterruptible(false);
    MAActionSound soundCopy;
    soundCopy.copyFrom(sound, true);
    EXPECT_EQ(soundCopy.soundEvent(), "Event"); // always
    EXPECT_TRUE(soundCopy.interruptible());     // only without keepIdentity
    soundCopy.copyFrom(sound, false);
    EXPECT_FALSE(soundCopy.interruptible());

    MAActionCamera camera;
    camera.setDelay(3.0f);
    MAActionCamera cameraCopy;
    cameraCopy.copyFrom(camera, false);
    EXPECT_EQ(cameraCopy.delay(), 0.0f);

    MAActionRemoveEntity remove;
    remove.setShowKillEffect(true);
    remove.setEntityUid(0);
    MAActionRemoveEntity removeCopy;
    removeCopy.copyFrom(remove, false);
    EXPECT_FALSE(removeCopy.showKillEffect()) << "src +0x78 is 0";
    remove.setShowKillEffect(false);
    remove.setEntityUid(9);
    removeCopy.copyFrom(remove, false);
    EXPECT_TRUE(removeCopy.showKillEffect()) << "src +0x78 is non-zero";

    // Another class's fields are not read (OpenMA).
    MAActionAttribute other;
    MAActionAI ai;
    ai.setSetUid(5);
    ai.copyFrom(other, false);
    EXPECT_EQ(ai.setUid(), 5u);
}

// MA 0x00169a00: slot 12 of RemoveEntity and Attribute remaps both UIDs.
TEST(Actions, ReplaceSetMemberRemapsTheTargets) {
    MAActionRemoveEntity remove;
    remove.setSetUid(0x10);
    remove.setEntityUid(0x10);
    remove.replaceSetMember(0x10, 0x20);
    EXPECT_EQ(remove.setUid(), 0x20u);
    EXPECT_EQ(remove.entityUid(), 0x20u);
    MAActionAttribute attribute;
    attribute.setSetUid(0x11);
    attribute.setEntityUid(0x12);
    attribute.replaceSetMember(0x12, 0x30);
    EXPECT_EQ(attribute.setUid(), 0x11u);
    EXPECT_EQ(attribute.entityUid(), 0x30u);
}

// MA 0x00104640 MAActionNationWin::Execute: the own nation unless the flag
// is set and the source is a trigger; then the triggering entity's (none
// while MATrigger is pending: nothing changes).
TEST(Actions, NationWinNamesTheWinner) {
    MAActionNationWin action;
    action.setNation(3);
    MAActionNationWin::setWinningNation(0);
    action.perform(nullptr);
    EXPECT_EQ(MAActionNationWin::winningNation(), 3);
    action.setUseTriggerNation(true);
    action.setNation(4);
    FakeEntity notATrigger("MAMover");
    action.perform(&notATrigger);
    EXPECT_EQ(MAActionNationWin::winningNation(), 4);
    FakeEntity trigger("MATriggerRadius");
    action.setNation(9);
    action.perform(&trigger);
    EXPECT_EQ(MAActionNationWin::winningNation(), 4) << "no triggering entity: unchanged";
    MAActionNationWin::setWinningNation(0);
}

// MA 0x00165f40 MAActionSwitchModel::Execute: only a corporal whose node is
// a basic switch selects (SwitchNode::Select, unit E10, pending).
TEST(Actions, SwitchModelNeedsASwitchNode) {
    game::test::g29::registerUnits();
    MoeEntityLibrary lib;
    CorporalProbe corporal;
    join(lib, corporal);
    NodeProbe plain(SceneNodeType::Node);
    NodeProbe sw(SceneNodeType::SwitchBasic);
    MAActionSwitchModel action;
    join(lib, action);
    action.setEntityUid(corporal.uid());
    corporal.setNode(&plain);
    action.perform(nullptr);
    corporal.setNode(&sw);
    action.perform(nullptr);
    corporal.setNode(nullptr);
}

// MA 0x001665e0 MAActionBroadcast::Execute: the application's message 0 with
// the text and the seconds.
TEST(Actions, BroadcastPostsMessageZero) {
    RecordingApp app;
    MAActionBroadcast action;
    action.setTextId(0x7d1f);
    action.setSeconds(5);
    action.perform(nullptr);
    ASSERT_EQ(app.messages.size(), 1u);
    EXPECT_EQ(app.messages[0].message, 0);
    EXPECT_NE(app.messages[0].a, 0u);
    EXPECT_EQ(app.messages[0].b, 5u);
    World::destroy();
}

// MA 0x00168d30 MAActionPopupMenu::Execute: message 2 with the address of
// {caption, body, +0x7c} and 0; nothing without an application.
TEST(Actions, PopupMenuPostsMessageTwo) {
    MAActionPopupMenu action;
    action.setCaptionTextId(0x100);
    action.setBodyTextId(0x200);
    action.perform(nullptr); // no application: nothing
    RecordingApp app;
    PopupMenuMessage seen;
    app.onMessage = [&](int, std::uintptr_t a, std::uintptr_t) {
        seen = *reinterpret_cast<const PopupMenuMessage*>(a);
    };
    action.perform(nullptr);
    ASSERT_EQ(app.messages.size(), 1u);
    EXPECT_EQ(app.messages[0].message, 2);
    EXPECT_EQ(app.messages[0].b, 0u);
    EXPECT_EQ(seen.captionTextId, 0x100u);
    EXPECT_EQ(seen.bodyTextId, 0x200u);
    EXPECT_TRUE(seen.flag);
}

// MA 0x0016d920 MAActionMovie::Execute: message 1 with the movie and the
// target names.
TEST(Actions, MoviePostsMessageOne) {
    RecordingApp app;
    MAActionMovie action;
    action.setMovie("Movie\\Clip\\Clip.mgv");
    action.setTarget("Monitor");
    action.perform(nullptr);
    ASSERT_EQ(app.messages.size(), 1u);
    EXPECT_EQ(app.messages[0].message, 1);
    EXPECT_STREQ(reinterpret_cast<const char*>(app.messages[0].a), "Movie\\Clip\\Clip.mgv");
    EXPECT_STREQ(reinterpret_cast<const char*>(app.messages[0].b), "Monitor");
}

// MA 0x00168600 MAActionNation::Execute and MA 0x001682d0 SetEntityNation:
// the set's MAEntity members, then the entity, take the nation; a side
// nation (not 0 or 5) left is forgotten by MAGameState's tracked list.
TEST(Actions, NationChangesSetAndEntity) {
    game::test::g29::registerUnits();
    MoeEntityLibrary lib;
    auto* a = makeAs<MAEntity>(lib, "MAEntity");
    auto* b = makeAs<MAEntity>(lib, "MAEntity");
    auto* c = makeAs<MAEntity>(lib, "MAEntity");
    MoeEntity* plain = make(lib, "MoeEntity");
    a->setNation(1);
    b->setNation(5);
    MoeEntitySet* set = makeSet(lib, {a, b, plain});
    auto* action = makeAs<MAActionNation>(lib, "MAActionNation");
    action->setSetUid(set->uid());
    action->setEntityUid(c->uid());
    action->setNation(2);
    MAGameState& state = MAGameState::get();
    state.tracked() = {a->uid(), b->uid()};
    action->perform(nullptr);
    EXPECT_EQ(a->nation(), 2);
    EXPECT_EQ(b->nation(), 2);
    EXPECT_EQ(c->nation(), 2);
    EXPECT_EQ(state.tracked()[0], 0u) << "a left side 1: forgotten";
    EXPECT_EQ(state.tracked()[1], b->uid()) << "b's nation 5 is no side";
    state.tracked().clear();
}

// MA 0x00169b80 MAActionRemoveEntity::Execute and MA 0x00169950 RemoveOne:
// a corporal with ShowKillEffect is sent a destroyed message; any
// other entity, and every entity without ShowKillEffect, is marked for
// deletion, the entity first, then the set's members.
TEST(Actions, RemoveEntityMarksForDeletion) {
    game::test::g29::registerUnits();
    MoeEntityLibrary lib;
    MoeEntity* lone = make(lib, "MoeEntity");
    MoeEntity* m1 = make(lib, "MoeEntity");
    auto* corporal = makeAs<MACorporal>(lib, "MACorporal");
    MoeEntitySet* set = makeSet(lib, {m1, corporal});
    auto* action = makeAs<MAActionRemoveEntity>(lib, "MAActionRemoveEntity");
    action->setEntityUid(lone->uid());
    action->setSetUid(set->uid());
    action->perform(nullptr);
    ASSERT_EQ(lib.pendingDeletes().size(), 2u);
    EXPECT_EQ(lib.pendingDeletes()[0], lone->uid());
    EXPECT_EQ(lib.pendingDeletes()[1], m1->uid());
    EXPECT_FALSE(corporal->hasFlag(moe_flag::PendingDelete));
    action->setShowKillEffect(false);
    action->setEntityUid(0);
    action->perform(nullptr);
    EXPECT_TRUE(corporal->hasFlag(moe_flag::PendingDelete));
}

// The validate slots (MA 0x00167b00, 0x00168710, 0x00169ef0, 0x0016b3e0,
// 0x0016bd20, 0x0016caa0, 0x0016ee60): the named entity first, then the
// named set; the attribute's upgrade level.
TEST(Actions, ValidateNamesTheMissingTarget) {
    game::test::g29::registerUnits();
    MoeEntityLibrary lib;
    MoeEntity* present = make(lib, "MoeEntity");
    std::string error;

    auto* remove = makeAs<MAActionRemoveEntity>(lib, "MAActionRemoveEntity");
    EXPECT_TRUE(remove->validate(nullptr, error));
    remove->setSetUid(0x7777);
    remove->setEntityUid(0x7778);
    EXPECT_FALSE(remove->validate(nullptr, error));
    EXPECT_EQ(error, "Remove entity is not found in current database");
    remove->setEntityUid(present->uid());
    EXPECT_FALSE(remove->validate(nullptr, error));
    EXPECT_EQ(error, "Remove entity set is not found in current database");

    auto* response = makeAs<MAActionResponse>(lib, "MAActionResponse");
    response->setEntityUid(0x7778);
    EXPECT_FALSE(response->validate(nullptr, error));
    EXPECT_EQ(error, "AI Entity is not found in current database");
    response->setEntityUid(0);
    response->setSetUid(0x7777);
    EXPECT_FALSE(response->validate(nullptr, error));
    EXPECT_EQ(error, "Response set does not exist");

    auto* ship = makeAs<MAActionDropShip>(lib, "MAActionDropShip");
    ship->setEntityUid(0x7778);
    EXPECT_FALSE(ship->validate(nullptr, error));
    EXPECT_EQ(error, "DropShip Entity is not found in current database");

    auto* lights = makeAs<MAActionLights>(lib, "MAActionLights");
    lights->setSetUid(0x7777);
    EXPECT_FALSE(lights->validate(nullptr, error));
    EXPECT_EQ(error, "Light set does not exist");

    auto* nation = makeAs<MAActionNation>(lib, "MAActionNation");
    nation->setSetUid(0x7777);
    EXPECT_FALSE(nation->validate(nullptr, error));
    EXPECT_EQ(error, "Nation set does not exist");

    auto* ai = makeAs<MAActionAI>(lib, "MAActionAI");
    ai->setSetUid(0x7777);
    EXPECT_FALSE(ai->validate(nullptr, error));
    EXPECT_EQ(error, "AI enable/disable set does not exist");

    auto* attribute = makeAs<MAActionAttribute>(lib, "MAActionAttribute");
    attribute->setModifier(6);
    attribute->setDelta(2.5f);
    EXPECT_FALSE(attribute->validate(nullptr, error));
    EXPECT_EQ(error, "Minimum Weapon Upgrade Level must be set to 2 or 3!");
    attribute->setDelta(3.0f);
    EXPECT_TRUE(attribute->validate(nullptr, error));
    attribute->setEntityUid(0x7778);
    EXPECT_FALSE(attribute->validate(nullptr, error));
    EXPECT_EQ(error, "Attribute Entity is not found in current database");

    // The sound's check: with the ChatterBox pending no event is known, so it
    // passes (the original fails when the event IS known).
    auto* sound = makeAs<MAActionSound>(lib, "MAActionSound");
    sound->setSoundEvent("SomeEvent");
    EXPECT_TRUE(sound->validate(nullptr, error));
}

// MA 0x0016aa70 MAActionCamera::Activate: each child that is exactly a
// MoeEntityReference adds its target UID, again on each activation; MA
// 0x0016a870 Execute hands the list to the first camera when it is an
// MACamera.
TEST(Actions, CameraCollectsItsReferences) {
    game::test::g29::registerUnits();
    MoeEntityLibrary lib;
    auto* action = makeAs<MAActionCamera>(lib, "MAActionCamera");
    auto* camera = makeAs<MACameraPan>(lib, "MACameraPan"); // unit G15
    auto* r1 = makeAs<MoeEntityReference>(lib, "MoeEntityReference");
    r1->setReferenceUid(camera->uid());
    MoeEntity* other = make(lib, "MoeEntity");
    auto* r2 = makeAs<MoeEntityReference>(lib, "MoeEntityReference");
    r2->setReferenceUid(0x4444);
    r1->attachTo(action, true);
    other->attachTo(action, true);
    r2->attachTo(action, true);
    EXPECT_TRUE(action->activate());
    ASSERT_EQ(action->cameras().size(), 2u);
    EXPECT_EQ(action->cameras()[0], camera->uid());
    EXPECT_EQ(action->cameras()[1], 0x4444u);
    EXPECT_TRUE(action->activate());
    EXPECT_EQ(action->cameras().size(), 4u) << "not emptied first";
    // A delay of 0 starts the sequence at once in slot 0 (MACamera slot 27,
    // MA 0x0013fff0, then slot 26).
    action->perform(nullptr);
    EXPECT_TRUE(camera->sequenceRunning());
    EXPECT_EQ(camera->sequence(), &action->cameras());
    EXPECT_EQ(camera->sequenceIndex(), 0);
    EXPECT_EQ(camera->slot(), 0);
    EXPECT_EQ(CameraManager::get().slot(0).activeUid, camera->uid());
    engine::MoeMsgQueue::get().clear(); // the camera's message to its (missing) parent
    CameraManager::destroy();
}

// MA 0x0016c650 ApplyLightAction through MA 0x0016c7e0 Execute: 0/1 the
// disabled flag, 2/3 the lights-on flag; non-corporals untouched.
TEST(Actions, LightsSwitchTheCorporalsLights) {
    game::test::g29::registerUnits();
    MoeEntityLibrary lib;
    auto* corporal = makeAs<MACorporal>(lib, "MACorporal");
    MoeEntity* plain = make(lib, "MoeEntity");
    MoeEntitySet* set = makeSet(lib, {corporal, plain});
    auto* action = makeAs<MAActionLights>(lib, "MAActionLights");
    action->setSetUid(set->uid());
    const auto flags = [&] { return corporal->corporalFlags(); };
    action->setAction(3);
    action->perform(nullptr);
    EXPECT_NE(flags() & corporal_flag::LightsOn, 0u);
    action->setAction(2);
    action->perform(nullptr);
    EXPECT_EQ(flags() & corporal_flag::LightsOn, 0u);
    action->setAction(1);
    action->perform(nullptr);
    EXPECT_NE(flags() & corporal_flag::LightsDisabled, 0u);
    action->setAction(0);
    action->perform(nullptr);
    EXPECT_EQ(flags() & corporal_flag::LightsDisabled, 0u);
    const std::uint32_t before = flags();
    action->setAction(4);
    action->perform(nullptr);
    EXPECT_EQ(flags(), before);
}

// MA 0x0016b950 MAActionResponse::Execute: corporals with respond states
// request state 1 (activate) or 2 (deactivate); others are skipped.
TEST(Actions, ResponseRequestsRespondStates) {
    game::test::g29::registerUnits();
    MoeEntityLibrary lib;
    CorporalProbe withStates;
    CorporalProbe without;
    join(lib, withStates);
    join(lib, without);
    MoeEntity tree;
    withStates.setModifierTree(&tree);
    without.setModifierTree(&tree);
    withStates.setCorporalFlags(withStates.corporalFlags() | corporal_flag::HasRespondStates);
    without.setCorporalFlags(without.corporalFlags() & ~corporal_flag::HasRespondStates);
    withStates.setRespond(2);
    MAActionResponse action;
    join(lib, action);
    action.setEntityUid(withStates.uid());
    action.perform(nullptr);
    EXPECT_EQ(withStates.requested(), 1);
    MoeEntitySet* set = makeSet(lib, {&without});
    action.setEntityUid(0);
    action.setSetUid(set->uid());
    action.perform(nullptr);
    EXPECT_EQ(without.requested(), 0);
    withStates.setRespond(1);
    action.setActivateResponse(false);
    action.setSetUid(0);
    action.setEntityUid(withStates.uid());
    action.perform(nullptr);
    EXPECT_EQ(withStates.requested(), 2);
    withStates.setModifierTree(nullptr);
    without.setModifierTree(nullptr);
}

// MA 0x0016af80 MAActionAI::Execute: spawners (MASpawner::SetEnabled, MA
// 0x00119280), movers' AI objects and triggers, by class (the AI objects'
// unit is pending).
TEST(Actions, AIDispatchesByClass) {
    game::test::g29::registerUnits();
    MoeEntityLibrary lib;
    auto* spawner = makeAs<MASpawner>(lib, "MASpawner");
    spawner->setEnabled(false);
    // A mover (unit G07) without a brain (MAMover's slot 42 answers none; the
    // brains are unit G11's): the action leaves it alone.
    auto* mover = makeAs<MAMover>(lib, "MAMover");
    MATriggerTimer trigger;
    join(lib, trigger);
    MoeEntitySet* set = makeSet(lib, {spawner, mover});
    MAActionAI action;
    join(lib, action);
    action.setSetUid(set->uid());
    action.setEntityUid(trigger.uid());
    action.setEnable(true);
    action.perform(nullptr);
    EXPECT_TRUE(spawner->enabled());
    EXPECT_EQ(mover->brain(), nullptr);
    EXPECT_TRUE(trigger.enabled());
}

// MA 0x0016e7a0, modifier 2: float(frameDt * delta + heat) floored at 0 and
// capped at the capacity; a NaN sum gives the capacity.
TEST(Actions, AttributeHeatClamp) {
    EXPECT_EQ(MAActionAttribute::heatAfter(0.5, 10.0f, 20.0f, 100.0f), 25.0f);
    EXPECT_EQ(MAActionAttribute::heatAfter(0.5, -100.0f, 20.0f, 100.0f), 0.0f);
    EXPECT_EQ(MAActionAttribute::heatAfter(1.0, 500.0f, 20.0f, 100.0f), 100.0f);
    EXPECT_EQ(MAActionAttribute::heatAfter(1.0, std::numeric_limits<float>::quiet_NaN(), 20.0f, 100.0f),
              100.0f);
    // The sum is rounded to float once: 1/30 s * 3 + 0.1f.
    const double dt = 1001.0 / 30000.0;
    const float expect = static_cast<float>(dt * 3.0 + static_cast<double>(0.1f));
    EXPECT_EQ(bits(MAActionAttribute::heatAfter(dt, 3.0f, 0.1f, 100.0f)), bits(expect));
}

// MA 0x0016eb00 Execute and MA 0x0016e7a0 Apply: the entity, then the set's
// members; Invulnerable sets MAEntity +0x94 from delta != 0 (NaN counts as
// non-zero).
TEST(Actions, AttributeInvulnerable) {
    game::test::g29::registerUnits();
    MoeEntityLibrary lib;
    auto* a = makeAs<MAEntity>(lib, "MAEntity");
    auto* b = makeAs<MAEntity>(lib, "MAEntity");
    MoeEntitySet* set = makeSet(lib, {b});
    auto* action = makeAs<MAActionAttribute>(lib, "MAActionAttribute");
    action->setModifier(3);
    action->setDelta(1.0f);
    action->setEntityUid(a->uid());
    action->setSetUid(set->uid());
    action->perform(nullptr);
    EXPECT_TRUE(a->indestructible());
    EXPECT_TRUE(b->indestructible());
    action->setDelta(-0.0f);
    action->perform(nullptr);
    EXPECT_FALSE(a->indestructible());
    EXPECT_FALSE(b->indestructible());
    action->setDelta(std::numeric_limits<float>::quiet_NaN());
    action->setSetUid(0);
    action->perform(nullptr);
    EXPECT_TRUE(a->indestructible());
    // Without targets the trigger's triggering entity (none while pending).
    action->setEntityUid(0);
    FakeEntity trigger("MATriggerRadius");
    action->perform(&trigger);
}

// MA 0x0016d010 MAActionSound::Execute and MA 0x0016ce10
// StopInterruptibleSounds: an interrupting sound empties the list first; an
// interruptible one's handle joins it; no event, nothing.
TEST(Actions, SoundKeepsTheInterruptibleList) {
    MAActionSound::stopInterruptibleSounds();
    MAActionSound quiet;
    quiet.perform(nullptr);
    EXPECT_TRUE(MAActionSound::interruptibleSounds().empty());
    MAActionSound a;
    a.setSoundEvent("Radio1");
    a.setInterrupts(false);
    a.perform(nullptr);
    a.perform(nullptr);
    EXPECT_EQ(MAActionSound::interruptibleSounds().size(), 2u);
    MAActionSound b;
    b.setSoundEvent("Radio2");
    b.perform(nullptr); // interrupts, interruptible
    EXPECT_EQ(MAActionSound::interruptibleSounds().size(), 1u);
    MAActionSound c;
    c.setSoundEvent("Cue");
    c.setInterrupts(false);
    c.setInterruptible(false);
    c.perform(nullptr);
    EXPECT_EQ(MAActionSound::interruptibleSounds().size(), 1u);
    MAActionSound::stopInterruptibleSounds();
    EXPECT_TRUE(MAActionSound::interruptibleSounds().empty());
}

// MA 0x0016a300 (slot 11): without an effect id, true; with an id the
// template library does not hold, the spawn fails and the answer is false.
TEST(Actions, MoeEFXPreloadsItsEffect) {
    game::test::g29::registerUnits();
    World::destroy();
    MoeEntityLibrary templates;
    MoeEntityLibrary lib;
    lib.setTemplateLibrary(&templates);
    auto* action = makeAs<MAActionMoeEFX>(lib, "MAActionMoeEFX");
    EXPECT_TRUE(action->preActivate());
    action->setEffectId(0x9999);
    EXPECT_FALSE(action->preActivate());
    // Execute: only for a point trigger.
    FakeEntity timer("MATriggerTimer");
    action->perform(&timer);
    action->perform(nullptr);
    World::destroy();
}

// MA 0x00166e80, 0x001692d0, 0x0016c0f0, 0x0016e080, 0x00167580: the
// actions whose effects live in units not ported yet reach their stubs (the
// game condition is GameOptions' +0x11c, unit G03).
TEST(Actions, PendingTargetsAreReached) {
    game::test::g29::registerUnits();
    MoeEntityLibrary lib;
    MAActionStatInc stat;
    stat.setStat(-1);
    stat.setGlobalStat(2);
    stat.setAmount(5);
    stat.perform(nullptr);

    MAActionMissionVariableSet var;
    var.setVariable(29);
    var.perform(nullptr);

    MAActionGameCondition cond;
    cond.setCondition(2);
    cond.perform(nullptr);
    EXPECT_EQ(GameOptions::get().missionEndRequest(), 2); // +0x11c
    GameOptions::get().setMissionEndRequest(0);

    MAActionNewZone zone;
    zone.setNextMission("\\Missions\\Mission02.wdf");
    zone.perform(nullptr);

    // The drop ship's orders reach the flyer (MAFlyer +0x447, +0x446,
    // +0x445, unit G10).
    MAFlyer flyer;
    join(lib, flyer);
    MAActionDropShip ship;
    join(lib, ship);
    ship.setEntityUid(flyer.uid());
    ship.setOrders(true, false, true);
    ship.perform(nullptr);
    EXPECT_TRUE(flyer.orderTakeOff());
    EXPECT_FALSE(flyer.orderLand());
    EXPECT_TRUE(flyer.orderCrash());
}
