// Unit G25: the tree rustle, terrain hit, position, kill entity, blend, state
// and scale modifiers (docs/parity/G25-subobj-modifiers-c.md), on synthetic
// entities and scene nodes. Each test names the original function whose rule
// it checks; the reference values are worked out from the listing by hand.
#include "SubObjTestSupport.h"
#include "core/Random.h"
#include "core/X87.h"
#include "engine/core/GameTimer.h"
#include "engine/fx/FxSceneNode.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/render/VertexShaderRef.h"
#include "engine/render/mgMesh.h"
#include "engine/scene/Object3D.h"
#include "game/mech/MAMover.h"
#include "game/mech/MechArmor.h"
#include "game/subobj/MAModSubObjectBlend.h"
#include "game/subobj/MAModSubObjectKillEntity.h"
#include "game/subobj/MAModSubObjectPosition.h"
#include "game/subobj/MAModSubObjectScale.h"
#include "game/subobj/MAModSubObjectState.h"
#include "game/subobj/MAModSubObjectTerrainHit.h"
#include "game/subobj/MAModSubObjectTreeRustle.h"
#include "game/subobj/ModifierShaders.h"
#include "game/world/GameRandom.h"
#include "moe/PropertyBag.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

using namespace ma;
using namespace ma::engine;
using namespace ma::game;
using game::test::make;
using game::test::Probe;
using moe::Variant;

namespace {

const char* const kG25Classes[] = {"MAModSubObjectTreeRustle", "MAModSubObjectTerrainHit",
                                   "MAModSubObjectPosition",   "MAModSubObjectKillEntity",
                                   "MAModSubObjectBlend",      "MAModSubObjectState",
                                   "MAModSubObjectScale"};

// The game clock at `ms` (Timer::Reset half a millisecond later, so that the
// truncation to whole milliseconds gives `ms`).
void setGameTime(std::uint32_t ms) {
    gameTimer().reset((static_cast<double>(ms) + 0.5) / 1000.0);
    ASSERT_EQ(gameTimer().gameTimeMs(), ms);
}

// A frame time of `dt` seconds for StepClamp (the timer's double frameDt).
void setFrameDt(double dt) {
    gameTimer().reset(0.0);
    gameTimer().step(dt, 1.0);
    ASSERT_EQ(gameTimer().frameDt(), dt);
}

// The game RNG reseeded with `seed`, and a reference stream in the same state.
MTRandom reseedGameRandom(std::uint32_t seed) {
    GameRandom::setSeedOverride(seed);
    GameRandom::destroy();
    (void)GameRandom::get();
    GameRandom::setSeedOverride(std::nullopt);
    MTRandom reference;
    reference.seed(seed);
    return reference;
}

// A node at `position` whose world matrix is up to date.
void placeNode(SceneNode& node, const Vec3& position) {
    node.setPosition(position);
    node.updateTransforms(true);
}

struct RustleProbe : Probe<MAModSubObjectTreeRustle> {
    void setShader(VertexShaderRef* shader) {
        shader->addRef();
        m_shader = shader;
    }
    void setMeshesBound(bool bound) { m_meshesBound = bound; }
};

} // namespace

// MA 0x00235e10.. StaticInit_Register_* (slots 233-239): the factories are
// attached, and the library makes each class (not a stand-in).
TEST(G25Modifiers, FactoriesMakeTheirClasses) {
    game::test::registerUnits();
    MoeEntityLibrary lib;
    for (const char* name : kG25Classes) {
        EXPECT_NE(registry().moeFactory(classId(name)), nullptr) << name;
        MoeEntity* e = lib.createEntity(classId(name));
        ASSERT_TRUE(e) << name;
        EXPECT_TRUE(e->isExactly(classId(name))) << name;
        EXPECT_EQ(e->standInFor(), 0u) << name;
        EXPECT_TRUE(e->isKindOf(classId("MAModSubObject"))) << name;
        EXPECT_EQ(e->classInfo()->name, std::string_view(name));
    }
}

