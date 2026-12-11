// Unit G23: the sub-object modifiers Shield, UVAnimate, DecalStamp, MoveFX,
// CamShake, Spawn, MoeEFX, RotSnap, LensFilter and Show, and the modifier
// vertex shaders, on synthetic entities and scene nodes. Each test names the
// original function whose rule it checks; the reference values are worked out
// from the listing by hand.
#include "SubObjTestSupport.h"
#include "core/Transform.h"
#include "engine/core/GameTimer.h"
#include "engine/fx/FxSceneNode.h"
#include "game/subobj/MAModSubObjRotSnap.h"
#include "game/subobj/MAModSubObjectCamShake.h"
#include "game/subobj/MAModSubObjectDecalStamp.h"
#include "game/subobj/MAModSubObjectLensFilter.h"
#include "game/subobj/MAModSubObjectMoeEFX.h"
#include "game/subobj/MAModSubObjectMoveFX.h"
#include "game/subobj/MAModSubObjectShield.h"
#include "game/subobj/MAModSubObjectShow.h"
#include "game/subobj/MAModSubObjectSpawn.h"
#include "game/subobj/MAModSubObjectUVAnimate.h"
#include "game/subobj/ModifierShaders.h"
#include "moe/PropertyBag.h"

#include <string>

using namespace ma;
using namespace ma::engine;
using namespace ma::game;
using game::test::Probe;
using moe::Variant;

namespace {

const char* const kG23Classes[] = {"MAModSubObjectShield",     "MAModSubObjectUVAnimate", "MAModSubObjectDecalStamp",
                                   "MAModSubObjectMoveFX",     "MAModSubObjectCamShake",  "MAModSubObjectSpawn",
                                   "MAModSubObjectMoeEFX",     "MAModSubObjRotSnap",      "MAModSubObjectLensFilter",
                                   "MAModSubObjectShow"};

// The game clock at `ms` (Timer::Reset half a millisecond later).
void setGameTime(std::uint32_t ms) {
    gameTimer().reset((static_cast<double>(ms) + 0.5) / 1000.0);
}

} // namespace

// MA 0x00235bf0.. StaticInit_Register_*: the factories are attached in their
// classes' slots (216-225) and the library makes each class.
TEST(SubObjModifiersG23, FactoriesMakeTheirClasses) {
    game::test::registerUnits();
    MoeEntityLibrary lib;
    for (const char* name : kG23Classes) {
        EXPECT_NE(registry().moeFactory(classId(name)), nullptr) << name;
        MoeEntity* e = lib.createEntity(classId(name));
        ASSERT_TRUE(e) << name;
        EXPECT_TRUE(e->isExactly(classId(name))) << name;
        EXPECT_EQ(e->standInFor(), 0u) << name;
        EXPECT_TRUE(e->isKindOf(classId("MAModSubObject"))) << name;
    }
}

// The constructors (MA 0x0014e440, 0x0014a590, 0x0014a0b0, 0x0014c4f0,
// 0x001495f0, 0x0014ae50, 0x00147d90, 0x00145b60, 0x00146930, 0x0014d280).
TEST(SubObjModifiersG23, ConstructorsSetTheOriginalDefaults) {
    MAModSubObjectShow show;
    EXPECT_TRUE(show.show());
    EXPECT_TRUE(show.enableTree());
    MAModSubObjectSpawn spawn;
    EXPECT_EQ(spawn.subObjHeading(), 0.0f);
    MAModSubObjectCamShake shake;
    EXPECT_EQ(shake.maxPositionOffset(), 1.0f);
    EXPECT_FALSE(shake.active());
    MAModSubObjRotSnap snap;
    EXPECT_EQ(snap.snapSpeed(), 4.0f);
    EXPECT_FALSE(snap.snapped());
    MAModSubObjectMoveFX move;
    EXPECT_EQ(move.effect(), nullptr);
    MAModSubObjectMoeEFX moe;
    EXPECT_TRUE(moe.spawnPending());
    EXPECT_TRUE(moe.captureScale());
    EXPECT_EQ(moe.maxScale().y, 1.0f);
    EXPECT_EQ(moe.minScale().z, 1.0f);
    MAModSubObjectDecalStamp decal;
    EXPECT_EQ(decal.scaleStart(), 1.0f);
    EXPECT_EQ(decal.scaleEnd(), 50.0f);
    EXPECT_EQ(decal.scaleDelta(), 100.0f);
    EXPECT_EQ(decal.blendDelta(), 100.0f);
    EXPECT_EQ(decal.colorStart()[0], 1.0f);
    EXPECT_EQ(decal.colorFinal()[2], 0.0f);
    EXPECT_EQ(decal.colorFinal()[1], 1.0f);
    MAModSubObjectShield shield;
    EXPECT_TRUE(shield.unlit());
    EXPECT_EQ(shield.uSpeed(), 1.0f);
    MAModSubObjectUVAnimate uv;
    EXPECT_FALSE(uv.unlit());
    EXPECT_EQ(uv.shaderType(), 0u);
    MAModSubObjectLensFilter lens;
    EXPECT_EQ(lens.colour()[0], 1.0f);
    EXPECT_TRUE(lens.overlaysPending());
}

