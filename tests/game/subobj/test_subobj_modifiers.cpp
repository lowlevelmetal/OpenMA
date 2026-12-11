// Unit G22: the sub-object modifier base (MAModSubObject), the effect
// modifier, the four respond classes and the model replacement, on synthetic
// entities and scene nodes. Each test names the original function whose rule
// it checks; the reference values are worked out from the listing by hand.
#include "SubObjTestSupport.h"
#include "core/Pending.h"
#include "engine/core/GameTimer.h"
#include "engine/core/Memory.h"
#include "engine/fx/FxSceneNode.h"
#include "engine/moe/MoeEntityModifier.h"
#include "engine/moe/MoeEntityReference.h"
#include "game/subobj/MAModModelReplace.h"
#include "game/subobj/MAModSubObjectEffect.h"
#include "game/subobj/MASubObjRespondEffect.h"
#include "game/subobj/MASubObjRespondRotate.h"
#include "game/subobj/MASubObjRespondSound.h"
#include "game/subobj/MASubObjRespondTranslate.h"
#include "moe/PropertyBag.h"

#include <bit>
#include <cmath>
#include <string>

using namespace ma;
using namespace ma::engine;
using namespace ma::game;
using game::test::make;
using game::test::makeAs;
using game::test::Probe;
using moe::Variant;

namespace {

// The game clock at `ms` (Timer::Reset half a millisecond later, so that the
// truncation to whole milliseconds gives `ms` now and after later steps).
void setGameTime(std::uint32_t ms) {
    gameTimer().reset((static_cast<double>(ms) + 0.5) / 1000.0);
    ASSERT_EQ(gameTimer().gameTimeMs(), ms);
}

// A target the modifiers find through the library's UID map; clearing the
// MoeEntity flag 0x100 makes it an entity with hit points.
MoeEntity* makeTarget(MoeEntityLibrary& lib, bool withHitPoints) {
    MoeEntity* t = make(lib, "MoeEntity");
    if (withHitPoints)
        t->setFlags(t->flags() & ~moe_flag::Flag100);
    return t;
}

} // namespace

// MA 0x00235730.. StaticInit_Register_*: the factories are attached in their
// classes' slots, and the library makes each class (not a stand-in).
TEST(SubObjModifiers, FactoriesMakeTheirClasses) {
    game::test::registerUnits();
    const char* const names[] = {"MAModSubObject",       "MAModSubObjectEffect",  "MASubObjRespondEffect",
                                 "MASubObjRespondSound", "MASubObjRespondRotate", "MASubObjRespondTranslate",
                                 "MAModModelReplace"};
    MoeEntityLibrary lib;
    for (const char* name : names) {
        EXPECT_NE(registry().moeFactory(classId(name)), nullptr) << name;
        MoeEntity* e = lib.createEntity(classId(name));
        ASSERT_TRUE(e) << name;
        EXPECT_TRUE(e->isExactly(classId(name))) << name;
        EXPECT_EQ(e->standInFor(), 0u) << name;
        EXPECT_TRUE(e->isKindOf(classId("MoeEntityModifier"))) << name;
    }
}

// MA 0x001225f0 MAModSubObject::MAModSubObject and the subclasses'
// constructors (0x00120f40, 0x00142d60, 0x00143640, 0x001442f0, 0x00144f90).
TEST(SubObjModifiers, ConstructorsSetTheOriginalDefaults) {
    MAModSubObject base;
    EXPECT_EQ(base.resourceType(), 0);
    EXPECT_FALSE(base.targetIsMech());
    EXPECT_EQ(base.armorLocation(), -1);
    EXPECT_EQ(base.minHeating(), 0);
    EXPECT_EQ(base.maxHeating(), 100);
    EXPECT_FALSE(base.listening());
    EXPECT_TRUE(base.bindPending());
    EXPECT_FALSE(base.wasInRange());
    EXPECT_TRUE(base.hasFlag(moe_flag::Flag100));
    EXPECT_FALSE(base.hasFlag(moe_flag::Templated));
    EXPECT_FALSE(base.respondCapable());
    EXPECT_EQ(base.minDamagePercent(), 0);
    EXPECT_EQ(base.maxDamagePercent(), 100);

    MAModSubObjectEffect effect;
    EXPECT_EQ(effect.effect(), nullptr);
    EXPECT_TRUE(effect.effectFile().empty());
    EXPECT_EQ(effect.state(), 0u);
    EXPECT_FALSE(effect.respondCapable());

    MASubObjRespondEffect respondEffect;
    EXPECT_TRUE(respondEffect.respondCapable());

    // MA 0x00143640: the sound's constructor leaves it not respond-capable.
    MASubObjRespondSound sound;
    EXPECT_FALSE(sound.respondCapable());
    EXPECT_EQ(sound.minDist(), 1.0f);
    EXPECT_EQ(sound.maxDist(), 1000.0f);
    EXPECT_TRUE(sound.overrideDist());
    EXPECT_EQ(sound.voice(), nullptr);

    MASubObjRespondRotate rotate;
    EXPECT_TRUE(rotate.respondCapable());
    EXPECT_EQ(rotate.translateTime(), 1u);
    EXPECT_EQ(rotate.translateDelay(), 0u);

    MASubObjRespondTranslate translate;
    EXPECT_TRUE(translate.respondCapable());
    EXPECT_EQ(translate.translateTime(), 1u);
}