// The constructors: MA 0x00158070, 0x001597d0, 0x0015a400, 0x0015b3f0,
// 0x0015bb90, 0x0015d530, 0x0015e1b0 (the dword constants read from the
// listing: 2.5, 40, 4, 0.1, 4, 3, 77, 128; 300 ms; 1.0).
TEST(G25Modifiers, ConstructorsSetTheOriginalDefaults) {
    MAModSubObjectTreeRustle rustle;
    EXPECT_FALSE(rustle.meshesBound());
    EXPECT_EQ(rustle.rustleFrequency(), 2.5f);
    EXPECT_EQ(rustle.rustleStiffness(), 40.0f);
    EXPECT_EQ(rustle.rustleScale().x, 4.0f);
    EXPECT_EQ(rustle.rustleScale().y, 0.1f);
    EXPECT_EQ(rustle.rustleScale().z, 4.0f);
    EXPECT_EQ(rustle.rampDistance(), 3.0f);
    EXPECT_EQ(rustle.minBrightness(), 77.0f);
    EXPECT_EQ(rustle.maxBrightness(), 128.0f);
    EXPECT_EQ(rustle.shader(), nullptr);

    MAModSubObjectTerrainHit hit;
    EXPECT_EQ(hit.effect(), nullptr);
    EXPECT_TRUE(hit.effectFile().empty());
    EXPECT_FALSE(hit.inContact());
    EXPECT_EQ(hit.triggerHeight(), 0.0f);
    EXPECT_EQ(hit.effectResetTime(), 300u);
    EXPECT_FALSE(hit.rainOnly());
    EXPECT_FALSE(hit.rainStarted());

    MAModSubObjectPosition position;
    EXPECT_EQ(position.offset().x, 0.0f);
    EXPECT_EQ(position.randMax().y, 0.0f);
    EXPECT_EQ(position.randMin().z, 0.0f);
    EXPECT_FALSE(position.loop());
    EXPECT_TRUE(position.captureOriginal());
    EXPECT_FALSE(position.played());
    EXPECT_EQ(position.delay(), 0u);

    MAModSubObjectKillEntity kill;
    EXPECT_EQ(kill.delay(), 0u);
    EXPECT_FALSE(kill.killBranchOnly());

    MAModSubObjectBlend blend;
    EXPECT_EQ(blend.maxAlpha(), 1.0f);
    EXPECT_EQ(blend.minAlpha(), 0.0f);
    EXPECT_EQ(blend.alphaDelta(), 0.0f);
    EXPECT_EQ(blend.curAlpha(), 1.0f);
    EXPECT_EQ(blend.curSign(), 1.0f);
    EXPECT_EQ(blend.randomModifier(), 0.0f);
    EXPECT_EQ(blend.origAlpha(), 1.0f);
    EXPECT_TRUE(blend.getOrigAlpha());
    EXPECT_FALSE(blend.pingPong() || blend.loop() || blend.useRandom() || blend.additive() ||
                 blend.resetPending());
    EXPECT_EQ(blend.startDelay(), 0u);

    MAModSubObjectState state;
    EXPECT_EQ(state.subObjState(), 0u);

    MAModSubObjectScale scale;
    for (const Vec3* v : {&scale.scale(), &scale.maxScale(), &scale.minScale(), &scale.curSign()}) {
        EXPECT_EQ(v->x, 1.0f);
        EXPECT_EQ(v->y, 1.0f);
        EXPECT_EQ(v->z, 1.0f);
    }
    EXPECT_EQ(scale.scaleDelta().x, 0.0f);
    EXPECT_EQ(scale.randomModifier().z, 0.0f);
    EXPECT_TRUE(scale.captureOriginal());
    EXPECT_FALSE(scale.pingPong() || scale.loop() || scale.useRandom() || scale.resetPending());

    // None of them is respond-capable; all take the sub-modifier's window.
    for (const MAModSubObject* m : std::initializer_list<const MAModSubObject*>{
             &rustle, &hit, &position, &kill, &blend, &state, &scale}) {
        EXPECT_FALSE(m->respondCapable());
        EXPECT_TRUE(m->hasFlag(moe_flag::Flag100));
        EXPECT_EQ(m->maxDamagePercent(), 100);
    }
}

// The literal slots: slot 4 (MA 0x00122450 for six of them, MA 0x0015d5b0
// for the state), slot 21 (0x001582c0, 0x001594c0, 0x0015a320, 0x0015b4e0,
// 0x0015bdb0, 0x0015d820, 0x0015e0a0) and slot 22 (0x00158100, 0x00149680,
// 0x00069c50, 0x0015d570, 0x0015de40).
TEST(G25Modifiers, NamesLabelsAndHelpTexts) {
    MAModSubObjectTreeRustle rustle;
    MAModSubObjectTerrainHit hit;
    MAModSubObjectPosition position;
    MAModSubObjectKillEntity kill;
    MAModSubObjectBlend blend;
    MAModSubObjectState state;
    MAModSubObjectScale scale;
    for (const MAModSubObject* m :
         std::initializer_list<const MAModSubObject*>{&rustle, &hit, &position, &kill, &blend, &scale})
        EXPECT_STREQ(m->typeName(), "MAModSubObject");
    EXPECT_STREQ(state.typeName(), "SubObject State");
    EXPECT_STREQ(rustle.targetLabel(), "Tree Rustle (VS) - Node");
    EXPECT_STREQ(hit.targetLabel(), "Terrain Hit Effect - Node");
    EXPECT_STREQ(position.targetLabel(), "Position Offset - Node");
    EXPECT_STREQ(kill.targetLabel(), "Kill - Entity");
    EXPECT_STREQ(blend.targetLabel(), "AlphaBlend - Node");
    EXPECT_STREQ(state.targetLabel(), "State - Node");
    EXPECT_STREQ(scale.targetLabel(), "Scale - Node");
    EXPECT_STREQ(rustle.helpText(), "Simulates tree rustling on the sub object");
    EXPECT_STREQ(hit.helpText(), "Plays an effect when the subobject collides with the terrain");
    EXPECT_STREQ(position.helpText(), "No description is available");
    EXPECT_STREQ(kill.helpText(), "No description is available");
    EXPECT_STREQ(blend.helpText(), "No description is available");
    EXPECT_STREQ(state.helpText(), "Set game specifc values to a sub object");
    EXPECT_STREQ(scale.helpText(), "Scales the sub object over time");
}

