// Unit G26: the physics (collapse piece), blink, orient, rotate and sound
// sub-object modifiers, on synthetic entities and scene nodes. Each test
// names the original function whose rule it checks; the reference values are
// worked out from the listing by hand.
#include "SubObjTestSupport.h"
#include "core/Transform.h"
#include "core/X87.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeMsg.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/spatial/BoundingVolume.h"
#include "game/subobj/MAModSubObjectBlink.h"
#include "game/subobj/MAModSubObjectOrient.h"
#include "game/subobj/MAModSubObjectPhysics.h"
#include "game/subobj/MAModSubObjectRotate.h"
#include "game/subobj/MAModSubObjectSound.h"
#include "moe/PropertyBag.h"

#include <memory>
#include <vector>

using namespace ma;
using namespace ma::engine;
using namespace ma::game;
using game::test::make;
using game::test::Probe;
using moe::Variant;

namespace {

// The game clock at `ms` (Timer::Reset half a millisecond later, so that the
// truncation to whole milliseconds gives `ms` now and after later steps).
void setGameTime(std::uint32_t ms) {
    gameTimer().reset((static_cast<double>(ms) + 0.5) / 1000.0);
    ASSERT_EQ(gameTimer().gameTimeMs(), ms);
}

// A scene node with a bounding sphere of its own (SceneNode::SetBoundingVolume).
SceneNode* nodeWithSphere(float radius) {
    auto* node = new SceneNode();
    Sphere s;
    s.set(Vec3{}, radius);
    node->setBoundingVolume(std::make_unique<SphereVolume>(s), false);
    return node;
}

void eulerOf(const SceneNode& node, float& yaw, float& pitch, float& roll) {
    Transform copy = node.rotation();
    copy.getEuler(&yaw, &pitch, &roll);
}

} // namespace