// The literal slots 4, 21 and 22.
TEST(SubObjModifiersG23, NamesLabelsAndHelpTexts) {
    MAModSubObjectShow show;
    EXPECT_STREQ(show.typeName(), "MAModSubObject"); // MA 0x00122450
    EXPECT_STREQ(show.targetLabel(), "Show/Hide");
    MAModSubObjectSpawn spawn;
    EXPECT_STREQ(spawn.typeName(), "SubObject Spawn");
    EXPECT_STREQ(spawn.targetLabel(), "Spawn - Node");
    EXPECT_STREQ(spawn.helpText(), "Identify subobjects as spawning points.");
    MAModSubObjectCamShake shake;
    EXPECT_STREQ(shake.typeName(), "Camera Shake");
    EXPECT_STREQ(shake.targetLabel(), "Camera Shake");
    MAModSubObjRotSnap snap;
    EXPECT_STREQ(snap.typeName(), "SubObject Snap Rotation");
    EXPECT_STREQ(snap.targetLabel(), "Snap Rot - Node");
    MAModSubObjectMoveFX move;
    EXPECT_STREQ(move.targetLabel(), "Moving Effect");
    MAModSubObjectMoeEFX moe;
    EXPECT_STREQ(moe.targetLabel(), "Entity Effect");
    MAModSubObjectDecalStamp decal;
    EXPECT_STREQ(decal.typeName(), "MAModSubObjectDecalStamp");
    EXPECT_STREQ(decal.targetLabel(), "Decal Stamp");
    MAModSubObjectShield shield;
    EXPECT_STREQ(shield.targetLabel(), "Shield Effect (VS) - Node");
    MAModSubObjectUVAnimate uv;
    EXPECT_STREQ(uv.typeName(), "MAModSubObjectUVAnimate");
    EXPECT_STREQ(uv.targetLabel(), "UV Animate (VS) - Node");
    MAModSubObjectLensFilter lens;
    EXPECT_STREQ(lens.targetLabel(), "Lens Filter");
}

// MA 0x0014e4b0 MAModSubObjectShow::Reset and MA 0x0014e570 Update: the node
// is put in the opposite state at activation and flipped inside the window.
TEST(SubObjModifiersG23, ShowHidesAtResetAndShowsInItsWindow) {
    setGameTime(1000);
    SceneNode node;
    MoeEntityLibrary lib;
    Probe<MAModSubObjectShow> m;
    m.join(lib);
    m.bindTo(&node);
    EXPECT_TRUE(m.activate());
    EXPECT_EQ(node.flags() & 0x3u, 0u) << "hidden with its children";
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(node.flags() & 0x3u, 0x3u) << "shown with its children";
    moe::PropertyBag bag;
    bag.set("Enable", Variant::makeInt32(0));
    bag.set("EnableTree", Variant::makeInt32(0));
    m.loadProperties(bag);
    EXPECT_FALSE(m.show());
    EXPECT_TRUE(m.activate());
    EXPECT_EQ(node.flags() & 0x1u, 0x1u) << "shown, the children as they were";
}

// MA 0x0014a950 / 0x0014a870: SubObjHeading round trip; slot 23 is the
// shared "true".
TEST(SubObjModifiersG23, SpawnKeepsItsHeading) {
    MAModSubObjectSpawn m;
    moe::PropertyBag bag;
    bag.set("SubObjHeading", Variant::makeFloat(90.0f));
    m.loadProperties(bag);
    EXPECT_EQ(m.subObjHeading(), 90.0f);
    moe::PropertyBag out;
    m.saveProperties(out);
    EXPECT_EQ(out.get("SubObjHeading", Variant()).asFloat(), 90.0f);
    EXPECT_TRUE(m.isActiveNow());
}