// The loaders MA 0x00158e30, 0x00159e80, 0x0015ae60, 0x0015b9d0, 0x0015cc40,
// 0x0015dd10, 0x0015f020 and the savers that mirror them: every key lands in
// its field, the delays move into StartTime with TimingFlags bit 0, and the
// savers write the schedule's StartTime back as the delay.
TEST(G25Modifiers, LoadersReadTheirKeysAndMoveTheDelay) {
    moe::PropertyBag bag;
    bag.set("RustleFrequency", Variant::makeFloat(1.25f));
    bag.set("RustleStiffness", Variant::makeFloat(20.0f));
    bag.set("RustleScaleX", Variant::makeFloat(1.0f));
    bag.set("RustleScaleY", Variant::makeFloat(2.0f));
    bag.set("RustleScaleZ", Variant::makeFloat(3.0f));
    bag.set("RampDistance", Variant::makeFloat(6.0f));
    bag.set("MinBrightness", Variant::makeFloat(10.0f));
    bag.set("MaxBrightness", Variant::makeFloat(200.0f));
    MAModSubObjectTreeRustle rustle;
    rustle.loadProperties(bag);
    EXPECT_EQ(rustle.rustleFrequency(), 1.25f);
    EXPECT_EQ(rustle.rustleStiffness(), 20.0f);
    EXPECT_EQ(rustle.rustleScale().y, 2.0f);
    EXPECT_EQ(rustle.rampDistance(), 6.0f);
    EXPECT_EQ(rustle.minBrightness(), 10.0f);
    EXPECT_EQ(rustle.maxBrightness(), 200.0f);

    moe::PropertyBag killBag;
    killBag.set("Delay", Variant::makeUInt32(3500));
    killBag.set("KillBranchOnly", Variant::makeInt32(1));
    MAModSubObjectKillEntity kill;
    kill.loadProperties(killBag);
    EXPECT_EQ(kill.delay(), 3500u);
    EXPECT_TRUE(kill.killBranchOnly());
    EXPECT_EQ(kill.startTime(), 3500u);
    EXPECT_EQ(kill.timingFlags(), MoeEntityModifier::kUseStartTime);
    moe::PropertyBag saved;
    kill.saveProperties(saved);
    EXPECT_EQ(saved.get("Delay", Variant()).asUInt32(), 3500u);
    EXPECT_EQ(saved.get("KillBranchOnly", Variant()).asInt32(), 1);

    // A zero delay leaves the schedule as the record gives it.
    moe::PropertyBag scaleBag;
    scaleBag.set("StartTime", Variant::makeUInt32(700));
    scaleBag.set("MinScale", Variant::makeVec3(Vec3{0.5f, 0.6f, 0.7f}));
    scaleBag.set("MaxScale", Variant::makeVec3(Vec3{2.0f, 3.0f, 4.0f}));
    scaleBag.set("ScaleDelta", Variant::makeVec3(Vec3{0.1f, 0.2f, 0.3f}));
    scaleBag.set("CurSign", Variant::makeVec3(Vec3{-1.0f, 1.0f, -1.0f}));
    scaleBag.set("RandomModifier", Variant::makeVec3(Vec3{0.01f, 0.02f, 0.03f}));
    scaleBag.set("PingPong", Variant::makeInt32(1));
    scaleBag.set("UseRandomModifier", Variant::makeInt32(1));
    MAModSubObjectScale scale;
    scale.loadProperties(scaleBag);
    EXPECT_EQ(scale.startTime(), 700u);
    EXPECT_EQ(scale.timingFlags(), 0u);
    EXPECT_EQ(scale.minScale().y, 0.6f);
    EXPECT_EQ(scale.maxScale().z, 4.0f);
    EXPECT_EQ(scale.scaleDelta().x, 0.1f);
    EXPECT_EQ(scale.curSign().x, -1.0f);
    EXPECT_EQ(scale.randomModifier().z, 0.03f);
    EXPECT_TRUE(scale.pingPong());
    EXPECT_FALSE(scale.loop());
    EXPECT_TRUE(scale.useRandom());

    moe::PropertyBag blendBag;
    blendBag.set("MaxAlphaLevel", Variant::makeFloat(0.75f));
    blendBag.set("MinAlphaLevel", Variant::makeFloat(0.25f));
    blendBag.set("AlphaLevelDelta", Variant::makeFloat(-0.5f));
    blendBag.set("StartDelay", Variant::makeUInt32(250));
    blendBag.set("GetOrigAlpha", Variant::makeInt32(0));
    blendBag.set("OrigAlpha", Variant::makeFloat(0.5f));
    blendBag.set("Additive", Variant::makeInt32(1));
    blendBag.set("Loop", Variant::makeInt32(1));
    MAModSubObjectBlend blend;
    blend.loadProperties(blendBag);
    EXPECT_EQ(blend.maxAlpha(), 0.75f);
    EXPECT_EQ(blend.minAlpha(), 0.25f);
    EXPECT_EQ(blend.alphaDelta(), -0.5f);
    EXPECT_EQ(blend.startDelay(), 250u);
    EXPECT_EQ(blend.startTime(), 250u);
    EXPECT_EQ(blend.timingFlags(), MoeEntityModifier::kUseStartTime);
    EXPECT_FALSE(blend.getOrigAlpha());
    EXPECT_EQ(blend.origAlpha(), 0.5f);
    EXPECT_TRUE(blend.additive());
    EXPECT_TRUE(blend.loop());

    moe::PropertyBag positionBag;
    positionBag.set("Position", Variant::makeVec3(Vec3{1.0f, 2.0f, 3.0f}));
    positionBag.set("RandMin", Variant::makeVec3(Vec3{-1.0f, -2.0f, -3.0f}));
    positionBag.set("RandMax", Variant::makeVec3(Vec3{4.0f, 5.0f, 6.0f}));
    positionBag.set("Loop", Variant::makeInt32(1));
    positionBag.set("Delay", Variant::makeUInt32(40));
    MAModSubObjectPosition position;
    position.loadProperties(positionBag);
    EXPECT_EQ(position.offset().z, 3.0f);
    EXPECT_EQ(position.randMin().y, -2.0f);
    EXPECT_EQ(position.randMax().x, 4.0f);
    EXPECT_TRUE(position.loop());
    EXPECT_EQ(position.startTime(), 40u);

    moe::PropertyBag stateBag;
    stateBag.set("SubObjState", Variant::makeUInt32(0x200801));
    MAModSubObjectState state;
    state.loadProperties(stateBag);
    EXPECT_EQ(state.subObjState(), 0x200801u);
    moe::PropertyBag stateSaved;
    state.saveProperties(stateSaved);
    EXPECT_EQ(stateSaved.get("SubObjState", Variant()).asUInt32(), 0x200801u);
}