// The literal slots: type names (slot 4), target labels (slot 21) and help
// texts (slot 22). MA 0x00142de0 serves MASubObjRespondEffect too.
TEST(SubObjModifiers, NamesLabelsAndHelpTexts) {
    MAModSubObject base;
    EXPECT_STREQ(base.typeName(), "MAModSubObject");
    EXPECT_STREQ(base.targetLabel(), "null - Node");
    MAModSubObjectEffect effect;
    EXPECT_STREQ(effect.typeName(), "MAModSubObjectEffect");
    EXPECT_STREQ(effect.targetLabel(), "EFX - Node");
    EXPECT_STREQ(effect.helpText(), "No description is available");

    MASubObjRespondEffect respondEffect;
    EXPECT_STREQ(respondEffect.targetLabel(), "<Response> Effect: None");
    respondEffect.setRespondState(1);
    EXPECT_STREQ(respondEffect.targetLabel(), "<Response> Effect: Activate");
    respondEffect.setRespondState(2);
    EXPECT_STREQ(respondEffect.targetLabel(), "<Response> Effect: Deactivate");
    respondEffect.setRespondState(5);
    EXPECT_STREQ(respondEffect.targetLabel(), "<Response> Effect: ");
    EXPECT_STREQ(respondEffect.helpText(), "Rotates a sub object in response to a game state");

    MASubObjRespondSound sound;
    sound.setRespondState(1);
    EXPECT_STREQ(sound.targetLabel(), "<Response> Sound: Activate");
    EXPECT_STREQ(sound.helpText(), "Plays a sound during a response from a game state");
    MASubObjRespondRotate rotate;
    EXPECT_STREQ(rotate.targetLabel(), "<Response> Rotate: None");
    EXPECT_STREQ(rotate.helpText(), "Rotates a sub object in response to a game state");
    MASubObjRespondTranslate translate;
    translate.setRespondState(2);
    EXPECT_STREQ(translate.targetLabel(), "<Response> Translate: Deactivate");
    EXPECT_STREQ(translate.helpText(), "Translates the object in response to a game state");

    MAModModelReplace replace;
    replace.setModelName("Mech_Atlas");
    EXPECT_STREQ(replace.targetLabel(), "Model Replacement: Mech_Atlas");
}

// MA 0x00121b50 MAModSubObjectEffect::LoadProperties, MA 0x00122fe0
// MAModSubObject::LoadProperties: the keys, and a non-zero Delay moved into
// the schedule's StartTime with TimingFlags bit 0.
TEST(SubObjModifiers, EffectLoadsItsKeysAndMovesTheDelay) {
    moe::PropertyBag bag;
    bag.set("EffectFile", Variant::makeString("Effects\\Smoke.cfx"));
    bag.set("Offset", Variant::makeVec3(Vec3{1.0f, 2.5f, -3.0f}));
    bag.set("StartTime", Variant::makeUInt32(250));
    bag.set("Delay", Variant::makeUInt32(1500));
    bag.set("RainOnly", Variant::makeInt32(1));
    bag.set("Kill", Variant::makeInt32(7));
    bag.set("AliveTimeMin", Variant::makeUInt32(100));
    bag.set("AliveTimeMax", Variant::makeUInt32(200));
    bag.set("DeadTimeMin", Variant::makeUInt32(300));
    bag.set("DeadTimeMax", Variant::makeUInt32(400));
    bag.set("ResourceType", Variant::makeInt32(3));
    bag.set("MinHeating", Variant::makeInt32(20));
    bag.set("MaxHeating", Variant::makeInt32(60));
    bag.set("SubObjectName", Variant::makeString("joint_Gun"));
    bag.set("MinDamagePercent", Variant::makeInt32(0));
    bag.set("MaxDamagePercent", Variant::makeInt32(30));
    bag.set("TimingFlags", Variant::makeUInt32(2));

    MAModSubObjectEffect m;
    m.loadProperties(bag);
    EXPECT_EQ(m.effectFile(), "Effects\\Smoke.cfx");
    EXPECT_EQ(m.offset().x, 1.0f);
    EXPECT_EQ(m.offset().y, 2.5f);
    EXPECT_EQ(m.offset().z, -3.0f);
    EXPECT_EQ(m.startTimeKey(), 250u);
    EXPECT_EQ(m.delay(), 1500u);
    EXPECT_TRUE(m.rainOnly());
    EXPECT_TRUE(m.kill());
    EXPECT_EQ(m.aliveTimeMin(), 100u);
    EXPECT_EQ(m.aliveTimeMax(), 200u);
    EXPECT_EQ(m.deadTimeMin(), 300u);
    EXPECT_EQ(m.deadTimeMax(), 400u);
    EXPECT_EQ(m.resourceType(), 3);
    EXPECT_EQ(m.minHeating(), 20);
    EXPECT_EQ(m.maxHeating(), 60);
    EXPECT_EQ(m.subObjectName(), "joint_Gun");
    EXPECT_EQ(m.maxDamagePercent(), 30);
    // The delay wins over the base's StartTime and sets bit 0.
    EXPECT_EQ(m.startTime(), 1500u);
    EXPECT_EQ(m.timingFlags(), 3u);

    // Without a delay the schedule keeps the StartTime key.
    moe::PropertyBag plain;
    plain.set("StartTime", Variant::makeUInt32(400));
    MAModSubObjectEffect n;
    n.loadProperties(plain);
    EXPECT_EQ(n.startTime(), 400u);
    EXPECT_EQ(n.startTimeKey(), 400u);
    EXPECT_EQ(n.timingFlags(), 0u);
}