// MA 0x00235ef0.. StaticInit_Register_*: the factories are attached in their
// classes' slots, and the library makes each class (not a stand-in).
TEST(SubObjModifiersG26, FactoriesMakeTheirClasses) {
    game::test::registerUnits();
    const char* const names[] = {"MAModSubObjectPhysics", "MAModSubObjectBlink", "MAModSubObjectOrient",
                                 "MAModSubObjectRotate", "MAModSubObjectSound"};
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

// The constructors MA 0x0015fa90, 0x00161890, 0x001626a0, 0x00163330,
// 0x00164a90.
TEST(SubObjModifiersG26, ConstructorsSetTheOriginalDefaults) {
    MAModSubObjectPhysics physics;
    EXPECT_EQ(physics.pitchPercent(), 0);
    EXPECT_EQ(physics.maxHeading(), 0.0f);
    EXPECT_EQ(physics.angularAccel(), 0.0f);
    EXPECT_EQ(physics.delay(), 0u);
    EXPECT_FALSE(physics.started());
    EXPECT_TRUE(physics.useGravity());
    EXPECT_EQ(physics.minimumY(), -10.0f);
    EXPECT_EQ(physics.collisionCoeff(), 0.0f);
    EXPECT_EQ(physics.removeTime(), 0u);
    EXPECT_EQ(physics.smallFadeRate(), 0.75f);
    EXPECT_EQ(physics.largeFadeRate(), 2.0f);
    EXPECT_TRUE(physics.hasFlag(moe_flag::Flag100));
    // The embedded body is MoePhysicsBody's (MA 0x00217d90).
    EXPECT_TRUE(physics.body().steerToAngle());
    EXPECT_EQ(physics.body().gravity().y, -10.0f);

    MAModSubObjectBlink blink;
    EXPECT_FALSE(blink.on());
    EXPECT_FALSE(blink.onWhenDisabled());
    EXPECT_EQ(blink.offTime(), 2500u);
    EXPECT_EQ(blink.onTime(), 2500u);
    EXPECT_EQ(blink.offset(), 0u);
    EXPECT_EQ(blink.randOffset(), 0u);
    EXPECT_EQ(blink.wait(), 0u);

    MAModSubObjectOrient orient;
    EXPECT_EQ(orient.setX(), 0);
    EXPECT_EQ(orient.orientation().y, 0.0f);

    MAModSubObjectRotate rotate;
    EXPECT_EQ(rotate.speed().x, 0.0f);
    for (int i = 0; i < 3; ++i)
        EXPECT_FALSE(rotate.arc(i).enabled);

    MAModSubObjectSound sound;
    EXPECT_EQ(sound.voice(), nullptr);
    EXPECT_TRUE(sound.soundResource().empty());
    EXPECT_EQ(sound.minDist(), 1.0f);
    EXPECT_EQ(sound.maxDist(), 1000.0f);
    EXPECT_TRUE(sound.overrideDist());
    EXPECT_TRUE(sound.loop());
    EXPECT_TRUE(sound.firstFrame());
    EXPECT_FALSE(sound.played());
}

// The literal slots: type names (slot 4), target labels (slot 21) and help
// texts (slot 22). Physics names itself as MAModSubObject (MA 0x00122450).
TEST(SubObjModifiersG26, NamesLabelsAndHelpTexts) {
    MAModSubObjectPhysics physics;
    EXPECT_STREQ(physics.typeName(), "MAModSubObject");
    EXPECT_STREQ(physics.targetLabel(), "Physics - Node");
    EXPECT_STREQ(physics.helpText(), "No description is available");
    MAModSubObjectBlink blink;
    EXPECT_STREQ(blink.typeName(), "MAModSubObjectBlink");
    EXPECT_STREQ(blink.targetLabel(), "Blink - Node");
    MAModSubObjectOrient orient;
    EXPECT_STREQ(orient.typeName(), "SubObject Orientation");
    EXPECT_STREQ(orient.targetLabel(), "Orient - Node");
    MAModSubObjectRotate rotate;
    EXPECT_STREQ(rotate.typeName(), "SubObject Rotate");
    EXPECT_STREQ(rotate.targetLabel(), "Rotate Node");
    EXPECT_STREQ(rotate.helpText(), "Rotates the sub object over time");
    MAModSubObjectSound sound;
    EXPECT_STREQ(sound.typeName(), "MAModSubObjectSound");
    EXPECT_STREQ(sound.targetLabel(), "Sound Node");
    EXPECT_STREQ(sound.helpText(), "Plays a sound at the sub object's position");
}

// MA 0x00160fa0 MAModSubObjectPhysics::LoadProperties and MA 0x00160790
// SaveProperties: UseGravity and IsRunning default to 0 (not to the fields);
// Delay becomes the StartTime with timing flag 1, and is saved from it.
TEST(SubObjModifiersG26, PhysicsLoadsAndSavesItsKeys) {
    MAModSubObjectPhysics m;
    moe::PropertyBag empty;
    EXPECT_TRUE(m.loadProperties(empty));
    EXPECT_FALSE(m.useGravity()) << "the default is 0, not the constructor's 1";
    EXPECT_FALSE(m.started());
    EXPECT_EQ(m.minimumY(), -10.0f);
    EXPECT_EQ(m.startTime(), 0u);
    EXPECT_EQ(m.timingFlags(), 0u);

    moe::PropertyBag bag;
    bag.set("Velocity", Variant::makeVec3(Vec3{1.0f, 2.0f, 3.0f}));
    bag.set("MaxHeading", Variant::makeFloat(30.0f));
    bag.set("MaxPitch", Variant::makeFloat(20.0f));
    bag.set("MaxRoll", Variant::makeFloat(10.0f));
    bag.set("HeadingPercent", Variant::makeInt32(50));
    bag.set("PitchPercent", Variant::makeInt32(-25));
    bag.set("RollPercent", Variant::makeInt32(75));
    bag.set("AngularSpeed", Variant::makeFloat(90.0f));
    bag.set("AngularAccel", Variant::makeFloat(-45.0f));
    bag.set("Delay", Variant::makeUInt32(1500));
    bag.set("UseGravity", Variant::makeInt32(1));
    bag.set("IsRunning", Variant::makeInt32(1));
    bag.set("MinimumY", Variant::makeFloat(-3.5f));
    bag.set("SubObjectName", Variant::makeString("piece01"));
    EXPECT_TRUE(m.loadProperties(bag));
    EXPECT_EQ(m.velocity().z, 3.0f);
    EXPECT_EQ(m.maxHeading(), 30.0f);
    EXPECT_EQ(m.maxPitch(), 20.0f);
    EXPECT_EQ(m.maxRoll(), 10.0f);
    EXPECT_EQ(m.headingPercent(), 50);
    EXPECT_EQ(m.pitchPercent(), -25);
    EXPECT_EQ(m.rollPercent(), 75);
    EXPECT_EQ(m.angularSpeed(), 90.0f);
    EXPECT_EQ(m.angularAccel(), -45.0f);
    EXPECT_EQ(m.delay(), 1500u);
    EXPECT_TRUE(m.useGravity());
    EXPECT_TRUE(m.started());
    EXPECT_EQ(m.minimumY(), -3.5f);
    EXPECT_EQ(m.subObjectName(), "piece01");
    EXPECT_EQ(m.startTime(), 1500u);
    EXPECT_EQ(m.timingFlags(), MoeEntityModifier::kUseStartTime);

    moe::PropertyBag out;
    EXPECT_TRUE(m.saveProperties(out));
    EXPECT_EQ(out.get("Delay", Variant()).asUInt32(), 1500u);
    EXPECT_EQ(out.get("HeadingPercent", Variant()).asInt32(), 50);
    EXPECT_EQ(out.get("UseGravity", Variant()).asInt32(), 1);
    EXPECT_EQ(out.get("IsRunning", Variant()).asInt32(), 1);
    EXPECT_EQ(out.get("MinimumY", Variant()).asFloat(), -3.5f);
    EXPECT_EQ(out.get("Velocity", Variant()).asVec3().y, 2.0f);
    MAModSubObjectPhysics copy;
    EXPECT_TRUE(copy.loadProperties(out));
    EXPECT_EQ(copy.maxRoll(), 10.0f);
    EXPECT_EQ(copy.startTime(), 1500u);

    // MA 0x0015f9a0 CopyFrom: not Delay; nothing but the parent's with
    // keepIdentity.
    MAModSubObjectPhysics target;
    target.copyFrom(m, true);
    EXPECT_EQ(target.maxHeading(), 0.0f);
    target.copyFrom(m, false);
    EXPECT_EQ(target.maxHeading(), 30.0f);
    EXPECT_EQ(target.rollPercent(), 75);
    EXPECT_TRUE(target.started());
    EXPECT_EQ(target.delay(), 0u);
    EXPECT_EQ(target.minimumY(), -3.5f);
}

// MA 0x0015fb90 MAModSubObjectPhysics::Reset: the mode from the bound node's
// own bounding sphere (radius < 8: small, collision coefficient 1 - r/8),
// MAEffect and MAMech targets and the editor kill at a height.
TEST(SubObjModifiersG26, PhysicsResetChoosesTheMode) {
    game::test::registerUnits();
    MoeEntityLibrary lib;
    MoeEntity* target = make(lib, "MoeEntity");
    SceneNode* small = nodeWithSphere(3.0f);
    SceneNode* edge = nodeWithSphere(8.0f);
    auto* plain = new SceneNode();
    {
        Probe<MAModSubObjectPhysics> m;
        m.join(lib);
        m.setTarget(target);
        m.bindTo(small);
        EXPECT_TRUE(m.activate());
        EXPECT_EQ(m.mode(), MAModSubObjectPhysics::kModeSmallDebris);
        EXPECT_EQ(m.collisionCoeff(), 0.625f);

        m.bindTo(edge);
        EXPECT_TRUE(m.activate());
        EXPECT_EQ(m.mode(), MAModSubObjectPhysics::kModeLargeDebris) << "8 is not under 8";
        EXPECT_EQ(m.collisionCoeff(), 0.625f) << "kept from before";

        m.bindTo(plain);
        EXPECT_TRUE(plain->lacksOwnBounds());
        EXPECT_TRUE(m.activate());
        EXPECT_EQ(m.mode(), MAModSubObjectPhysics::kModeLargeDebris);

        MoeEntityLibrary::setEditorMode(true);
        m.bindTo(small);
        EXPECT_TRUE(m.activate());
        EXPECT_EQ(m.mode(), MAModSubObjectPhysics::kModeKillHeight);
        MoeEntityLibrary::setEditorMode(false);
        // The nodes go first: their destruction reaches the listener, which
        // has joined each of them.
        small->destroyTree();
        edge->destroyTree();
        plain->destroyTree();
        EXPECT_EQ(m.boundNode(), nullptr);
    }

    // Without a node nothing is chosen (a failed bind disables the modifier).
    Probe<MAModSubObjectPhysics> unbound;
    unbound.join(lib);
    unbound.setTarget(target);
    EXPECT_TRUE(unbound.activate());
    EXPECT_FALSE(unbound.enabledFlag());
}

// MA 0x00160040 MAModSubObjectPhysics::Start (the first active Update, MA
// 0x001606d0): the body takes the node's position and angles, the free
// velocity, mass 1, the rotation limits and the turn rates.
TEST(SubObjModifiersG26, PhysicsStartSetsUpTheBody) {
    game::test::registerUnits();
    setGameTime(4000);
    MoeEntityLibrary lib;
    MoeEntity* target = make(lib, "MoeEntity");
    SceneNode* piece = nodeWithSphere(2.0f);
    piece->setPosition(Vec3{1.0f, 15.0f, -2.0f});
    Transform r;
    r.setEuler(0.25f, 0.0f, 0.0f);
    piece->setRotation(r);
    {
        Probe<MAModSubObjectPhysics> m;
        m.join(lib);
        m.setTarget(target);
        m.bindTo(piece);
        moe::PropertyBag bag;
        bag.set("Velocity", Variant::makeVec3(Vec3{1.0f, 0.5f, 0.0f}));
        bag.set("AngularSpeed", Variant::makeFloat(90.0f));
        bag.set("AngularAccel", Variant::makeFloat(180.0f));
        bag.set("HeadingPercent", Variant::makeInt32(50));
        m.loadProperties(bag);
        EXPECT_TRUE(m.activate());
        EXPECT_TRUE(m.isActiveNow());
        EXPECT_TRUE(m.started());
        const MoePhysicsBody& body = m.body();
        EXPECT_EQ(m.savedPosition().y, 15.0f);
        EXPECT_EQ(body.state().position.y, 15.0f);
        EXPECT_EQ(body.freeState().velocity.x, 1.0f);
        EXPECT_EQ(body.freeState().velocity.y, 0.5f);
        EXPECT_EQ(body.state().heading, 0.25f) << "the node's Euler angles, as they are";
        EXPECT_TRUE(body.terrainFollow()) << "mode 1";
        EXPECT_FALSE(body.steerToAngle());
        EXPECT_FALSE(body.driveEnabled());
        EXPECT_EQ(body.mass(), 1.0f);
        EXPECT_EQ(body.collisionCoeff(), 0.75f);
        EXPECT_EQ(body.maxRotationSpeed(), 90.0f);
        EXPECT_EQ(body.maxRotationAccel(), 180.0f);
        EXPECT_EQ(body.targetState().yawRate, 45.0f) << "50 % of 90";
        m.onRemove();
    }
    piece->destroyTree();
}

// MA 0x001601e0 MAModSubObjectPhysics::StepRotation: the limits hold the
// angles at +max while AngularAccel >= 0 and at -max below 0; a zero limit
// is no limit. The node gets the angles in radians (times 0.017453292f).
TEST(SubObjModifiersG26, PhysicsStepRotationHoldsTheLimits) {
    SceneNode node;
    Probe<MAModSubObjectPhysics> m;
    moe::PropertyBag bag;
    bag.set("MaxHeading", Variant::makeFloat(30.0f));
    bag.set("MaxRoll", Variant::makeFloat(10.0f));
    bag.set("AngularAccel", Variant::makeFloat(5.0f));
    m.loadProperties(bag);
    m.body().state().heading = 45.0f;
    m.body().state().pitch = 500.0f;
    m.body().state().roll = -20.0f;
    m.stepRotation(node);
    EXPECT_EQ(m.body().state().heading, 30.0f);
    EXPECT_EQ(m.body().state().pitch, 500.0f) << "no pitch limit";
    EXPECT_EQ(m.body().state().roll, -20.0f) << "only the positive side";
    float yaw = 0.0f;
    float pitch = 0.0f;
    float roll = 0.0f;
    eulerOf(node, yaw, pitch, roll);
    EXPECT_EQ(yaw, static_cast<float>(30.0 * double(0.017453292f)));
    EXPECT_EQ(pitch, static_cast<float>(500.0 * double(0.017453292f)));

    // (The Moe bag keeps the first value of a key: a new bag.)
    moe::PropertyBag negative;
    negative.set("AngularAccel", Variant::makeFloat(-5.0f));
    m.loadProperties(negative);
    EXPECT_EQ(m.angularAccel(), -5.0f);
    EXPECT_EQ(m.maxHeading(), 30.0f) << "kept";
    m.body().state().heading = 45.0f;
    m.body().state().roll = -20.0f;
    m.stepRotation(node);
    EXPECT_EQ(m.body().state().heading, 45.0f) << "only the negative side";
    EXPECT_EQ(m.body().state().roll, -10.0f);
    m.body().state().heading = -30.0f;
    m.stepRotation(node);
    EXPECT_EQ(m.body().state().heading, -30.0f) << "at the limit: held";
}

// The integration the port plan asks for: building collapse pieces for 200
// fixed game frames (33 ms). A small piece (mode 1) settles on the body's
// ground (0), starts its 700 ms timer within 0.2 of it, fades at 0.75 per
// second and is removed; a large one (mode 2) falls through the ground
// (no terrain follow), starts its 1000 ms timer at y <= 0 (the terrain,
// pending, is flat at 0), fades at 2.0 per second and is removed. Removing a
// piece marks its sub-object for deletion and destroys the node, whose
// listener disables the modifier.
TEST(SubObjModifiersG26, CollapsePiecesFallFadeAndAreRemoved) {
    game::test::registerUnits();
    MoeEntityLibrary lib;
    MoeEntity* building = make(lib, "MoeEntity");
    auto* model = new SceneNode();
    struct Piece {
        SceneNode* node = nullptr;
        MoeEntity* subObject = nullptr;
        std::unique_ptr<Probe<MAModSubObjectPhysics>> modifier;
        float fadeRate = 0.0f;
        std::uint32_t fadeMs = 0;
        std::uint32_t timerFrame = 0;
        std::uint32_t timerSetAt = 0;
        std::uint32_t removedFrame = 0;
        float startY = 0.0f;
        float lastY = 0.0f;
        std::vector<float> alphas;
    };
    Piece pieces[2];
    const float radii[2] = {2.0f, 12.0f};
    const Vec3 starts[2] = {Vec3{0.0f, 20.0f, 0.0f}, Vec3{10.0f, 30.0f, 0.0f}};
    for (int i = 0; i < 2; ++i) {
        Piece& p = pieces[i];
        p.node = nodeWithSphere(radii[i]);
        p.node->setPosition(starts[i]);
        MaterialRenderState opaque;
        opaque.construct();
        opaque.setAlpha(1.0f);
        p.node->setRenderState(opaque);
        model->addChild(p.node);
        p.subObject = make(lib, "MoeSubObject");
        p.modifier = std::make_unique<Probe<MAModSubObjectPhysics>>();
        Probe<MAModSubObjectPhysics>& m = *p.modifier;
        m.join(lib);
        m.attachTo(p.subObject, true);
        m.setTarget(building);
        m.bindTo(p.node);
        moe::PropertyBag bag;
        bag.set("Velocity", Variant::makeVec3(Vec3{1.0f, 0.0f, 0.5f}));
        bag.set("AngularSpeed", Variant::makeFloat(90.0f));
        bag.set("AngularAccel", Variant::makeFloat(90.0f));
        bag.set("HeadingPercent", Variant::makeInt32(100));
        bag.set("MaxHeading", Variant::makeFloat(30.0f));
        m.loadProperties(bag);
        ASSERT_TRUE(m.activate());
        p.startY = starts[i].y;
        p.lastY = starts[i].y;
    }
    model->updateTransforms(true);
    EXPECT_EQ(pieces[0].modifier->mode(), MAModSubObjectPhysics::kModeSmallDebris);
    EXPECT_EQ(pieces[1].modifier->mode(), MAModSubObjectPhysics::kModeLargeDebris);
    pieces[0].fadeRate = 0.75f;
    pieces[0].fadeMs = 700;
    pieces[1].fadeRate = 2.0f;
    pieces[1].fadeMs = 1000;

    gameTimer().reset(100.0005);
    double now = 1.0;
    for (std::uint32_t frame = 1; frame <= 200; ++frame) {
        now += 0.033;
        gameTimer().step(0.033, now);
        const std::uint32_t ms = gameTimer().gameTimeMs();
        for (Piece& p : pieces) {
            if (p.removedFrame != 0)
                continue;
            SCOPED_TRACE(frame);
            Probe<MAModSubObjectPhysics>& m = *p.modifier;
            const std::uint32_t timerBefore = m.removeTime();
            m.update(33); // MA 0x00120950 Tick: ShouldRun, then slot 23
            if (p.subObject->hasFlag(moe_flag::PendingDelete)) {
                p.removedFrame = frame;
                EXPECT_LT(timerBefore, ms) << "removed once the timer has passed";
                EXPECT_EQ(m.boundNode(), nullptr) << "the node is gone";
                EXPECT_FALSE(m.enabledFlag());
                continue;
            }
            const float y = p.node->position().y;
            if (frame > 1) {
                // A landing may bounce the small piece (the body's landing
                // impulse), never above where it started.
                EXPECT_LE(y, p.startY);
                if (p.timerFrame == 0 && p.modifier->mode() == MAModSubObjectPhysics::kModeLargeDebris) {
                    EXPECT_LE(y, p.lastY) << "the large piece only falls";
                }
                float yaw = 0.0f;
                float pitch = 0.0f;
                float roll = 0.0f;
                eulerOf(*p.node, yaw, pitch, roll);
                EXPECT_LE(yaw, static_cast<float>(30.0 * double(0.017453292f)));
            }
            p.lastY = y;
            if (timerBefore == 0 && m.removeTime() != 0) {
                p.timerFrame = frame;
                p.timerSetAt = ms;
                EXPECT_EQ(m.removeTime(), ms + p.fadeMs);
            } else if (timerBefore != 0) {
                p.alphas.push_back(p.node->renderState().alpha);
            }
        }
        model->updateTransforms(true); // the scene update after the Update pass
    }
    for (int i = 0; i < 2; ++i) {
        Piece& p = pieces[i];
        SCOPED_TRACE(i);
        ASSERT_NE(p.timerFrame, 0u) << "the piece reached the ground";
        ASSERT_NE(p.removedFrame, 0u) << "the piece was removed";
        // Removed on the first frame whose time is past the timer.
        const std::uint32_t last = p.timerSetAt + p.fadeMs;
        const auto frameTime = [&](std::uint32_t f) {
            return static_cast<std::uint32_t>(
                ma::ftolU32((100.0005 + 0.033 * static_cast<double>(f)) * 1000.0));
        };
        EXPECT_GT(frameTime(p.removedFrame), last);
        EXPECT_LE(frameTime(p.removedFrame - 1), last);
        // The fade: each frame alpha - frameDt * rate, rounded to float.
        ASSERT_FALSE(p.alphas.empty());
        float alpha = 1.0f;
        for (float a : p.alphas) {
            const auto expected = static_cast<float>(static_cast<double>(alpha) - 0.033 * double(p.fadeRate));
            if (expected >= 0.0f)
                alpha = expected;
            EXPECT_EQ(a, alpha);
        }
        EXPECT_TRUE(p.subObject->hasFlag(moe_flag::PendingDelete));
    }
    // The small piece ends on (or near) the body's ground, within the 0.2 of
    // its timer at the latest; the large one fell through it.
    EXPECT_GE(pieces[0].lastY, 0.0f);
    EXPECT_LT(pieces[0].lastY, pieces[0].startY);
    EXPECT_LT(pieces[1].lastY, 0.0f);
    EXPECT_EQ(lib.pendingDeletes().size(), 2u);
    for (Piece& p : pieces)
        p.modifier->unlink();
    model->destroyTree();
}

// MA 0x00160390 MAModSubObjectPhysics::CheckKillHeight (mode 0): removed
// once the world y is at or below terrain + MinimumY.
TEST(SubObjModifiersG26, PhysicsKillHeight) {
    game::test::registerUnits();
    MoeEntityLibrary lib;
    MoeEntity* sub = make(lib, "MoeSubObject");
    auto* model = new SceneNode();
    auto* piece = new SceneNode();
    model->addChild(piece);
    piece->setPosition(Vec3{0.0f, -9.5f, 0.0f});
    model->updateTransforms(true);
    auto m = std::make_unique<Probe<MAModSubObjectPhysics>>();
    m->join(lib);
    m->attachTo(sub, true);
    m->bindTo(piece);
    m->checkKillHeight(*piece);
    EXPECT_FALSE(sub->hasFlag(moe_flag::PendingDelete)) << "-9.5 is above -10";
    piece->setPosition(Vec3{0.0f, -10.0f, 0.0f});
    model->updateTransforms(true);
    m->checkKillHeight(*piece);
    EXPECT_TRUE(sub->hasFlag(moe_flag::PendingDelete));
    EXPECT_EQ(m->boundNode(), nullptr);
    EXPECT_TRUE(model->children().empty());
    m->unlink();
    model->destroyTree();
}

// MA 0x0015f970: the message receiver reads the message's type and does
// nothing else.
TEST(SubObjModifiersG26, PhysicsIgnoresMessages) {
    struct Msg : MoeMsg {
        Msg() : MoeMsg(nullptr, nullptr) {}
        void post() override {}
    } msg;
    msg.setType(7);
    MAModSubObjectPhysics m;
    m.handleMessage(msg);
    EXPECT_EQ(msg.type(), 7);
}

// MA 0x00161b60 MAModSubObjectBlink::Reset and MA 0x00161d80 Update: the
// node starts hidden, waits Offset ms from the first update, then is shown
// for more than On ms and hidden for more than Off ms in turn.
TEST(SubObjModifiersG26, BlinkTogglesOnItsTimes) {
    SceneNode node;
    Probe<MAModSubObjectBlink> m;
    m.bindTo(&node);
    moe::PropertyBag bag;
    bag.set("Blink Off Time", Variant::makeUInt32(300));
    bag.set("Blink On Time", Variant::makeUInt32(200));
    bag.set("Blink Offset", Variant::makeUInt32(1000));
    bag.set("BlinkOnWhenDisabled", Variant::makeInt32(1));
    ASSERT_TRUE(m.loadProperties(bag));
    EXPECT_TRUE(m.onWhenDisabled());
    EXPECT_TRUE(m.activate());
    EXPECT_EQ(m.wait(), 1000u) << "no random part";
    EXPECT_EQ(node.flags() & 3u, 0u) << "hidden with its children";

    const auto at = [&](std::uint32_t ms) {
        setGameTime(ms);
        EXPECT_TRUE(m.isActiveNow());
        return (node.flags() & 3u) == 3u;
    };
    EXPECT_FALSE(at(5000));
    EXPECT_EQ(m.firstTime(), 5000u);
    EXPECT_FALSE(at(5999)) << "still waiting";
    EXPECT_TRUE(at(6000)) << "off for longer than 300 ms since 0";
    EXPECT_EQ(m.lastToggle(), 6000u);
    EXPECT_TRUE(at(6200)) << "on for 200 ms: not more than On";
    EXPECT_FALSE(at(6201));
    EXPECT_FALSE(at(6501));
    EXPECT_TRUE(at(6502));

    // The random part: RandMod(RandOffset) of the game RNG.
    bag.set("Blink Rand Offset", Variant::makeUInt32(50));
    m.loadProperties(bag);
    EXPECT_TRUE(m.activate());
    EXPECT_GE(m.wait(), 1000u);
    EXPECT_LT(m.wait(), 1050u);
    EXPECT_EQ(m.firstTime(), 0u);
    EXPECT_FALSE(m.on());

    moe::PropertyBag out;
    m.saveProperties(out);
    EXPECT_EQ(out.get("Blink On Time", Variant()).asUInt32(), 200u);
    EXPECT_EQ(out.get("Blink Rand Offset", Variant()).asUInt32(), 50u);
    EXPECT_EQ(out.get("BlinkOnWhenDisabled", Variant()).asInt32(), 1);
}

// MA 0x001628e0 MAModSubObjectOrient::Update: the chosen axes become the
// fixed angles (degrees times 0.017453292f), the others stay.
TEST(SubObjModifiersG26, OrientSetsTheChosenAxes) {
    SceneNode node;
    Transform r;
    r.setEuler(0.1f, 0.2f, 0.3f);
    node.setRotation(r);
    Probe<MAModSubObjectOrient> m;
    m.bindTo(&node);
    moe::PropertyBag bag;
    bag.set("Orientation", Variant::makeVec3(Vec3{90.0f, 45.0f, 30.0f}));
    bag.set("SetX", Variant::makeInt32(1));
    bag.set("SetZ", Variant::makeInt32(1));
    ASSERT_TRUE(m.loadProperties(bag));
    EXPECT_TRUE(m.isActiveNow());
    float yaw = 0.0f;
    float pitch = 0.0f;
    float roll = 0.0f;
    eulerOf(node, yaw, pitch, roll);
    EXPECT_EQ(yaw, static_cast<float>(90.0 * double(0.017453292f)));
    EXPECT_EQ(pitch, 0.2f);
    EXPECT_EQ(roll, static_cast<float>(30.0 * double(0.017453292f)));

    moe::PropertyBag out;
    m.saveProperties(out);
    EXPECT_EQ(out.get("SetY", Variant()).asInt32(), 0);
    EXPECT_EQ(out.get("Orientation", Variant()).asVec3().y, 45.0f);
}

// MA 0x001638c0 MAModSubObjectRotate::Update: a free axis turns at its
// speed; an arc axis swings between start and end, turning back at either.
TEST(SubObjModifiersG26, RotateSpinsAndSwings) {
    SceneNode node;
    Transform r;
    r.setEuler(0.0f, 0.0f, 0.0f);
    node.setRotation(r);
    Probe<MAModSubObjectRotate> m;
    m.bindTo(&node);
    moe::PropertyBag bag;
    bag.set("Rotation Speed", Variant::makeVec3(Vec3{1.0f, 0.0f, 2.0f}));
    bag.set("ArcZStart", Variant::makeFloat(-0.5f));
    bag.set("ArcZEnd", Variant::makeFloat(0.5f));
    bag.set("ArcZEnabled", Variant::makeInt32(1));
    ASSERT_TRUE(m.loadProperties(bag));
    gameTimer().reset(1.0);
    float yaw = 0.0f;
    float roll = 0.0f;
    float arcSpeed = 0.0f;
    for (int i = 0; i < 12; ++i) {
        gameTimer().step(0.1, 2.0 + i);
        EXPECT_TRUE(m.isActiveNow());
        yaw = static_cast<float>(0.1 * 1.0 + double(yaw));
        if (arcSpeed == 0.0f)
            arcSpeed = 2.0f;
        const auto next = static_cast<float>(0.1 * double(arcSpeed) + double(roll));
        roll = next;
        if (next > 0.5f) {
            roll = 0.5f;
            arcSpeed = -2.0f;
        } else if (next < -0.5f) {
            arcSpeed = 2.0f;
            roll = -0.5f;
        }
        float y = 0.0f;
        float p = 0.0f;
        float z = 0.0f;
        eulerOf(node, y, p, z);
        EXPECT_EQ(y, yaw) << i;
        EXPECT_EQ(z, roll) << i;
        EXPECT_EQ(m.arc(2).speed, arcSpeed) << i;
    }
    EXPECT_EQ(m.arc(0).speed, 0.0f) << "a free axis keeps no arc speed";

    // CopyFrom (MA 0x00163260) honours keepIdentity.
    MAModSubObjectRotate copy;
    copy.copyFrom(m, true);
    EXPECT_FALSE(copy.arc(2).enabled);
    copy.copyFrom(m, false);
    EXPECT_TRUE(copy.arc(2).enabled);
    EXPECT_EQ(copy.arc(2).end, 0.5f);
    EXPECT_EQ(copy.speed().z, 2.0f);
}

// MA 0x00164a30 MAModSubObjectSound::ShouldRun: only the enabled flag and an
// MACorporal target's warning level; MA 0x001648e0 Update without a voice
// (never created) only clears the first-frame flag.
TEST(SubObjModifiersG26, SoundGateAndUpdate) {
    game::test::registerUnits();
    MoeEntityLibrary lib;
    Probe<MAModSubObjectSound> m;
    m.join(lib);
    EXPECT_TRUE(m.shouldRun()) << "no target";
    MoeEntity* corporal = make(lib, "MACorporal");
    m.setTarget(corporal);
    EXPECT_TRUE(m.shouldRun()) << "no warning level";
    m.setWarningLevel(1);
    EXPECT_FALSE(m.shouldRun()) << "the corporal's slot 26 answers 0";
    MoeEntity* plain = make(lib, "MoeEntity");
    m.setTarget(plain);
    EXPECT_TRUE(m.shouldRun()) << "not an MACorporal";
    m.setEnabled(false);
    EXPECT_FALSE(m.shouldRun());

    SceneNode node;
    m.bindTo(&node);
    EXPECT_TRUE(m.isActiveNow());
    EXPECT_FALSE(m.firstFrame());
    EXPECT_FALSE(m.played());

    moe::PropertyBag bag;
    bag.set("SoundResource", Variant::makeString(std::string("hum.wav\0junk", 12)));
    bag.set("SoundMinDist", Variant::makeFloat(5.0f));
    bag.set("SoundLoop", Variant::makeInt32(0));
    bag.set("Delay", Variant::makeUInt32(250));
    EXPECT_TRUE(m.loadProperties(bag));
    EXPECT_EQ(m.soundResource(), "hum.wav");
    EXPECT_EQ(m.minDist(), 5.0f);
    EXPECT_EQ(m.maxDist(), 1000.0f);
    EXPECT_FALSE(m.loop());
    EXPECT_TRUE(m.overrideDist());
    EXPECT_EQ(m.delay(), 250u);
    EXPECT_EQ(m.startTime(), 250u);
    moe::PropertyBag out;
    m.saveProperties(out);
    EXPECT_EQ(out.get("Delay", Variant()).asUInt32(), 250u);
    EXPECT_EQ(out.get("SoundLoop", Variant()).asInt32(), 0);
    m.onRemove();
    EXPECT_EQ(m.voice(), nullptr);
}