// MA 0x00159e80 MAModSubObjectTerrainHit::LoadProperties: TriggerHeight's
// default is the effect file's name as a string value, so a record without
// the key gets the name read as a number (the runtime's atoi, as a float).
TEST(G25Modifiers, TerrainHitTriggerHeightDefaultsToTheFileName) {
    moe::PropertyBag bag;
    bag.set("EffectFile", Variant::makeString("7fx\\dust.cfx"));
    bag.set("EffectResetTime", Variant::makeUInt32(450));
    bag.set("RainOnly", Variant::makeInt32(1));
    MAModSubObjectTerrainHit hit;
    hit.loadProperties(bag);
    EXPECT_EQ(hit.effectFile(), "7fx\\dust.cfx");
    EXPECT_EQ(hit.triggerHeight(), 7.0f);
    EXPECT_EQ(hit.effectResetTime(), 450u);
    EXPECT_TRUE(hit.rainOnly());
    bag.set("TriggerHeight", Variant::makeFloat(0.5f));
    MAModSubObjectTerrainHit withKey;
    withKey.loadProperties(bag);
    EXPECT_EQ(withKey.triggerHeight(), 0.5f);
    moe::PropertyBag saved;
    withKey.saveProperties(saved);
    EXPECT_EQ(saved.get("TriggerHeight", Variant()).asFloat(), 0.5f);
    EXPECT_EQ(saved.get("EffectFile", Variant()).asString(), "7fx\\dust.cfx");
}

// MA 0x0015bdc0 (Blend) and MA 0x0015e0b0 (Scale) copy only without
// keepIdentity; MA 0x001582d0, 0x00159b80, 0x0015a330, 0x0015b560 and
// 0x0015d830 copy whatever it says.
TEST(G25Modifiers, CopyFromFollowsKeepIdentity) {
    moe::PropertyBag bag;
    bag.set("MaxAlphaLevel", Variant::makeFloat(0.5f));
    bag.set("MaxScale", Variant::makeVec3(Vec3{3.0f, 3.0f, 3.0f}));
    bag.set("KillBranchOnly", Variant::makeInt32(1));
    bag.set("SubObjState", Variant::makeUInt32(0x4000));
    bag.set("TriggerHeight", Variant::makeFloat(2.0f));
    bag.set("RampDistance", Variant::makeFloat(9.0f));
    bag.set("Position", Variant::makeVec3(Vec3{0.0f, 7.0f, 0.0f}));
    MAModSubObjectBlend blend;
    MAModSubObjectScale scale;
    MAModSubObjectKillEntity kill;
    MAModSubObjectState state;
    MAModSubObjectTerrainHit hit;
    MAModSubObjectTreeRustle rustle;
    MAModSubObjectPosition position;
    for (MoeEntity* e :
         std::initializer_list<MoeEntity*>{&blend, &scale, &kill, &state, &hit, &rustle, &position})
        static_cast<MAModSubObject*>(e)->loadProperties(bag);

    MAModSubObjectBlend blendKept;
    blendKept.copyFrom(blend, true);
    EXPECT_EQ(blendKept.maxAlpha(), 1.0f);
    blendKept.copyFrom(blend, false);
    EXPECT_EQ(blendKept.maxAlpha(), 0.5f);
    MAModSubObjectScale scaleKept;
    scaleKept.copyFrom(scale, true);
    EXPECT_EQ(scaleKept.maxScale().x, 1.0f);
    scaleKept.copyFrom(scale, false);
    EXPECT_EQ(scaleKept.maxScale().x, 3.0f);

    MAModSubObjectKillEntity killCopy;
    killCopy.copyFrom(kill, true);
    EXPECT_TRUE(killCopy.killBranchOnly());
    MAModSubObjectState stateCopy;
    stateCopy.copyFrom(state, true);
    EXPECT_EQ(stateCopy.subObjState(), 0x4000u);
    MAModSubObjectTerrainHit hitCopy;
    hitCopy.copyFrom(hit, true);
    EXPECT_EQ(hitCopy.triggerHeight(), 2.0f);
    MAModSubObjectTreeRustle rustleCopy;
    rustleCopy.copyFrom(rustle, true);
    EXPECT_EQ(rustleCopy.rampDistance(), 9.0f);
    MAModSubObjectPosition positionCopy;
    positionCopy.copyFrom(position, true);
    EXPECT_EQ(positionCopy.offset().y, 7.0f);

    // From another class nothing of the subclass is taken (OpenMA guard).
    MAModSubObjectBlend fromScale;
    fromScale.copyFrom(scale, false);
    EXPECT_EQ(fromScale.maxAlpha(), 1.0f);
}

// MA 0x0015d870 MAModSubObjectState::WeaponBayBit (the table 0x0034d224) and
// the state's slots 7 (MA 0x00011b30, nothing: not even the bind) and 23 (MA
// 0x00011690, true).
TEST(G25Modifiers, StateIsAPassiveTag) {
    const std::uint32_t bits[] = {0x4,   0x8,     0x10,    0x20,    0x40,    0x80,    0x100,
                                  0x200, 0x10000, 0x20000, 0x40000, 0x80000, 0x100000};
    for (std::uint32_t bay = 0; bay < 13; ++bay)
        EXPECT_EQ(MAModSubObjectState::weaponBayBit(bay), bits[bay]) << bay;
    EXPECT_EQ(MAModSubObjectState::weaponBayBit(13), 0u);
    EXPECT_EQ(MAModSubObjectState::weaponBayBit(0xffffffffu), 0u);

    MoeEntityLibrary lib;
    Probe<MAModSubObjectState> state;
    state.join(lib);
    state.update(33);
    EXPECT_TRUE(state.bindPending()) << "slot 7 does not even ask for the node";
    EXPECT_TRUE(state.enabledFlag());
    EXPECT_TRUE(state.isActiveNow());
}