// MA 0x00121530 MAModSubObjectEffect::SaveProperties: Delay is written from
// the schedule's StartTime (+0x74); RainOnly and Kill as int32. The effect's
// own StartTime key (+0x108) is set first, so the base's StartTime written
// later is refused (MA 0x000718f0 PropertyBag::Set keeps the first value).
TEST(SubObjModifiers, EffectSavesWhatItLoads) {
    moe::PropertyBag in;
    in.set("EffectFile", Variant::makeString("fx.cfx"));
    in.set("Delay", Variant::makeUInt32(900));
    in.set("RainOnly", Variant::makeInt32(1));
    in.set("AliveTimeMax", Variant::makeUInt32(42));
    MAModSubObjectEffect m;
    m.loadProperties(in);
    moe::PropertyBag out;
    m.saveProperties(out);
    EXPECT_EQ(out.get("EffectFile", Variant()).asString(), "fx.cfx");
    EXPECT_EQ(out.get("Delay", Variant()).asUInt32(), 900u);
    EXPECT_EQ(out.get("RainOnly", Variant()).type(), moe::VariantType::Int32);
    EXPECT_EQ(out.get("RainOnly", Variant()).asInt32(), 1);
    EXPECT_EQ(out.get("Kill", Variant()).asInt32(), 0);
    EXPECT_EQ(out.get("AliveTimeMax", Variant()).asUInt32(), 42u);
    EXPECT_EQ(out.get("StartTime", Variant()).asUInt32(), 0u) << "the +0x108 copy, never loaded here";
    EXPECT_EQ(out.get("TimingFlags", Variant()).asUInt32(), 1u);
    EXPECT_EQ(out.get("ResourceType", Variant()).type(), moe::VariantType::Int32);
    EXPECT_EQ(out.get("MaxHeating", Variant()).asInt32(), 100);
}

// MA 0x001457d0 / 0x00145490 (translate), 0x00143db0 / 0x00143b20 (sound),
// 0x00165be0 / 0x00165b30 (model replacement), 0x001432b0 (respond effect).
TEST(SubObjModifiers, RespondClassesLoadTheirKeys) {
    moe::PropertyBag bag;
    bag.set("TranslateOffset", Variant::makeVec3(Vec3{0.0f, -12.0f, 4.0f}));
    bag.set("TranslateTime", Variant::makeUInt32(3000));
    bag.set("TranslateDelay", Variant::makeUInt32(500));
    bag.set("RespondState", Variant::makeInt32(1));
    MASubObjRespondTranslate t;
    t.loadProperties(bag);
    EXPECT_EQ(t.offset().y, -12.0f);
    EXPECT_EQ(t.offset().z, 4.0f);
    EXPECT_EQ(t.translateTime(), 3000u);
    EXPECT_EQ(t.translateDelay(), 500u);
    EXPECT_EQ(t.respondState(), 1);
    moe::PropertyBag saved;
    t.saveProperties(saved);
    EXPECT_EQ(saved.get("TranslateOffset", Variant()).asVec3().y, -12.0f);
    EXPECT_EQ(saved.get("TranslateTime", Variant()).asUInt32(), 3000u);

    MASubObjRespondRotate r;
    r.loadProperties(bag);
    EXPECT_EQ(r.translateTime(), 3000u);
    EXPECT_EQ(r.translateDelay(), 500u);

    moe::PropertyBag sound;
    sound.set("SoundResource", Variant::makeString(std::string("Gate\0junk", 9)));
    sound.set("SoundMinDist", Variant::makeFloat(5.5f));
    sound.set("SoundMaxDist", Variant::makeFloat(250.0f));
    sound.set("SoundOverrideDist", Variant::makeInt32(0));
    MASubObjRespondSound s;
    s.loadProperties(sound);
    EXPECT_EQ(s.soundResource(), "Gate");
    EXPECT_EQ(s.minDist(), 5.5f);
    EXPECT_EQ(s.maxDist(), 250.0f);
    EXPECT_FALSE(s.overrideDist());
    moe::PropertyBag soundOut;
    s.saveProperties(soundOut);
    EXPECT_EQ(soundOut.get("SoundMinDist", Variant()).type(), moe::VariantType::Float);
    EXPECT_EQ(soundOut.get("SoundOverrideDist", Variant()).type(), moe::VariantType::Int32);

    moe::PropertyBag replaceBag;
    replaceBag.set("ModelReplaceName", Variant::makeString("Bld_Tower_D"));
    MAModModelReplace replace;
    replace.loadProperties(replaceBag);
    EXPECT_EQ(replace.modelName(), "Bld_Tower_D");

    moe::PropertyBag fxBag;
    fxBag.set("EffectFile", Variant::makeString("respond.cfx"));
    MASubObjRespondEffect fx;
    fx.loadProperties(fxBag);
    EXPECT_EQ(fx.effectFile(), "respond.cfx");
}

