// The mgFX particle pool and emitters (unit E12; local/re/maps/fx.md 7).
// Reference values are worked out by hand from the listing (MA 0x0020f640
// UpdateParticle, 0x0020f920 Emit, 0x0020ff80 InitSpawnPosition, 0x00210050
// UpdateParticles, 0x00210670 AllocParticle, 0x0020de00/0x0020da30 the
// pool). The sequencer (unit E11) is pending: the effect sits at the origin
// with no drift.

#include "FxTestSupport.h"
#include "core/Random.h"
#include "core/X87.h"
#include "engine/core/GameTimer.h"
#include "engine/core/Memory.h"
#include "engine/fx/Controller.h"
#include "engine/fx/Manager.h"
#include "engine/fx/NodeParticleEmitter.h"
#include "engine/fx/OrientedMeshEmitter.h"
#include "engine/fx/ParticleEmitter.h"
#include "engine/fx/ParticleModule.h"
#include "engine/fx/Sequencer.h"
#include "engine/scene/SceneNode.h"

#include <gtest/gtest.h>

#include <cmath>
#include <memory>
#include <vector>

namespace ma::engine::mgfx {
namespace {

using test::crtStateAfter;
using test::TestEmitter;

std::unique_ptr<ParticleModule> makeModule() {
    return std::make_unique<ParticleModule>(nullptr, nullptr);
}

TEST(FxParticleModule, PoolIsAStackOfTenThousandZeroedRecords) {
    auto module = makeModule();
    EXPECT_EQ(module->freeCount(), 10000);
    // The free list is filled in address order and used from the back.
    Particle* first = module->allocParticle();
    EXPECT_EQ(first, module->record(9999));
    EXPECT_EQ(first->age, 0.0f);
    EXPECT_EQ(first->color[kAlpha], 0);
    Particle* second = module->allocParticle();
    EXPECT_EQ(second, module->record(9998));
    EXPECT_EQ(module->freeCount(), 9998);
    module->freeParticle(first);
    EXPECT_EQ(module->allocParticle(), first);
    // A null given back is handed out again (and counted).
    module->freeParticle(nullptr);
    EXPECT_EQ(module->freeCount(), 9999);
    EXPECT_EQ(module->allocParticle(), nullptr);
    EXPECT_EQ(module->freeCount(), 9998);
}

TEST(FxParticleModule, NamesAndEmitterTypes) {
    auto module = makeModule();
    char name[64] = {};
    module->name(name);
    EXPECT_STREQ(name, "ParticleFX Module");
    EXPECT_EQ(module->nameLength(), 17);
    EXPECT_EQ(module->controllerTypeCount(), 0);
    EXPECT_EQ(module->emitterTypeCount(), 1);
    ModuleTypeInfo info;
    module->emitterTypeInfo(0, &info);
    EXPECT_STREQ(info.name, "Particle Emitter");
    module->controllerTypeInfo(0, &info);
    EXPECT_STREQ(info.name, "Sine Wave Controller");

    Emitter* e = nullptr;
    module->createEmitter(nullptr, 0, &e);
    EXPECT_NE(dynamic_cast<ParticleEmitter*>(e), nullptr);
    e->destroy();
    module->createEmitter(nullptr, 1, &e);
    EXPECT_NE(dynamic_cast<NodeParticleEmitter*>(e), nullptr);
    e->destroy();
    module->createEmitter(nullptr, 2, &e);
    EXPECT_NE(dynamic_cast<OrientedMeshEmitter*>(e), nullptr);
    e->destroy();
    module->createEmitter(nullptr, 3, &e);
    EXPECT_EQ(e, nullptr);
    Controller* c = reinterpret_cast<Controller*>(1);
    module->createController(nullptr, 0, &c);
    EXPECT_EQ(c, nullptr);
}

TEST(FxEmitter, ParameterTable) {
    auto module = makeModule();
    TestEmitter e(nullptr, nullptr, nullptr, module.get());
    // The defaults (MA 0x00210730).
    EXPECT_EQ(e.get(0x18), 33.0f);
    EXPECT_EQ(e.get(0x1b), -1.0f);
    EXPECT_EQ(e.get(0x1f), -1.0f);
    EXPECT_EQ(e.get(0x27), -1.0f);
    EXPECT_EQ(e.get(0x32), 8100.0f);
    EXPECT_TRUE(e.isEnabled());
    EXPECT_EQ(e.alphaOverride(), -1.0f);

    // The plain floats come back as they went in.
    for (std::uint32_t id :
         {0x00u, 0x04u, 0x05u, 0x06u, 0x07u, 0x08u, 0x09u, 0x0au, 0x0bu, 0x0cu, 0x0du, 0x0eu, 0x0fu,
          0x10u, 0x11u, 0x12u, 0x13u, 0x14u, 0x15u, 0x16u, 0x17u, 0x1au, 0x1cu, 0x1du, 0x1eu, 0x20u,
          0x21u, 0x22u, 0x23u, 0x24u, 0x25u, 0x29u, 0x2bu, 0x2cu, 0x2du, 0x2eu, 0x2fu, 0x30u, 0x31u}) {
        const auto v = static_cast<float>(id) + 0.25f;
        e.set(id, v);
        EXPECT_EQ(e.get(id), v) << id;
    }
    // The integers are rounded to nearest, ties to even (inline FISTP).
    e.set(0x18, 2.5f);
    EXPECT_EQ(e.get(0x18), 2.0f);
    e.set(0x27, 3.5f);
    EXPECT_EQ(e.get(0x27), 4.0f);
    e.set(0x32, 100.5f);
    EXPECT_EQ(e.get(0x32), 100.0f);
    // The flags are "not 0" (a NaN sets them).
    for (std::uint32_t id : {0x19u, 0x26u, 0x28u, 0x2au}) {
        e.set(id, 0.5f);
        EXPECT_EQ(e.get(id), 1.0f) << id;
        e.set(id, 0.0f);
        EXPECT_EQ(e.get(id), 0.0f) << id;
        e.set(id, std::nanf(""));
        EXPECT_EQ(e.get(id), 1.0f) << id;
    }
    // Ids 1-3 (the input slots) and the types' 0x1b and 0x1f do nothing here.
    e.set(0x01, 9.0f);
    EXPECT_EQ(e.get(0x01), -12345.0f);
    e.set(0x1b, 3.0f);
    EXPECT_EQ(e.get(0x1b), -1.0f);
    // Stop clears the rate; the alpha override is kept as given.
    e.set(0x00, 50.0f);
    e.stop();
    EXPECT_EQ(e.get(0x00), 0.0f);
    e.setAlphaOverride(0.5f);
    EXPECT_EQ(e.alphaOverride(), 0.5f);
}

TEST(FxEmitter, QueryInterfaceAndBinding) {
    auto module = makeModule();
    TestEmitter e(nullptr, nullptr, nullptr, module.get());
    void* out = nullptr;
    e.queryInterface(&iid::kParameters, &out);
    EXPECT_EQ(out, static_cast<ParameterInterface*>(&e));
    e.queryInterface(&iid::kEmitter, &out);
    EXPECT_EQ(out, static_cast<Emitter*>(&e));
    e.queryInterface(&iid::kController, &out);
    EXPECT_EQ(out, nullptr);
    // Below 0x10 the sequencer drives the parameter; from 0x10 the emitter
    // keeps the controller as a curve.
    EXPECT_TRUE(e.bindController(0x07, 0));
    EXPECT_FALSE(e.bindController(0x10, 0));
    EXPECT_FALSE(e.bindController(0x40, 0));
}

TEST(FxEmitter, UpdateParticleSteps) {
    auto module = makeModule();
    TestEmitter e(nullptr, nullptr, nullptr, module.get());
    e.set(param::kGravity, 4.0f);
    Particle p;
    p.ageRate = 0.5f;
    p.angularVelocity = {1.0f, 2.0f, 3.0f};
    p.velocity = {4.0f, 10.0f, -4.0f};
    p.initialVelocity = p.velocity;
    p.deceleration = {2.0f, 1.0f, 2.0f};
    ASSERT_TRUE(e.updateParticle(p, 0.5f));
    EXPECT_EQ(p.age, 0.25f);
    EXPECT_EQ(p.rotation, (Vec3{0.5f, 1.0f, 1.5f}));
    // X from above: 4 - 0.5 * 2; Y: (10 - 0.5 * 1) - 0.5 * 4; Z from below:
    // 0.5 * 2 + (-4).
    EXPECT_EQ(p.velocity, (Vec3{3.0f, 7.5f, -3.0f}));
    EXPECT_EQ(p.position, (Vec3{1.5f, 3.75f, -1.5f}));

    // The X/Z deceleration stops at 0 from either side; Y does not stop.
    Particle q;
    q.velocity = {0.5f, 0.5f, -0.5f};
    q.initialVelocity = {0.5f, 0.5f, -0.5f};
    q.deceleration = {2.0f, 2.0f, 2.0f};
    ASSERT_TRUE(e.updateParticle(q, 0.5f));
    EXPECT_EQ(q.velocity.x, 0.0f);
    EXPECT_EQ(q.velocity.y, 0.5f - 1.0f - 2.0f);
    EXPECT_EQ(q.velocity.z, 0.0f);
    // A deceleration of 0 (or below) leaves X and Z alone.
    Particle r;
    r.velocity = {1.0f, 0.0f, 1.0f};
    r.deceleration = {-1.0f, 0.0f, 0.0f};
    ASSERT_TRUE(e.updateParticle(r, 0.25f));
    EXPECT_EQ(r.velocity.x, 1.0f);
    EXPECT_EQ(r.velocity.z, 1.0f);
}

TEST(FxEmitter, UpdateParticleKeepsTheYDifferenceUnrounded) {
    // The first Y difference is stored, then the gravity is taken from the
    // unrounded value (MA 0x0020f640's non-popping FST).
    auto module = makeModule();
    TestEmitter e(nullptr, nullptr, nullptr, module.get());
    const float gravity = 0x1.7645a2p-1f;       // 0.731f
    const float deceleration = 0x1.8d48d4p-22f; // 3.7e-7f
    e.set(param::kGravity, gravity);
    Particle p;
    p.velocity = {0.0f, 1.0f, 0.0f};
    p.deceleration = {0.0f, deceleration, 0.0f};
    const float dt = 0.1f;
    ASSERT_TRUE(e.updateParticle(p, dt));
    const X87 first = 1.0 - static_cast<X87>(dt) * deceleration;
    const auto expected = static_cast<float>(first - static_cast<X87>(dt) * gravity);
    EXPECT_EQ(p.velocity.y, expected);
    // Rounding the first difference first would give another float here.
    EXPECT_NE(
        static_cast<float>(static_cast<X87>(static_cast<float>(first)) - static_cast<X87>(dt) * gravity),
        expected);
}

TEST(FxEmitter, UpdateParticleDeathAndAttachment) {
    auto module = makeModule();
    TestEmitter e(nullptr, nullptr, nullptr, module.get());
    Particle p;
    p.age = 0.75f;
    p.ageRate = 1.0f;
    EXPECT_FALSE(e.updateParticle(p, 0.25f)); // exactly 1: dead
    EXPECT_EQ(p.age, 1.0f);
    // A NaN age lives on.
    Particle n;
    n.age = std::nanf("");
    EXPECT_TRUE(e.updateParticle(n, 0.25f));

    // Attached: moved by the effect's move since the last emission (the
    // effect is at the origin, its last position (1, 2, 3)).
    e.set(param::kAttached, 1.0f);
    e.setPreviousPosition({1.0f, 2.0f, 3.0f});
    Particle a;
    a.position = {10.0f, 10.0f, 10.0f};
    ASSERT_TRUE(e.updateParticle(a, 0.25f));
    EXPECT_EQ(a.position, (Vec3{9.0f, 8.0f, 7.0f}));
}

TEST(FxEmitter, ColourCurvesWrapAndRoundToEven) {
    auto module = makeModule();
    TestEmitter e(nullptr, nullptr, nullptr, module.get());
    LinearFadeController red;
    LinearFadeController green;
    LinearFadeController blue;
    LinearFadeController alpha;
    const auto setEnds = [](LinearFadeController& c, float v) {
        c.setParameter(0, &v);
        c.setParameter(1, &v);
    };
    setEnds(red, 300.0f);   // 300 & 0xff = 44
    setEnds(green, -1.0f);  // 0xff
    setEnds(blue, 254.5f);  // ties to even: 254
    setEnds(alpha, 255.5f); // 256: 0
    e.setCurve(param::kRed, &red);
    e.setCurve(param::kGreen, &green);
    e.setCurve(param::kBlue, &blue);
    e.setCurve(param::kAlpha, &alpha);
    Particle p;
    ASSERT_TRUE(e.updateParticle(p, 0.0f));
    EXPECT_EQ(p.color[kRed], 44);
    EXPECT_EQ(p.color[kGreen], 255);
    EXPECT_EQ(p.color[kBlue], 254);
    EXPECT_EQ(p.color[kAlpha], 0);
    // The size curve is evaluated at the new age, the velocity curves too.
    LinearFadeController size;
    const float s0 = 0.0f;
    const float s1 = 8.0f;
    size.setParameter(0, &s0);
    size.setParameter(1, &s1);
    e.setCurve(param::kSize, &size);
    Particle q;
    q.ageRate = 1.0f;
    ASSERT_TRUE(e.updateParticle(q, 0.25f));
    EXPECT_EQ(q.size, 2.0f);
}

TEST(FxEmitter, EmitCountsDrawsAndInitialises) {
    auto module = makeModule();
    TestEmitter e(nullptr, nullptr, nullptr, module.get());
    e.set(param::kRate, 100.0f);
    e.set(param::kLifetime, 0.5f);
    e.set(param::kSize, 2.0f);
    e.set(param::kRed, 10.0f);
    e.set(param::kGreen, 20.0f);
    e.set(param::kBlue, 30.0f);
    e.set(param::kAlpha, 300.0f);
    e.set(param::kVelocityX, 1.0f);
    e.set(param::kVelocityY, 2.0f);
    e.set(param::kVelocityZ, 3.0f);
    e.setPreviousPosition({3.0f, 0.0f, 0.0f});

    const std::uint32_t before = crtRand().state();
    e.emit(33);
    // round(100 * 0.033) = 3 particles, 12 rand() each.
    ASSERT_EQ(e.particles().size(), 3u);
    EXPECT_EQ(e.particleCount(), 3);
    EXPECT_EQ(crtRand().state(), crtStateAfter(before, 36));
    EXPECT_EQ(e.lastEmitMs(), 33u);
    EXPECT_EQ(module->freeCount(), 9997);
    // The pool hands out its highest records first.
    EXPECT_EQ(e.particles()[0], module->record(9999));
    // The emission point walks from the last position (3, 0, 0) to the
    // effect's (the origin) in steps of float(1/3) * -3 = -1.
    EXPECT_EQ(e.particles()[0]->position.x, 2.0f);
    EXPECT_EQ(e.particles()[1]->position.x, 1.0f);
    EXPECT_EQ(e.particles()[2]->position.x, 0.0f);
    EXPECT_EQ(e.emitPoint().x, -1.0f);
    EXPECT_EQ(e.previousPosition(), (Vec3{0.0f, 0.0f, 0.0f}));
    const Particle& p = *e.particles()[0];
    EXPECT_EQ(p.age, 0.0f);
    EXPECT_EQ(p.ageRate, 2.0f);
    EXPECT_EQ(p.size, 2.0f);
    EXPECT_EQ(p.color[kRed], 10);
    EXPECT_EQ(p.color[kGreen], 20);
    EXPECT_EQ(p.color[kBlue], 30);
    EXPECT_EQ(p.color[kAlpha], 44);
    EXPECT_EQ(p.velocity, (Vec3{1.0f, 2.0f, 3.0f}));
    EXPECT_EQ(p.initialVelocity, p.velocity);
    EXPECT_EQ(p.rotation, (Vec3{0.0f, 0.0f, 0.0f}));
}

TEST(FxEmitter, EmitJittersInWorldAxes) {
    auto module = makeModule();
    TestEmitter e(nullptr, nullptr, nullptr, module.get());
    e.set(param::kRate, 30.0f);
    e.set(param::kLifetime, 1.0f);
    e.set(0x08, 2.0f); // spawn box x
    e.set(0x0d, 4.0f); // velocity jitter z
    e.set(0x31, 1.0f); // roll jitter
    CrtRand draws = crtRand();
    e.emit(34); // round(30 * 0.034) = 1
    ASSERT_EQ(e.particles().size(), 1u);
    const Particle& p = *e.particles()[0];
    const int rx = draws.next();
    draws.next();
    draws.next();
    const int rVz = draws.next();
    for (int i = 0; i < 5; ++i)
        draws.next();
    const int rRoll = draws.next();
    // InitSpawnPosition: (r * k - 0.5) * box, plus the emission point.
    const float sx = static_cast<float>((static_cast<X87>(rx) * kRandScale - 0.5f) * 2.0f);
    EXPECT_EQ(p.position.x, sx); // the emission point is the origin
    // Emit's jitters: r * k * w - w * 0.5.
    EXPECT_EQ(p.velocity.z, static_cast<float>(static_cast<X87>(rVz) * kRandScale * 4.0f - 4.0 * 0.5f));
    EXPECT_EQ(p.rotation.z, static_cast<float>(static_cast<X87>(rRoll) * kRandScale * 1.0f - 1.0 * 0.5f));
}

TEST(FxEmitter, LowRatesWaitForTheirFirstParticle) {
    auto module = makeModule();
    TestEmitter e(nullptr, nullptr, nullptr, module.get());
    e.set(param::kRate, 10.0f);
    e.set(param::kLifetime, 1.0f);
    e.emit(33); // 0.33: none, and the emission clock stays
    EXPECT_TRUE(e.particles().empty());
    EXPECT_EQ(e.lastEmitMs(), 0u);
    e.emit(66); // 0.66: one
    EXPECT_EQ(e.particles().size(), 1u);
    EXPECT_EQ(e.lastEmitMs(), 66u);
    // A rate of 0 moves the clock without emitting.
    e.set(param::kRate, 0.0f);
    e.emit(99);
    EXPECT_EQ(e.particles().size(), 1u);
    EXPECT_EQ(e.lastEmitMs(), 99u);
}

TEST(FxEmitter, EmissionFollowsTheFreeMemory) {
    auto module = makeModule();
    TestEmitter e(nullptr, nullptr, nullptr, module.get());
    e.set(param::kRate, 1000.0f);
    e.set(param::kLifetime, 1.0f);
    const mem::MemoryStatus saved = mem::memoryStatus();
    mem::MemoryStatus low = saved;
    low.availablePhysical = 0x90000; // below 600 KiB: nothing
    mem::setMemoryStatus(low);
    mem::newFrame();
    const std::uint32_t before = crtRand().state();
    e.emit(100);
    EXPECT_TRUE(e.particles().empty());
    EXPECT_EQ(e.lastEmitMs(), 100u);
    EXPECT_EQ(crtRand().state(), before);
    // Between 600 KiB and 1.6 MiB the rate is scaled down from 1 to 0.3.
    low.availablePhysical = 0x113000;
    mem::setMemoryStatus(low);
    mem::newFrame();
    e.emit(200);
    const auto scale =
        static_cast<float>(static_cast<X87>(0x113000 - 0x96000) * std::bit_cast<float>(0x3583126fu) *
                               std::bit_cast<float>(0x3f333333u) +
                           std::bit_cast<float>(0x3e99999au));
    const auto elapsed = static_cast<float>(100.0 * std::bit_cast<float>(0x3a83126fu));
    EXPECT_EQ(static_cast<std::int64_t>(e.particles().size()),
              fistpNearest(static_cast<X87>(scale) * 1000.0f * elapsed));
    EXPECT_LT(e.particles().size(), 100u);
    mem::setMemoryStatus(saved);
    mem::newFrame();
}

TEST(FxEmitter, UpdateParticlesAgesFreesAndMeasures) {
    auto module = makeModule();
    TestEmitter e(nullptr, nullptr, nullptr, module.get());
    e.set(param::kRate, 100.0f);
    e.set(param::kLifetime, 0.5f);
    e.setPreviousPosition({3.0f, 0.0f, 4.0f});
    e.emit(20); // two, at (1.5, 0, 2) and the origin
    ASSERT_EQ(e.particles().size(), 2u);
    gameTimer().reset(0.0);
    gameTimer().step(0.25, 1.0);
    ASSERT_EQ(gameTimer().frameDt(), 0.25);
    e.updateParticles(0);
    // The first update takes the emission point as the last position.
    EXPECT_EQ(e.previousPosition(), (Vec3{0.0f, 0.0f, 0.0f}));
    EXPECT_EQ(e.particles()[0]->age, 0.5f);
    // The radius around the effect: |(1.5, 0, 2)| = 2.5.
    EXPECT_EQ(e.boundingRadius(), 2.5);
    e.updateParticles(0); // age 1: both die, are freed and popped
    EXPECT_TRUE(e.particles().empty());
    EXPECT_TRUE(e.isEmpty());
    EXPECT_EQ(e.particleCount(), 0);
    EXPECT_EQ(module->freeCount(), 10000);
}

TEST(FxEmitter, AnEmptyPoolMakesTheEmitterTakeItsOldest) {
    auto module = makeModule();
    TestEmitter e(nullptr, nullptr, nullptr, module.get());
    e.set(param::kRate, 60.0f);
    e.set(param::kLifetime, 1.0f);
    e.emit(33); // round(1.98) = 2
    ASSERT_EQ(e.particles().size(), 2u);
    Particle* oldest = e.particles()[0];
    std::vector<Particle*> drained;
    while (Particle* p = module->allocParticle())
        drained.push_back(p);
    EXPECT_EQ(drained.size(), 9998u);
    e.set(param::kRate, 30.0f);
    e.emit(66); // round(0.99) = 1: the oldest is taken back
    ASSERT_EQ(e.particles().size(), 2u);
    EXPECT_EQ(e.particles()[1], oldest);
    EXPECT_EQ(e.particleCount(), 2);
    for (Particle* p : drained)
        module->freeParticle(p);
}

TEST(FxEmitter, DestructionGivesBackTheHolesToo) {
    auto module = makeModule();
    auto* e = new TestEmitter(nullptr, nullptr, nullptr, module.get());
    e->set(param::kRate, 100.0f);
    e->set(param::kLifetime, 1.0f);
    e->emit(30); // three
    ASSERT_EQ(e->particles().size(), 3u);
    Particle* first = e->particles()[0];
    Particle* last = e->particles()[2];
    e->freeParticle(1); // a hole in the middle
    EXPECT_EQ(e->particles()[1], nullptr);
    EXPECT_EQ(module->freeCount(), 9998);
    e->destroy();
    // Every slot went back, the hole as a null.
    EXPECT_EQ(module->freeCount(), 10001);
    EXPECT_EQ(module->allocParticle(), last);
    EXPECT_EQ(module->allocParticle(), nullptr);
    EXPECT_EQ(module->allocParticle(), first);
}

TEST(FxNodeParticleEmitter, KeepsANodePerParticle) {
    auto module = makeModule();
    NodeParticleEmitter e(nullptr, nullptr, nullptr, module.get());
    float rate = 100.0f;
    float lifetime = 1.0f;
    e.setParameter(param::kRate, &rate);
    e.setParameter(param::kLifetime, &lifetime);
    e.emit(30);
    ASSERT_EQ(e.particles().size(), 3u);
    // No model while the sequencer is pending: the node slots are empty.
    EXPECT_EQ(e.nodes().size(), 3u);
    e.freeParticle(0);
    e.popDeadFront();
    EXPECT_EQ(e.particles().size(), 2u);
    EXPECT_EQ(e.nodes().size(), 2u);
    // Its parameter 0x1f is its own; render does nothing.
    float model = -1.0f;
    e.setParameter(param::kModel, &model);
    float out = 0.0f;
    e.getParameter(param::kModel, &out);
    EXPECT_EQ(out, -1.0f);
    e.render();
}

TEST(FxNodeParticleEmitter, SyncPlacesTheNode) {
    engine::SceneNode node;
    Particle p;
    p.position = {1.0f, 2.0f, 3.0f};
    p.rotation = {0.0f, 0.0f, 0.0f};
    p.size = 2.0f;
    p.color[kAlpha] = 128;
    NodeParticleEmitter::syncParticleNode(&p, &node, 3);
    EXPECT_EQ(node.position(), p.position);
    EXPECT_EQ(node.scale(), (Vec3{2.0f, 2.0f, 2.0f}));
    EXPECT_EQ((node.renderState().bits >> 2) & 7, 3u);
    EXPECT_NE(node.renderState().mask & MaterialRenderState::kAlphaSet, 0u);
    EXPECT_EQ(node.renderState().alpha, static_cast<float>(128.0 * std::bit_cast<float>(0x3b808081u)));
    // Alpha 255 gives a little more than 1: the node keeps its alpha.
    engine::SceneNode full;
    p.color[kAlpha] = 255;
    NodeParticleEmitter::syncParticleNode(&p, &full, 1);
    EXPECT_EQ(full.renderState().mask & MaterialRenderState::kAlphaSet, 0u);
}

TEST(FxParticle, DrawStateBlendsOnlyTheLastGameFrame) {
    const std::uint32_t frame = engine::SceneNode::gameFrame();
    Particle p;
    p.position = {0.0f, 0.0f, 0.0f};
    p.size = 1.0f;
    p.color[kAlpha] = 100;
    p.keepPrevious(frame);
    p.position = {2.0f, 4.0f, 6.0f};
    p.size = 3.0f;
    p.color[kAlpha] = 200;
    // Drawn after that game frame ended (SceneNode::finishGameFrame).
    const Particle half = p.drawState(0.5f, frame + 1);
    EXPECT_EQ(half.position, (Vec3{1.0f, 2.0f, 3.0f}));
    EXPECT_EQ(half.size, 2.0f);
    EXPECT_EQ(half.color[kAlpha], 150);
    // Alpha 1, or a state not kept in the last game frame: as it is.
    EXPECT_EQ(p.drawState(1.0f, frame + 1).position, p.position);
    EXPECT_EQ(p.drawState(0.5f, frame).position, p.position);
    EXPECT_EQ(p.drawState(0.5f, frame + 2).position, p.position);
}

// OpenMA (frame rate, docs/framerate.md 3.11): between two game frames the
// particles of an attached emitter (parameter 0x2a) are drawn on the
// effect's drawn node, also when the node jumps; one born in the last game
// frame (which has no state of the game frame before) where it is relative
// to the node, instead of where the game frame put it, a game frame's move
// ahead of the drawn node (the MD_Coolant_Glow sprites on a walking Cougar).
// The particles of an emitter that is not attached, the newborn one
// included, stay where they are in the world: carried with the node over
// its first game frame, a newborn one would be left behind at the next.
TEST(FxEmitter, AttachedParticlesAreDrawnWithTheEffectsNode) {
    auto module = makeModule();
    for (const bool attached : {true, false}) {
        SCOPED_TRACE(attached);
        Manager manager;
        auto* sequencer = new Sequencer(&manager);
        auto* node = new engine::SceneNode(); // the effect's node
        sequencer->setOwnerNode(node);
        auto e = std::make_unique<TestEmitter>(sequencer, nullptr, nullptr, module.get());
        e->set(param::kRate, 30.0f); // one particle a game frame
        e->set(param::kLifetime, 10.0f);
        e->set(param::kSize, 1.0f);
        e->set(param::kAttached, attached ? 1.0f : 0.0f);
        gameTimer().reset(0.0);
        gameTimer().step(1.0 / 30.0, 1.0);
        // A game frame: the node moves to z (the fx node feeds its world
        // position to the sequencer, MA 0x0020e910), the emitter updates.
        std::uint32_t t = 0;
        const auto gameFrame = [&](float z) {
            node->setPosition({0.0f, 0.0f, z});
            node->updateTransforms(false);
            sequencer->position() = node->worldPosition();
            t += 33;
            e->update(t);
            engine::SceneNode::finishGameFrame();
        };
        node->updateTransforms(true);
        for (int frame = 0; frame < 4; ++frame)
            gameFrame(static_cast<float>(frame)); // 1 unit a game frame
        ASSERT_EQ(e->particles().size(), 4u);
        const Particle* newborn = e->particles().back();
        const Vec3 nodeNow = node->world().row(3);
        for (const float alpha : {0.0f, 0.25f, 0.5f, 0.75f}) {
            SCOPED_TRACE(alpha);
            const Emitter::DrawnFrame f = e->drawnFrame(alpha);
            const Vec3 nodeDrawn = node->drawWorld(alpha).row(3);
            EXPECT_EQ(nodeDrawn.z, 2.0f + alpha);
            for (const Particle* p : e->particles()) {
                const Vec3 drawn = e->drawnParticle(*p, f).position;
                if (attached) {
                    // Where it is relative to the node, on the drawn node.
                    EXPECT_NEAR(drawn.z - nodeDrawn.z, p->position.z - nodeNow.z, 1e-6f);
                } else {
                    EXPECT_EQ(drawn.z, p->position.z)
                        << "a particle left in the world" << (p == newborn ? " (newborn)" : "");
                }
            }
        }
        // At alpha 1, the game frame's state.
        EXPECT_EQ(e->drawnParticle(*newborn, e->drawnFrame(1.0f)).position, newborn->position);
        if (attached) {
            // The node jumps 1000 units: drawn where it lands, its attached
            // particles with it (not blended across the jump).
            gameFrame(1000.0f);
            EXPECT_FALSE(node->drawsBlended());
            const Emitter::DrawnFrame f = e->drawnFrame(0.5f);
            for (const Particle* p : e->particles())
                EXPECT_NEAR(e->drawnParticle(*p, f).position.z, p->position.z, 1e-3f);
        }
        e.reset();
        delete sequencer;
        node->destroyTree();
    }
}

} // namespace
} // namespace ma::engine::mgfx