// MA 0x00105290 MechArmor::DamageLocation through MA 0x00104c20
// FindLocationStateCallback: the limb ApplyDamage draws (MA 0x001052f0) takes
// its share when the mech's tree has a state modifier with the limb's bit
// (unit G07's rule, which needed this unit's flags).
TEST(G25Modifiers, StateFlagsGiveTheArmourItsLimbs) {
    game::test::registerUnits();
    MoeEntityLibrary lib;
    MAMover mech;
    MechArmor armor(&mech);
    for (std::int32_t i = 0; i < MechArmor::LocationCount; ++i) {
        armor.setMaxHitPoints(i, 400);
        armor.setHitPoints(i, 400);
    }
    SceneNode limbNode;
    Probe<MAModSubObjectState> state;
    state.join(lib);
    state.bindTo(&limbNode);
    state.setSubObjState(MAModSubObjectState::kLeftArm | MAModSubObjectState::kRightArm |
                         MAModSubObjectState::kLeftLeg | MAModSubObjectState::kRightLeg);
    state.attachTo(&mech, true);

    static constexpr std::int32_t kLimbs[4] = {MechArmor::LeftArm, MechArmor::RightArm, MechArmor::LeftLeg,
                                               MechArmor::RightLeg};
    MTRandom reference = reseedGameRandom(0x25u);
    std::int32_t expected[MechArmor::LocationCount] = {400, 400, 400, 400, 400, 400};
    for (int hit = 0; hit < 6; ++hit) {
        const std::int32_t limb = kLimbs[reference.next() & 3u];
        armor.applyDamage(10, -1, 1);
        expected[0] -= 10;
        expected[limb] -= 10;
        for (std::int32_t i = 0; i < MechArmor::LocationCount; ++i)
            EXPECT_EQ(armor.hitPoints(i), expected[i]) << "hit " << hit << " location " << i;
    }
    // Without the limb's bit the limb is untouched.
    state.setSubObjState(MAModSubObjectState::kTorso);
    const std::int32_t before = armor.hitPoints(MechArmor::LeftArm) + armor.hitPoints(MechArmor::RightArm) +
                                armor.hitPoints(MechArmor::LeftLeg) + armor.hitPoints(MechArmor::RightLeg);
    armor.applyDamage(10, -1, 1);
    EXPECT_EQ(armor.hitPoints(MechArmor::LeftArm) + armor.hitPoints(MechArmor::RightArm) +
                  armor.hitPoints(MechArmor::LeftLeg) + armor.hitPoints(MechArmor::RightLeg),
              before);
    state.unlink();
}

// MA 0x0015b790 MAModSubObjectKillEntity::Update with MA 0x0015b460 Reset:
// nothing before the window opens (StartTime from Delay) or without a node;
// then the target is deleted at the end of the frame.
TEST(G25Modifiers, KillEntityDeletesItsTargetWhenTheWindowOpens) {
    game::test::registerUnits();
    MoeEntityLibrary lib;
    MoeEntity* target = make(lib, "MoeEntity");
    Probe<MAModSubObjectKillEntity> kill;
    kill.join(lib);
    kill.setTarget(target);
    moe::PropertyBag bag;
    bag.set("Delay", Variant::makeUInt32(100));
    kill.loadProperties(bag);
    SceneNode node;
    kill.bindTo(&node);
    setGameTime(1000);
    EXPECT_TRUE(kill.activate());
    EXPECT_TRUE(kill.firstFrame());
    EXPECT_TRUE(kill.isActiveNow());
    EXPECT_EQ(kill.windowStart(), 1100u);
    EXPECT_FALSE(target->hasFlag(moe_flag::PendingDelete));
    EXPECT_TRUE(kill.firstFrame()) << "the first frame is the first active one";
    setGameTime(1100);
    EXPECT_TRUE(kill.isActiveNow());
    EXPECT_FALSE(kill.firstFrame());
    EXPECT_TRUE(target->hasFlag(moe_flag::PendingDelete));
    EXPECT_EQ(lib.pendingDeletes().size(), 1u);
    EXPECT_FALSE(kill.hasFlag(moe_flag::PendingDelete));
    // Once more: already pending, nothing new.
    EXPECT_TRUE(kill.isActiveNow());
    EXPECT_EQ(lib.pendingDeletes().size(), 1u);
}

// MA 0x0015b790 with KillBranchOnly: the parent sub-object is deleted at the
// end of the frame and the node is destroyed now (its destruction disables
// the modifier through the node listener, MA 0x00122970).
TEST(G25Modifiers, KillEntityBranchOnlyRemovesTheBranchAndTheNode) {
    game::test::registerUnits();
    MoeEntityLibrary lib;
    MoeEntity* target = make(lib, "MoeEntity");
    MoeEntity* branch = make(lib, "MoeEntity");
    Probe<MAModSubObjectKillEntity> kill;
    kill.join(lib);
    kill.setTarget(target);
    kill.attachTo(branch, true);
    moe::PropertyBag bag;
    bag.set("KillBranchOnly", Variant::makeInt32(1));
    kill.loadProperties(bag);
    SceneNode parentNode;
    auto* node = new SceneNode();
    parentNode.addChild(node);
    kill.bindTo(node);
    setGameTime(500);
    EXPECT_TRUE(kill.activate());
    EXPECT_TRUE(kill.isActiveNow());
    EXPECT_TRUE(branch->hasFlag(moe_flag::PendingDelete));
    EXPECT_FALSE(target->hasFlag(moe_flag::PendingDelete));
    EXPECT_TRUE(parentNode.children().empty()) << "the node is gone";
    EXPECT_EQ(kill.boundNode(), nullptr);
    EXPECT_FALSE(kill.enabledFlag());
    EXPECT_FALSE(kill.listening());
    kill.unlink();
}