// MA 0x00121470, 0x001225a0, 0x00143aa0, 0x00144270, 0x00165ad0: CopyFrom
// (template application). The effect copies its file whatever keepIdentity
// says; the sound and the model replacement only without it.
TEST(SubObjModifiers, CopyFromFollowsKeepIdentity) {
    MAModSubObjectEffect a;
    moe::PropertyBag bag;
    bag.set("EffectFile", Variant::makeString("a.cfx"));
    bag.set("Kill", Variant::makeInt32(1));
    bag.set("ResourceType", Variant::makeInt32(5));
    bag.set("MaxHeating", Variant::makeInt32(70));
    a.loadProperties(bag);
    MAModSubObjectEffect b;
    b.copyFrom(a, true);
    EXPECT_EQ(b.effectFile(), "a.cfx");
    EXPECT_TRUE(b.kill());
    EXPECT_EQ(b.resourceType(), 5);
    EXPECT_EQ(b.maxHeating(), 70);

    MASubObjRespondSound s1;
    moe::PropertyBag sb;
    sb.set("SoundResource", Variant::makeString("s"));
    sb.set("SoundMaxDist", Variant::makeFloat(9.0f));
    s1.loadProperties(sb);
    MASubObjRespondSound s2;
    s2.copyFrom(s1, true);
    EXPECT_TRUE(s2.soundResource().empty());
    EXPECT_EQ(s2.maxDist(), 1000.0f);
    s2.copyFrom(s1, false);
    EXPECT_EQ(s2.soundResource(), "s");
    EXPECT_EQ(s2.maxDist(), 9.0f);

    MAModModelReplace m1;
    m1.setModelName("x");
    MAModModelReplace m2;
    m2.copyFrom(m1, true);
    EXPECT_TRUE(m2.modelName().empty());
    m2.copyFrom(m1, false);
    EXPECT_EQ(m2.modelName(), "x");
}

// MA 0x00165950 MAModModelReplace::ResolveTemplate and MA 0x00121170 (the
// effect file is checked only when the file manager exists).
TEST(SubObjModifiers, ValidateNamesTheProblem) {
    MAModModelReplace replace;
    std::string error;
    EXPECT_FALSE(replace.validate(nullptr, error));
    EXPECT_EQ(error, "Model replacement does not specify a model");
    replace.setModelName("m");
    error.clear();
    EXPECT_TRUE(replace.validate(nullptr, error));

    MAModSubObjectEffect effect;
    effect.setEffectFile("missing.cfx");
    EXPECT_TRUE(effect.validate(nullptr, error)) << "no file manager singleton yet";
}

// MA 0x00122bf0 MAModSubObject::ShouldRun on entities that are not 'Mechs.
TEST(SubObjModifiers, ShouldRunGatesByTheTarget) {
    game::test::registerUnits();
    MoeEntityLibrary lib;
    Probe<MAModSubObject> m;
    m.join(lib);
    // No target: true.
    EXPECT_TRUE(m.shouldRun());

    // A target with MoeEntity's flag 0x100 (no hit points): true. Its model is
    // MACorporal's (pending: none), so IsNearAnyCamera counts it as near.
    MoeEntity* t = makeTarget(lib, false);
    m.setTarget(t);
    EXPECT_TRUE(m.shouldRun());

    // With hit points: the damage window against the health percent (100
    // while MAEntity is pending).
    t->setFlags(t->flags() & ~moe_flag::Flag100);
    EXPECT_TRUE(m.shouldRun());
    m.setDamageWindow(0, 30);
    EXPECT_FALSE(m.shouldRun());
    m.setDamageWindow(100, 100);
    EXPECT_TRUE(m.shouldRun());

    // A warning level is compared with the target's (slot 26: 0 pending).
    m.setWarningLevel(2);
    EXPECT_FALSE(m.shouldRun());
    m.setWarningLevel(0);

    // Disabled: false before anything else.
    m.setEnabled(false);
    EXPECT_FALSE(m.shouldRun());
}