// MA 0x00149b40 CamShake::CopyFrom copies the offset whatever keepIdentity
// says; MA 0x00149c50 Update does nothing without a node.
TEST(SubObjModifiersG23, CamShakeCopiesItsOffsetAlways) {
    MAModSubObjectCamShake a;
    MAModSubObjectCamShake b;
    moe::PropertyBag bag;
    bag.set("MaxPositionOffset", Variant::makeFloat(0.25f));
    a.loadProperties(bag);
    b.copyFrom(a, true);
    EXPECT_EQ(b.maxPositionOffset(), 0.25f);
    MoeEntityLibrary lib;
    Probe<MAModSubObjectCamShake> c;
    c.join(lib);
    EXPECT_TRUE(c.isActiveNow());
    EXPECT_FALSE(c.active());
}

// MA 0x0014c820 RotSnap's Update snaps to SnapTo (degrees); MA 0x0014c6d0
// eases back towards the rest angles captured by MA 0x00151ac0 once the gate
// is closed, and snaps home within 5 degrees.
TEST(SubObjModifiersG23, RotSnapSnapsAndEasesHome) {
    setGameTime(1000);
    SceneNode node;
    MoeEntityLibrary lib;
    Probe<MAModSubObjRotSnap> m;
    m.join(lib);
    m.bindTo(&node);
    moe::PropertyBag bag;
    bag.set("SnapTo", Variant::makeVec3(Vec3{0.0f, 45.0f, 0.0f}));
    bag.set("SnapSpeed", Variant::makeFloat(10.0f));
    m.loadProperties(bag);
    EXPECT_TRUE(m.activate());
    EXPECT_EQ(m.restAngles().y, 0.0f);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_TRUE(m.snapped());
    EXPECT_EQ(m.currentAngles().y, 45.0f);
    float yaw = 0.0f, pitch = 0.0f, roll = 0.0f;
    node.rotation().getEuler(&yaw, &pitch, &roll);
    EXPECT_EQ(pitch, static_cast<float>(45.0 * static_cast<double>(MAModSubObjRotSnap::kDegToRad)));
    // The gate closed (disabled): each Tick eases by (rest - current) *
    // speed * frameDt.
    m.setEnabled(false);
    gameTimer().step(0.05, 2.0);
    const double dt = gameTimer().frameDt();
    m.update(50);
    const float expected = static_cast<float>(static_cast<float>(-45.0 * 10.0 * dt) + 45.0);
    EXPECT_EQ(m.currentAngles().y, expected);
    for (int i = 0; i < 50 && m.snapped(); ++i)
        m.update(50);
    EXPECT_FALSE(m.snapped());
    EXPECT_EQ(m.currentAngles().y, 0.0f);
}

// MA 0x00149570 MoveFX::IsMoving and MA 0x001493c0 Update: a moving node
// alternates the start (200) and stop (201) events; a still one stops.
TEST(SubObjModifiersG23, MoveFXAlternatesWhileMoving) {
    SceneNode node;
    MoeEntityLibrary lib;
    Probe<MAModSubObjectMoveFX> m;
    m.join(lib);
    m.bindTo(&node);
    EXPECT_TRUE(m.isActiveNow()) << "no effect: nothing";
    auto* fx = new engine::mgfx::SceneNode();
    m.setEffect(fx);
    node.setPosition(Vec3{1.0f, 0.0f, 0.0f});
    node.updateTransforms(true);
    EXPECT_TRUE(m.isMoving());
    EXPECT_FALSE(m.isMoving()) << "the last position was taken";
    node.setPosition(Vec3{2.0f, 0.0f, 0.0f});
    node.updateTransforms(true);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_TRUE(m.playing());
    node.setPosition(Vec3{3.0f, 0.0f, 0.0f});
    node.updateTransforms(true);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_FALSE(m.playing()) << "moving and playing: the stop event";
    m.onRemove();
    EXPECT_EQ(m.effect(), nullptr);
}

// MA 0x001478d0 DecalStamp::StepToward and MA 0x00147540 (the rate).
TEST(SubObjModifiersG23, DecalStampStepsTowardItsEnd) {
    gameTimer().reset(1.0);
    gameTimer().step(0.1, 2.0);
    const double dt = gameTimer().frameDt();
    float v = 1.0f;
    EXPECT_FALSE(MAModSubObjectDecalStamp::stepToward(v, 1.0f, 50.0f, 10.0f));
    EXPECT_EQ(v, static_cast<float>(dt * 10.0 + 1.0));
    v = 49.9f;
    EXPECT_TRUE(MAModSubObjectDecalStamp::stepToward(v, 1.0f, 50.0f, 10.0f));
    EXPECT_EQ(v, 50.0f);
    v = 0.5f;
    EXPECT_TRUE(MAModSubObjectDecalStamp::stepToward(v, 1.0f, 0.0f, 100.0f));
    EXPECT_EQ(v, 0.0f);
    v = 0.5f;
    EXPECT_FALSE(MAModSubObjectDecalStamp::stepToward(v, 1.0f, 1.0f, 100.0f)) << "start == end: nothing";
    EXPECT_EQ(v, 0.5f);
    EXPECT_EQ(MAModSubObjectDecalStamp::rate(1.0f, 0.0f, 0.0f), 0.0);
    EXPECT_EQ(MAModSubObjectDecalStamp::rate(1.0f, 0.0f, 2.0f), 0.5);
}