// MA 0x0015b4f0 ShowTreeRecursive and MA 0x0015b750 FindRootNode (the editor
// branch of the update): the root is found hiding every ancestor; the tree
// is then shown (both bits) through the active children.
TEST(G25Modifiers, KillEntityEditorHelpersWalkTheNodes) {
    SceneNode root;
    auto* middle = new SceneNode();
    auto* leaf = new SceneNode();
    root.addChild(middle);
    middle->addChild(leaf);
    EXPECT_EQ(MAModSubObjectKillEntity::findRootNode(leaf), &root);
    for (const SceneNode* n : {static_cast<const SceneNode*>(&root), static_cast<const SceneNode*>(middle),
                               static_cast<const SceneNode*>(leaf)})
        EXPECT_EQ(n->flags() & 0x3u, 0u);
    MAModSubObjectKillEntity::showTreeRecursive(&root, true);
    for (const SceneNode* n : {static_cast<const SceneNode*>(&root), static_cast<const SceneNode*>(middle),
                               static_cast<const SceneNode*>(leaf)})
        EXPECT_EQ(n->flags() & 0x3u, 0x3u);
    MAModSubObjectKillEntity::showTreeRecursive(nullptr, true); // nothing
    middle->destroyTree();
}

// MA 0x0015a7f0 MAModSubObjectPosition::Update and MA 0x0015a170 Reset: the
// node's position is captured once; the node goes to offset + original +
// RandFloatRange(RandMax, RandMin) per axis (x, y, z draws in order, x and y
// stored as floats, z's sum of offset and original rounded first), once per
// activation or every update with Loop.
TEST(G25Modifiers, PositionOffsetsTheNodeOncePerActivation) {
    MoeEntityLibrary lib;
    Probe<MAModSubObjectPosition> m;
    m.join(lib);
    moe::PropertyBag bag;
    bag.set("Position", Variant::makeVec3(Vec3{0.1f, 0.2f, 0.3f}));
    bag.set("RandMin", Variant::makeVec3(Vec3{-1.0f, 0.0f, 2.0f}));
    bag.set("RandMax", Variant::makeVec3(Vec3{1.0f, 0.5f, 3.0f}));
    m.loadProperties(bag);
    SceneNode node;
    node.setPosition(Vec3{10.0f, 20.0f, 30.0f});
    m.bindTo(&node);
    EXPECT_TRUE(m.activate());
    MTRandom reference = reseedGameRandom(0x1234u);

    const auto expectedPosition = [&](const Vec3& original) {
        const float rx = static_cast<float>(reference.randFloatRange(1.0f, -1.0f));
        const float ry = static_cast<float>(reference.randFloatRange(0.5f, 0.0f));
        const X87 rz = reference.randFloatRange(3.0f, 2.0f);
        const X87 sx = X87(0.1f) + X87(original.x);
        const X87 sy = X87(0.2f) + X87(original.y);
        const float sz = static_cast<float>(X87(0.3f) + X87(original.z));
        return Vec3{static_cast<float>(sx + X87(rx)), static_cast<float>(sy + X87(ry)),
                    static_cast<float>(X87(sz) + rz)};
    };

    EXPECT_TRUE(m.isActiveNow());
    EXPECT_FALSE(m.captureOriginal());
    EXPECT_EQ(m.originalPosition().y, 20.0f);
    EXPECT_TRUE(m.played());
    Vec3 want = expectedPosition(Vec3{10.0f, 20.0f, 30.0f});
    EXPECT_EQ(node.position().x, want.x);
    EXPECT_EQ(node.position().y, want.y);
    EXPECT_EQ(node.position().z, want.z);

    // Played: the node stays where it is now.
    node.setPosition(Vec3{0.0f, 0.0f, 0.0f});
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(node.position().x, 0.0f);
    EXPECT_EQ(GameRandom::get().next(), reference.next()) << "no draws";

    // A new activation plays again from the position captured the first time.
    EXPECT_TRUE(m.activate());
    EXPECT_TRUE(m.isActiveNow());
    want = expectedPosition(Vec3{10.0f, 20.0f, 30.0f});
    EXPECT_EQ(node.position().x, want.x);
    EXPECT_EQ(node.position().z, want.z);

    // With Loop it moves every update.
    bag.set("Loop", Variant::makeInt32(1));
    m.loadProperties(bag);
    EXPECT_TRUE(m.isActiveNow());
    want = expectedPosition(Vec3{10.0f, 20.0f, 30.0f});
    EXPECT_EQ(node.position().y, want.y);
}