// MA 0x00122990 MAModSubObject::IsNearAnyCamera: false without a library,
// true for an entity without a model.
TEST(SubObjModifiers, IsNearAnyCameraWithoutAModel) {
    MAModSubObject m;
    MoeEntity loose;
    EXPECT_FALSE(m.isNearAnyCamera(loose, 600.0f));
    MoeEntityLibrary lib;
    MoeEntity* inLibrary = make(lib, "MoeEntity");
    EXPECT_TRUE(m.isNearAnyCamera(*inLibrary, 600.0f));
}

// MA 0x00122b30 MAModSubObject::GetNode and MA 0x00122840 BindNode: the
// first call binds (find mode 2); without a target the modifier deletes
// itself, and a failed bind disables it.
TEST(SubObjModifiers, GetNodeBindsOnceAndDisablesOnFailure) {
    game::test::registerUnits();
    MoeEntityLibrary lib;
    auto* m = makeAs<MAModSubObject>(lib, "MAModSubObject");
    EXPECT_EQ(m->node(), nullptr);
    EXPECT_FALSE(m->bindPending());
    EXPECT_FALSE(m->enabled());
    EXPECT_TRUE(m->hasFlag(moe_flag::PendingDelete)) << "no target: SetPendingDelete(1)";
    ASSERT_EQ(lib.pendingDeletes().size(), 1u);
    EXPECT_EQ(lib.pendingDeletes()[0], m->uid());

    // With a target but no model (MACorporal pending): no delete, disabled.
    auto* withTarget = makeAs<MAModSubObject>(lib, "MAModSubObject");
    withTarget->setTarget(makeTarget(lib, true));
    EXPECT_EQ(withTarget->node(), nullptr);
    EXPECT_FALSE(withTarget->enabled());
    EXPECT_FALSE(withTarget->hasFlag(moe_flag::PendingDelete));
    // A second call does not bind again.
    withTarget->setEnabled(true);
    EXPECT_EQ(withTarget->node(), nullptr);
    EXPECT_TRUE(withTarget->enabled());
}

// MA 0x00122970 NodeListener::OnEvent: the node's destruction (event 2)
// unbinds and disables the modifier. MA 0x001226b0 OnRemove: the listener
// leaves the node.
TEST(SubObjModifiers, NodeListenerFollowsTheNode) {
    {
        Probe<MAModSubObject> m;
        auto* node = new SceneNode();
        m.bindTo(node);
        EXPECT_EQ(m.node(), node);
        EXPECT_EQ(node->observers().size(), 1u);
        node->destroyTree();
        EXPECT_EQ(m.boundNode(), nullptr);
        EXPECT_FALSE(m.listening());
        EXPECT_FALSE(m.enabledFlag());
    }
    {
        Probe<MAModSubObject> m;
        SceneNode node;
        m.bindTo(&node);
        m.onRemove();
        EXPECT_TRUE(node.observers().empty());
        EXPECT_FALSE(m.listening());
        EXPECT_EQ(m.boundNode(), &node) << "OnRemove keeps the pointer";
    }
    {
        // A node no longer active in its switch (flag bit 14) is unbound and
        // bound again with mode 1; the node it had is returned.
        game::test::registerUnits();
        MoeEntityLibrary lib;
        Probe<MAModSubObject> m;
        m.join(lib);
        m.setTarget(makeTarget(lib, true));
        SceneNode node;
        m.bindTo(&node);
        node.setFlags(node.flags() & ~node_flags::kActiveInSwitch);
        EXPECT_EQ(m.node(), &node);
        EXPECT_EQ(m.boundNode(), nullptr);
        EXPECT_TRUE(node.observers().empty());
    }
}

// MA 0x0015e750 MAModSubObject::StepClamp: the step uses the timer's double
// frame time, and the bounds are compared with the unrounded sum.
TEST(SubObjModifiers, StepClampComparesTheUnroundedSum) {
    gameTimer().reset(0.0);
    gameTimer().step(0.25, 1.0);
    ASSERT_EQ(gameTimer().frameDt(), 0.25);
    float v = 0.5f;
    EXPECT_FALSE(MAModSubObject::stepClamp(v, 1.0f, 1.0f, 0.0f, 1.0f));
    EXPECT_EQ(v, 0.75f);
    EXPECT_TRUE(MAModSubObject::stepClamp(v, 2.0f, 1.0f, 0.0f, 1.0f));
    EXPECT_EQ(v, 1.0f);
    EXPECT_TRUE(MAModSubObject::stepClamp(v, 8.0f, -1.0f, 0.0f, 1.0f));
    EXPECT_EQ(v, 0.0f);
    // 1.0 + 0.25e-9 rounds to 1.0f, but it is above the maximum before the
    // store: clamped, and the answer is true.
    float w = 1.0f;
    EXPECT_TRUE(MAModSubObject::stepClamp(w, 1e-9f, 1.0f, 0.0f, 1.0f));
    EXPECT_EQ(w, 1.0f);
}