// MA 0x00148b00 / 0x00148380: the colours as packed ARGB, unpacked by
// ColorF::FromPackedRGBA; the defaults pack to 0xffffffff and 0xffff0000.
TEST(SubObjModifiersG23, DecalStampColoursRoundTrip) {
    MAModSubObjectDecalStamp m;
    moe::PropertyBag out;
    m.saveProperties(out);
    EXPECT_EQ(out.get("ColorStart", Variant()).asUInt32(), 0xffffffffu);
    EXPECT_EQ(out.get("ColorFinal", Variant()).asUInt32(), 0xffff0000u);
    moe::PropertyBag bag;
    bag.set("ColorStart", Variant::makeUInt32(0xff336699u));
    bag.set("Material", Variant::makeString("scorch"));
    bag.set("Translate", Variant::makeInt32(1));
    m.loadProperties(bag);
    EXPECT_EQ(m.materialName(), "scorch");
    EXPECT_TRUE(m.translate());
    EXPECT_EQ(m.colorStart()[1], static_cast<float>(0x33 * static_cast<double>(0.003921569f)));
}

// MA 0x0014be40 MoeEFX::LoadProperties, MA 0x0014ad50 CopyFrom (unless
// keepIdentity), MA 0x0014aaa0 Reset.
TEST(SubObjModifiersG23, MoeEFXLoadsCopiesAndResets) {
    MAModSubObjectMoeEFX a;
    moe::PropertyBag bag;
    bag.set("MAEffectID", Variant::makeUInt32(0x33b));
    bag.set("MinScale", Variant::makeVec3(Vec3{0.5f, 2.0f, 3.0f}));
    bag.set("ScaleDelta", Variant::makeVec3(Vec3{1.0f, 1.0f, 1.0f}));
    bag.set("Orientation", Variant::makeFloat(30.0f));
    a.loadProperties(bag);
    EXPECT_EQ(a.effectId(), 0x33bu);
    EXPECT_EQ(a.minScale().y, 2.0f);
    MAModSubObjectMoeEFX b;
    b.copyFrom(a, true);
    EXPECT_EQ(b.effectId(), 0u) << "keepIdentity keeps everything";
    b.copyFrom(a, false);
    EXPECT_EQ(b.effectId(), 0x33bu);
    EXPECT_EQ(b.orientation(), 30.0f);
    MoeEntityLibrary lib;
    Probe<MAModSubObjectMoeEFX> c;
    c.join(lib);
    EXPECT_TRUE(c.activate());
    EXPECT_TRUE(c.spawnPending());
    EXPECT_EQ(c.spawnedUid(), 0u);
}

// MA 0x0014bd80 (MoeEFX's slot 2): a template the template library lacks is
// reported with the label and the UID as its %d prints it, signed.
TEST(SubObjModifiersG23, MoeEFXReportsAMissingTemplate) {
    MoeEntityLibrary templates;
    MoeEntityLibrary lib;
    lib.setTemplateLibrary(&templates);
    Probe<MAModSubObjectMoeEFX> m;
    m.join(lib);
    std::string error;
    EXPECT_TRUE(m.validate(nullptr, error)) << "no effect, nothing to find";
    moe::PropertyBag bag;
    bag.set("MAEffectID", Variant::makeUInt32(0x80000001u));
    m.loadProperties(bag);
    EXPECT_FALSE(m.validate(nullptr, error));
    EXPECT_EQ(error, "Entity Effect effect template (-2147483647) is missing");
}