// MA 0x0015c250 MAModSubObjectBlend::Reset and MA 0x0015c2b0 Update: the
// original alpha from an alpha-blended node, the step (StepClamp) by
// AlphaLevelDelta * frameDt, alpha blending with z writes off in the node's
// render state, and the turn at a bound with PingPong.
TEST(G25Modifiers, BlendFadesTheNodesAlpha) {
    MoeEntityLibrary lib;
    Probe<MAModSubObjectBlend> m;
    m.join(lib);
    moe::PropertyBag bag;
    bag.set("MaxAlphaLevel", Variant::makeFloat(1.0f));
    bag.set("MinAlphaLevel", Variant::makeFloat(0.0f));
    bag.set("AlphaLevelDelta", Variant::makeFloat(-0.5f));
    bag.set("PingPong", Variant::makeInt32(1));
    m.loadProperties(bag);
    SceneNode node;
    MaterialRenderState start;
    start.construct();
    start.setBlend(2);
    start.setAlpha(0.25f);
    node.setRenderState(start);
    m.bindTo(&node);
    setFrameDt(0.25);
    EXPECT_TRUE(m.activate());
    EXPECT_TRUE(m.resetPending());
    EXPECT_TRUE(m.getOrigAlpha()) << "a fade out keeps the node's alpha";

    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(m.origAlpha(), 0.25f);
    EXPECT_EQ(m.curAlpha(), 0.125f);
    const MaterialRenderState& s = node.renderState();
    EXPECT_EQ(s.blend(), 2u);
    EXPECT_EQ(s.bits & MaterialRenderState::kZWrite, 0u);
    EXPECT_EQ(s.mask & 0x142u, 0x142u);
    EXPECT_EQ(s.alpha, 0.125f);

    EXPECT_TRUE(m.isActiveNow()); // 0.0: not below the minimum yet
    EXPECT_EQ(m.curAlpha(), 0.0f);
    EXPECT_EQ(m.curSign(), 1.0f);
    EXPECT_TRUE(m.isActiveNow()); // clamped: the sign turns
    EXPECT_EQ(m.curAlpha(), 0.0f);
    EXPECT_EQ(m.curSign(), -1.0f);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(m.curAlpha(), 0.125f);

    // Additive, and a fade in (delta above 0) starts from 0 whatever the node.
    // (A new bag: PropertyBag::Set keeps the first value of a key.)
    moe::PropertyBag fadeIn;
    fadeIn.set("Additive", Variant::makeInt32(1));
    fadeIn.set("AlphaLevelDelta", Variant::makeFloat(2.0f));
    fadeIn.set("PingPong", Variant::makeInt32(0));
    fadeIn.set("Loop", Variant::makeInt32(1));
    m.loadProperties(fadeIn);
    EXPECT_TRUE(m.activate());
    EXPECT_EQ(m.origAlpha(), 0.0f);
    EXPECT_FALSE(m.getOrigAlpha());
    EXPECT_EQ(m.curSign(), 1.0f);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(m.curAlpha(), 0.5f);
    EXPECT_EQ(node.renderState().blend(), 3u);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(m.curAlpha(), 1.0f); // at the maximum, not above it
    EXPECT_TRUE(m.isActiveNow());  // clamped: Loop restarts from the original
    EXPECT_EQ(m.curAlpha(), 0.0f);
    EXPECT_EQ(node.renderState().alpha, 0.0f);
}

// MA 0x0015de50 MAModSubObjectScale::Reset and MA 0x0015e850 Update: the
// node's scale is captured, a restart gives it back, each axis steps with
// MinScale.x as its minimum (the original's), and the signs turn only when
// all three are at a bound.
TEST(G25Modifiers, ScaleStepsEveryAxisAgainstMinScaleX) {
    MoeEntityLibrary lib;
    Probe<MAModSubObjectScale> m;
    m.join(lib);
    moe::PropertyBag bag;
    bag.set("MinScale", Variant::makeVec3(Vec3{0.5f, 3.0f, 3.0f}));
    bag.set("MaxScale", Variant::makeVec3(Vec3{4.0f, 4.0f, 4.0f}));
    bag.set("ScaleDelta", Variant::makeVec3(Vec3{-2.0f, -2.0f, -1.0f}));
    bag.set("PingPong", Variant::makeInt32(1));
    m.loadProperties(bag);
    SceneNode node;
    node.setScale(Vec3{2.0f, 2.0f, 2.0f});
    m.bindTo(&node);
    setFrameDt(0.25);
    EXPECT_TRUE(m.activate());
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(m.originalScale().x, 2.0f);
    EXPECT_EQ(m.scale().x, 1.5f);
    EXPECT_EQ(m.scale().y, 1.5f) << "MinScale.y (3) is not the bound";
    EXPECT_EQ(m.scale().z, 1.75f);
    EXPECT_EQ(node.scale().y, 1.5f);

    // x and y reach 0.5 first; z is still moving, so nothing turns.
    EXPECT_TRUE(m.isActiveNow()); // 1.0, 1.0, 1.5
    EXPECT_TRUE(m.isActiveNow()); // 0.5, 0.5, 1.25
    EXPECT_TRUE(m.isActiveNow()); // clamped 0.5, 0.5, 1.0
    EXPECT_EQ(m.scale().x, 0.5f);
    EXPECT_EQ(m.curSign().x, 1.0f);
    EXPECT_TRUE(m.isActiveNow()); // 0.75
    EXPECT_TRUE(m.isActiveNow()); // 0.5 (not below)
    EXPECT_EQ(m.curSign().z, 1.0f);
    EXPECT_TRUE(m.isActiveNow()); // all three clamped: the signs turn
    EXPECT_EQ(m.scale().z, 0.5f);
    EXPECT_EQ(m.curSign().x, -1.0f);
    EXPECT_EQ(m.curSign().y, -1.0f);
    EXPECT_EQ(m.curSign().z, -1.0f);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(m.scale().x, 1.0f);
    EXPECT_EQ(m.scale().z, 0.75f);

    // A restart: the node and the scale back to the captured original.
    EXPECT_TRUE(m.activate());
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(m.scale().x, static_cast<float>(2.0 + 0.25 * -2.0 * -1.0));
}

// MA 0x0015e850 with UseRandomModifier: RandFloat per axis from the game's
// MT19937 added to the stepped scale (x and y draws stored as floats).
TEST(G25Modifiers, ScaleAddsTheRandomAmounts) {
    MoeEntityLibrary lib;
    Probe<MAModSubObjectScale> m;
    m.join(lib);
    moe::PropertyBag bag;
    bag.set("RandomModifier", Variant::makeVec3(Vec3{0.1f, 0.2f, 0.3f}));
    bag.set("UseRandomModifier", Variant::makeInt32(1));
    m.loadProperties(bag);
    SceneNode node;
    m.bindTo(&node);
    setFrameDt(0.25);
    EXPECT_TRUE(m.activate());
    MTRandom reference = reseedGameRandom(77u);
    EXPECT_TRUE(m.isActiveNow());
    const float rx = static_cast<float>(reference.randFloat(0.1f));
    const float ry = static_cast<float>(reference.randFloat(0.2f));
    const X87 rz = reference.randFloat(0.3f);
    EXPECT_EQ(node.scale().x, static_cast<float>(X87(rx) + X87(m.scale().x)));
    EXPECT_EQ(node.scale().y, static_cast<float>(X87(ry) + X87(m.scale().y)));
    EXPECT_EQ(node.scale().z, static_cast<float>(rz + X87(m.scale().z)));
}