// MA 0x00120710 MAModSubObjectEffect::Reset and MA 0x00120e70 Update with the
// effect cache pending: a start is pending, the loop flag follows the times,
// and without an effect from the cache the update answers false.
TEST(SubObjModifiers, EffectResetAndUpdateWithoutAnEffect) {
    game::test::registerUnits();
    setGameTime(1000);
    MoeEntityLibrary lib;
    Probe<MAModSubObjectEffect> m;
    m.join(lib);
    m.setEffectFile("fx.cfx");
    EXPECT_TRUE(m.activate());
    EXPECT_EQ(m.state(), MAModSubObjectEffect::kStartPending);
    EXPECT_TRUE(m.reschedulePending());

    moe::PropertyBag bag;
    bag.set("DeadTimeMin", Variant::makeUInt32(1));
    m.loadProperties(bag);
    EXPECT_TRUE(m.activate());
    EXPECT_EQ(m.state(), MAModSubObjectEffect::kStartPending | MAModSubObjectEffect::kLooping);

    // The cache gives no effect yet: false, the start still pending.
    EXPECT_FALSE(m.isActiveNow());
    EXPECT_EQ(m.state() & MAModSubObjectEffect::kStartPending, MAModSubObjectEffect::kStartPending);

    // Below 0x64000 bytes of free memory nothing is tried.
    const mem::MemoryStatus saved = mem::memoryStatus();
    mem::MemoryStatus low = saved;
    low.availablePhysical = 0x63fff;
    mem::setMemoryStatus(low);
    mem::newFrame();
    EXPECT_FALSE(m.isActiveNow());
    mem::setMemoryStatus(saved);
    mem::newFrame();

    // Without a file there is nothing to create: true.
    Probe<MAModSubObjectEffect> empty;
    empty.join(lib);
    EXPECT_TRUE(empty.activate());
    EXPECT_TRUE(empty.isActiveNow());
    EXPECT_EQ(empty.effect(), nullptr);
}

// MA 0x00120a20 AttachEffect, MA 0x00120ae0 StartEffect, MA 0x00120d40
// UpdateLoop and MA 0x00120b70 OnRemove, with an mgFX node without a
// sequencer (MA 0x0020eab0, the default one) as the effect: the modifier
// casts its effect to an mgFX node, so a plain scene node would be read past
// its end.
TEST(SubObjModifiers, EffectAttachesStartsLoopsAndReleases) {
    game::test::registerUnits();
    setGameTime(2000);
    MoeEntityLibrary lib;
    Probe<MAModSubObjectEffect> m;
    m.join(lib);
    moe::PropertyBag bag;
    bag.set("Offset", Variant::makeVec3(Vec3{0.0f, 1.5f, 0.0f}));
    bag.set("DeadTimeMin", Variant::makeUInt32(10)); // looping; no maxima: the toggles are "now"
    bag.set("Kill", Variant::makeInt32(1));
    m.loadProperties(bag);
    SceneNode bound;
    m.bindTo(&bound);
    SceneNode* fx = new engine::mgfx::SceneNode();
    m.setEffect(fx);
    EXPECT_TRUE(m.activate());

    // The first update attaches the effect under the node at the offset and
    // starts it: started and alive, the next toggle now.
    EXPECT_TRUE(m.isActiveNow());
    ASSERT_EQ(bound.children().size(), 1u);
    EXPECT_EQ(bound.children()[0], fx);
    EXPECT_EQ(fx->position().y, 1.5f);
    EXPECT_EQ(m.state(),
              MAModSubObjectEffect::kStarted | MAModSubObjectEffect::kAlive | MAModSubObjectEffect::kLooping);
    EXPECT_EQ(m.nextToggle(), 2000u);

    // Not past the toggle: nothing; past it: dead, then a start pending.
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(m.state() & MAModSubObjectEffect::kAlive, MAModSubObjectEffect::kAlive);
    gameTimer().step(0.010, 2.0);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(m.state() & (MAModSubObjectEffect::kAlive | MAModSubObjectEffect::kDead),
              MAModSubObjectEffect::kDead);
    EXPECT_EQ(m.nextToggle(), 2010u);
    gameTimer().step(0.010, 3.0);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(m.state() & MAModSubObjectEffect::kDead, 0u);
    EXPECT_EQ(m.state() & MAModSubObjectEffect::kStartPending, MAModSubObjectEffect::kStartPending);
    // The next update starts it again (attach again: still the one child).
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(m.state() & MAModSubObjectEffect::kAlive, MAModSubObjectEffect::kAlive);
    EXPECT_EQ(bound.children().size(), 1u);

    // OnRemove destroys the effect and the listener leaves the node.
    m.onRemove();
    EXPECT_EQ(m.effect(), nullptr);
    EXPECT_TRUE(bound.children().empty());
    EXPECT_TRUE(bound.observers().empty());
}

// MA 0x00120a20 AttachEffect without a bound node: the effect is destroyed.
TEST(SubObjModifiers, EffectWithoutANodeIsDestroyed) {
    Probe<MAModSubObjectEffect> m;
    MoeEntityLibrary lib;
    m.join(lib);
    m.setTarget(makeTarget(lib, true));
    m.setEffect(new engine::mgfx::SceneNode());
    m.attachEffect();
    EXPECT_EQ(m.effect(), nullptr);
    EXPECT_FALSE(m.enabled()) << "the failed bind disabled it";
}