// MA 0x00145bf0 Shield::Start makes the shader; MA 0x00146100 Update decays
// the ripple by 10 a second and the hit's speed by 1 a second towards the U
// base; MA 0x00145de0 the hit.
TEST(SubObjModifiersG23, ShieldDrivesItsShader) {
    setGameTime(1000);
    SceneNode node;
    MoeEntityLibrary lib;
    Probe<MAModSubObjectShield> m;
    m.join(lib);
    m.bindTo(&node);
    EXPECT_TRUE(m.activate());
    ASSERT_NE(m.shader(), nullptr);
    EXPECT_TRUE(m.rebindPending());
    gameTimer().step(0.05, 2.0);
    const double dt = gameTimer().frameDt();
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_TRUE(m.bound());
    EXPECT_EQ(m.currentUSpeed(), 1.0f);
    m.onHit(Vec3{0.0f, 0.0f, 1.0f});
    m.setRipple(30.0f, 5.0f);
    EXPECT_EQ(m.currentUSpeed(), 2.0f);
    EXPECT_EQ(m.shader()->hitDirection().z, 1.0f);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(m.rippleAmplitude(), static_cast<float>(5.0 - dt * 10.0));
    EXPECT_EQ(m.currentUSpeed(), static_cast<float>(2.0 - dt));
    EXPECT_EQ(m.shader()->uSpeed(), m.currentUSpeed());
    EXPECT_EQ(m.shader()->amplitude(), m.rippleAmplitude());
    EXPECT_EQ(m.shader()->frequency(), 30.0f);
}

// MA 0x001469b0 UVAnimate's Start makes a shader of its type; MA 0x00146ca0
// Update gives it the speeds.
TEST(SubObjModifiersG23, UVAnimateDrivesItsShader) {
    setGameTime(1000);
    SceneNode node;
    MoeEntityLibrary lib;
    Probe<MAModSubObjectUVAnimate> m;
    m.join(lib);
    m.bindTo(&node);
    moe::PropertyBag bag;
    bag.set("Uspeed", Variant::makeFloat(0.25f));
    bag.set("Vspeed", Variant::makeFloat(-0.5f));
    bag.set("ShaderType", Variant::makeUInt32(1));
    m.loadProperties(bag);
    EXPECT_TRUE(m.activate());
    ASSERT_NE(m.shader(), nullptr);
    EXPECT_EQ(m.shader()->type(), 1);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_EQ(m.shader()->uSpeed(), 0.25f);
    EXPECT_EQ(m.shader()->vSpeed(), -0.5f);
}

// The shaders' setters and copies (MA 0x00194e30.., 0x00193e30, 0x001948f0).
TEST(SubObjModifiersG23, ShaderSettersAndCopies) {
    TreeRustleShader rustle;
    rustle.setPeriod(4.0f);
    EXPECT_EQ(rustle.c21()[0], 0.00048828125f / 4.0f);
    EXPECT_EQ(rustle.c21()[3], 0.0f);
    rustle.setC24(255.0f);
    EXPECT_EQ(rustle.c24()[1], static_cast<float>(255.0 * static_cast<double>(0.003921569f)));
    rustle.setC26(2.0f);
    EXPECT_EQ(rustle.c26()[3], 0.5f);
    TreeRustleShader copy;
    EXPECT_TRUE(copy.copyFrom(rustle));
    EXPECT_EQ(copy.c26()[0], 0.5f);
    ModifierShaderA a;
    EXPECT_EQ(a.frontPower(), 16.0f);
    EXPECT_EQ(a.backScale(), 0.3f);
    a.setFront(8.0f, 2.0f);
    ModifierShaderA b;
    EXPECT_TRUE(b.copyFrom(a));
    EXPECT_EQ(b.frontPower(), 8.0f);
    ShieldShader s;
    EXPECT_TRUE(s.setColor(0x01020304u));
    EXPECT_EQ(s.color()[0], 0x04);
    EXPECT_EQ(s.color()[3], 0x01);
}

// MA 0x0014dfc0 LensFilter::LoadProperties: the colour packed; MA 0x0014d820
// Update without cameras changes nothing but the pending overlays.
TEST(SubObjModifiersG23, LensFilterLoadsAndMakesItsOverlays) {
    setGameTime(1000);
    SceneNode node;
    MoeEntityLibrary lib;
    Probe<MAModSubObjectLensFilter> m;
    m.join(lib);
    m.bindTo(&node);
    moe::PropertyBag bag;
    bag.set("Color", Variant::makeUInt32(0xff800000u));
    bag.set("StartAlpha", Variant::makeFloat(0.75f));
    bag.set("DeltaAlpha", Variant::makeFloat(0.5f));
    m.loadProperties(bag);
    EXPECT_EQ(m.colour()[0], 1.0f);
    EXPECT_EQ(m.startAlpha(), 0.75f);
    EXPECT_TRUE(m.activate());
    EXPECT_FALSE(m.overlaysPending());
    EXPECT_EQ(m.curAlpha(), 0.75f);
    EXPECT_TRUE(m.overlays().empty()) << "no cameras while CameraManager (G15) is pending";
    EXPECT_TRUE(m.isActiveNow());
}