// MA 0x001594d0 MAModSubObjectTerrainHit::Reset and MA 0x00142b20 (its
// OnRemove): the effect is placed at the node's origin as its child, marked
// stopped and started; on removal it is destroyed.
TEST(G25Modifiers, TerrainHitResetAttachesTheEffect) {
    MoeEntityLibrary lib;
    Probe<MAModSubObjectTerrainHit> m;
    m.join(lib);
    SceneNode node;
    m.bindTo(&node);
    auto* fx = new mgfx::SceneNode();
    fx->setPosition(Vec3{1.0f, 2.0f, 3.0f});
    m.setEffect(fx);
    EXPECT_TRUE(m.activate());
    EXPECT_FALSE(m.inContact());
    ASSERT_EQ(node.children().size(), 1u);
    EXPECT_EQ(node.children()[0], fx);
    EXPECT_EQ(fx->position().x, 0.0f);
    EXPECT_TRUE(fx->stopped()) << "removal deletes it at once";
    EXPECT_FALSE(m.rainStarted()) << "not RainOnly";
    m.onRemove();
    EXPECT_EQ(m.effect(), nullptr);
    EXPECT_TRUE(node.children().empty());
    EXPECT_TRUE(node.observers().empty());
}

// MA 0x001596a0 MAModSubObjectTerrainHit::Update: contact at or below the
// terrain's height (0 while unit G17 is pending) + TriggerHeight; the contact
// time; out of contact above it; RainOnly waits for rain (never, while unit
// G18 is pending).
TEST(G25Modifiers, TerrainHitFollowsTheContact) {
    MoeEntityLibrary lib;
    Probe<MAModSubObjectTerrainHit> m;
    m.join(lib);
    moe::PropertyBag bag;
    bag.set("TriggerHeight", Variant::makeFloat(1.0f));
    m.loadProperties(bag);
    SceneNode node;
    m.bindTo(&node);
    auto* fx = new mgfx::SceneNode();
    m.setEffect(fx);
    node.addChild(fx);
    setGameTime(2000);

    placeNode(node, Vec3{0.0f, 5.0f, 0.0f});
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_FALSE(m.inContact());
    placeNode(node, Vec3{0.0f, 1.0f, 0.0f}); // exactly at the threshold: contact
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_TRUE(m.inContact());
    EXPECT_EQ(m.contactTime(), 2000u);
    setGameTime(2400);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_TRUE(m.inContact()) << "staying down only stops the effect";
    EXPECT_EQ(m.contactTime(), 2000u);
    placeNode(node, Vec3{0.0f, 1.5f, 0.0f});
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_FALSE(m.inContact());

    bag.set("RainOnly", Variant::makeInt32(1));
    m.loadProperties(bag);
    placeNode(node, Vec3{0.0f, 0.0f, 0.0f});
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_FALSE(m.inContact()) << "no rain: stopped, out of contact";
    EXPECT_FALSE(m.rainStarted());

    fx->markStopped();
    m.onRemove();
    EXPECT_EQ(m.effect(), nullptr);
}

// MA 0x001587f0 MAModSubObjectTreeRustle::Update and MA 0x00158780 OnRemove:
// the bound Object3D's meshes get the shader once and lose it on removal; a
// node that is not an Object3D is left alone, and OnRemove then skips the
// parent's (the listener stays, as in the original).
TEST(G25Modifiers, TreeRustleBindsItsShaderToTheMeshes) {
    MoeEntityLibrary lib;
    RustleProbe m;
    m.join(lib);
    auto* shader = new TreeRustleShader();
    m.setShader(shader);
    auto* object = new Object3D(nullptr);
    mgMesh* meshes[2] = {new IndexedTriangleListMesh(nullptr), new IndexedTriangleListMesh(nullptr)};
    for (mgMesh* mesh : meshes) {
        mesh->addRef(); // the test's own reference
        ASSERT_TRUE(object->addMesh(mesh, true));
    }
    m.bindTo(object);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_TRUE(m.meshesBound());
    for (mgMesh* mesh : meshes)
        EXPECT_EQ(mesh->shader(), shader);
    EXPECT_EQ(shader->refCount(), 3) << "the modifier's and each mesh's";
    EXPECT_EQ(meshes[0]->refCount(), 2) << "GetMesh's reference given back";
    m.onRemove();
    EXPECT_FALSE(m.meshesBound());
    for (mgMesh* mesh : meshes)
        EXPECT_EQ(mesh->shader(), nullptr);
    EXPECT_TRUE(object->observers().empty());
    object->destroyTree();

    RustleProbe plain;
    plain.join(lib);
    SceneNode node;
    plain.bindTo(&node);
    EXPECT_TRUE(plain.isActiveNow());
    EXPECT_FALSE(plain.meshesBound());
    plain.setMeshesBound(true);
    plain.onRemove();
    EXPECT_TRUE(plain.meshesBound());
    EXPECT_FALSE(node.observers().empty()) << "the parent's OnRemove was skipped";

    // Reset makes the shader (MA 0x00194c80, unit G23's TreeRustleShader).
    RustleProbe fresh;
    fresh.join(lib);
    EXPECT_TRUE(fresh.activate());
    EXPECT_NE(fresh.shader(), nullptr);
}