// MA 0x00144580 MASubObjRespondRotate::Update, MA 0x001446a0 Begin and MA
// 0x001441c0 Deactivate: Euler angles from the node's at the start, the
// fraction at x87 precision, each angle rounded once.
TEST(SubObjModifiers, RespondRotateTurnsTheNode) {
    setGameTime(5000);
    SceneNode node;
    Transform start;
    start.setEuler(0x1.57cd34p+4f, 0.25f, -1.0f);
    node.setRotation(start);
    Probe<MASubObjRespondRotate> m;
    m.bindTo(&node);
    m.setOffset(Vec3{-0x1.609ca0p+4f, 1.0f, 2.0f});
    moe::PropertyBag bag;
    bag.set("TranslateTime", Variant::makeUInt32(1000));
    bag.set("TranslateDelay", Variant::makeUInt32(100));
    bag.set("RespondState", Variant::makeInt32(1));
    m.loadProperties(bag);
    m.setOffset(Vec3{-0x1.609ca0p+4f, 1.0f, 2.0f}); // TranslateRotation is pending (unit G13)

    // Not activated: a responding modifier waits.
    gameTimer().step(0.5, 2.0);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(node.rotation().flags(), start.flags());

    setGameTime(5000);
    m.activateRespond();
    EXPECT_TRUE(m.isActivated());
    EXPECT_EQ(m.beginTime(), 5000u);
    EXPECT_EQ(m.startAngles().x, 0x1.57cd34p+4f);
    EXPECT_FALSE(m.isDone());

    // Within the delay: nothing.
    gameTimer().step(0.099, 3.0);
    EXPECT_TRUE(m.isActiveNow());
    // 856 ms into the turn: t = 856/1000 (x87), each angle t * offset + start
    // rounded once (2.622866153717041, where rounding the product first gives
    // 2.622865676879883).
    setGameTime(5000 + 100 + 856);
    EXPECT_TRUE(m.isActiveNow());
    float yaw = 0.0f;
    float pitch = 0.0f;
    float roll = 0.0f;
    node.rotation().getEuler(&yaw, &pitch, &roll);
    EXPECT_EQ(yaw, static_cast<float>(0.856 * double(-0x1.609ca0p+4f) + double(0x1.57cd34p+4f)));
    EXPECT_EQ(std::bit_cast<std::uint32_t>(yaw), std::bit_cast<std::uint32_t>(2.622866153717041f));
    EXPECT_EQ(pitch, static_cast<float>(0.856 + 0.25));
    EXPECT_FALSE(m.isDone());

    // Past the duration: start + offset, done.
    setGameTime(5000 + 100 + 1001);
    EXPECT_TRUE(m.isActiveNow());
    node.rotation().getEuler(&yaw, &pitch, &roll);
    EXPECT_EQ(yaw, 0x1.57cd34p+4f + -0x1.609ca0p+4f);
    EXPECT_EQ(roll, 1.0f);
    EXPECT_TRUE(m.done());
    EXPECT_TRUE(m.isDone());

    // Deactivate: done, at start + offset, and no longer activated.
    m.deactivateRespond();
    EXPECT_FALSE(m.isActivated());
    EXPECT_TRUE(m.isDone());
}

// MA 0x001451d0 MASubObjRespondTranslate::Update: the x product stays on the
// x87 stack, the y and z products are stored as floats before the sum.
TEST(SubObjModifiers, RespondTranslateRoundsTheYAndZProducts) {
    setGameTime(10000);
    SceneNode node;
    const float s = 0x1.57cd34p+4f;
    const float o = -0x1.609ca0p+4f;
    node.setPosition(Vec3{s, s, s});
    Probe<MASubObjRespondTranslate> m;
    m.bindTo(&node);
    moe::PropertyBag bag;
    bag.set("TranslateOffset", Variant::makeVec3(Vec3{o, o, o}));
    bag.set("TranslateTime", Variant::makeUInt32(1000));
    m.loadProperties(bag);
    EXPECT_TRUE(m.activate());
    EXPECT_EQ(m.startPosition().x, s);
    setGameTime(10000 + 856);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(node.position().x, 2.622866153717041f);
    EXPECT_EQ(node.position().y, 2.622865676879883f);
    EXPECT_EQ(node.position().z, 2.622865676879883f);
    EXPECT_NE(node.position().x, node.position().y);
    // Not responding (state 0): no activation needed; past the end, done.
    setGameTime(10000 + 1001);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(node.position().x, o + s);
    EXPECT_TRUE(m.done());
    EXPECT_TRUE(m.isDone()) << "not activated";
}

// The respond helpers of unit E15 (MA 0x00214510 CountRespond, 0x00214540
// ActivateRespond, 0x00214560 CountRespondDone) over G22's respond classes:
// the sound is not respond-capable; the effect's Deactivate does nothing.
TEST(SubObjModifiers, RespondTreeCountsActivatesAndFinishes) {
    game::test::registerUnits();
    setGameTime(20000);
    MoeEntityLibrary lib;
    MoeEntity* root = make(lib, "MoeEntityReference");
    moe::PropertyBag state1;
    state1.set("RespondState", Variant::makeInt32(1));
    state1.set("TranslateTime", Variant::makeUInt32(100));
    MoeEntity* rotate = make(lib, "MASubObjRespondRotate");
    MoeEntity* translate = make(lib, "MASubObjRespondTranslate");
    MoeEntity* sound = make(lib, "MASubObjRespondSound");
    MoeEntity* effect = make(lib, "MASubObjRespondEffect");
    for (MoeEntity* e : {rotate, translate, sound, effect}) {
        e->loadProperties(state1);
        e->attachTo(root, true);
    }
    EXPECT_EQ(MoeEntitySubModifier::countRespond(*root, 1), 3);
    EXPECT_EQ(MoeEntitySubModifier::countRespondDone(*root, 1), 3) << "nothing activated yet";
    MoeEntitySubModifier::activateRespondTree(*root, 1);
    EXPECT_TRUE(static_cast<MASubObjRespondRotate*>(rotate)->isActivated());
    EXPECT_FALSE(static_cast<MASubObjRespondSound*>(sound)->isActivated());
    // The effect's IsDone is the base's (true); rotate and translate wait.
    EXPECT_EQ(MoeEntitySubModifier::countRespondDone(*root, 1), 1);
    setGameTime(20000 + 101);
    for (MoeEntity* e : {rotate, translate})
        static_cast<MAModSubObject*>(e)->isActiveNow();
    EXPECT_EQ(MoeEntitySubModifier::countRespondDone(*root, 1), 3);

    auto* fx = static_cast<MASubObjRespondEffect*>(effect);
    fx->deactivateRespond();
    EXPECT_TRUE(fx->isActivated()) << "MA 0x000117e0: nothing";
}

// MA 0x001434a0, 0x001434d0, 0x001434e0: without a voice (nothing creates
// one) Activate goes straight to Deactivate, which only clears the stopped
// byte: an activated sound never reports done.
TEST(SubObjModifiers, RespondSoundWithoutAVoiceNeverFinishes) {
    MASubObjRespondSound s;
    EXPECT_TRUE(s.isDone());
    s.activateRespond();
    EXPECT_TRUE(s.isActivated());
    EXPECT_FALSE(s.stopped());
    EXPECT_FALSE(s.isDone());
    EXPECT_TRUE(s.isActiveNow());
}

// MA 0x00149520 MAModSubObject::PrecacheEffect: true without a file; false
// for a file the ResourceCache cannot find (File::GetCrc gives 0, so
// MA 0x000fcc10 PreloadEffect fails), and the effect modifier's PreActivate
// with it.
TEST(SubObjModifiers, PrecacheEffectAnswersTrueWithoutAFile) {
    EXPECT_TRUE(MAModSubObject::precacheEffect(""));
    EXPECT_FALSE(MAModSubObject::precacheEffect("fx.cfx"));
    MAModSubObjectEffect m;
    m.setEffectFile("fx.cfx");
    EXPECT_FALSE(m.preActivate());
}

// MA 0x00145f00 (BindVertexShaderToMeshes): a node that is not an Object3D
// keeps the colour.
TEST(SubObjModifiers, BindVertexShaderLeavesOtherNodes) {
    SceneNode node;
    std::array<std::uint8_t, 4> colour{1, 2, 3, 4};
    MAModSubObject::bindVertexShaderToMeshes(&node, nullptr, colour, false);
    EXPECT_EQ(colour, (std::array<std::uint8_t, 4>{1, 2, 3, 4}));
    MAModSubObject::bindVertexShaderToMeshes(nullptr, nullptr, colour, true);
    EXPECT_EQ(colour, (std::array<std::uint8_t, 4>{1, 2, 3, 4}));
}

// MA 0x00120950 (slot 7): ShouldRun, then slot 23; MAModModelReplace's slot 23
// is always true.
TEST(SubObjModifiers, TickRunsTheGateThenTheWork) {
    game::test::registerUnits();
    setGameTime(30000);
    SceneNode node;
    Probe<MASubObjRespondTranslate> m;
    MoeEntityLibrary lib;
    m.join(lib);
    m.bindTo(&node);
    moe::PropertyBag bag;
    bag.set("TranslateOffset", Variant::makeVec3(Vec3{0.0f, 2.0f, 0.0f}));
    m.loadProperties(bag);
    EXPECT_TRUE(m.activate());
    setGameTime(30010);
    m.update(33);
    EXPECT_EQ(node.position().y, 2.0f) << "no target: ShouldRun lets it run";
    m.setEnabled(false);
    node.setPosition(Vec3{});
    m.update(33);
    EXPECT_EQ(node.position().y, 0.0f);

    MAModModelReplace replace;
    EXPECT_TRUE(replace.isActiveNow());
}
