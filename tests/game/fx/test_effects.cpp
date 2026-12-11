// Unit G21: the effect entities and the wrecks without game data: the
// constructors' values, the properties, the blast and kill timers, the
// attachment, the cluster's line of effects, the shield's recharge, the
// rubble's damage window, the wreck's life and the wreck limiter's queue
// (docs/parity/G21-effects-pickups.md). Each test names the original function
// whose rule it checks. The calls into units not ported yet answer their
// neutral values (game/fx/G21Pending.h).
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeMsg.h"
#include "engine/physics/MoePhysicsBody.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/entity/MACorporal.h"
#include "game/fx/MACorporalDestroyed.h"
#include "game/fx/MAEffect.h"
#include "game/fx/MAEffectCluster.h"
#include "game/fx/MAEffectShield.h"
#include "game/fx/MARubble.h"
#include "game/mech/MAMessages.h"
#include "game/world/Game.h"
#include "game/world/GameRandom.h"
#include "game/world/MAGameState.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

#include <optional>
#include <string_view>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::MoeEntity;
using moe::Variant;

namespace {

void registerUnits() {
    static const bool registered = [] {
        registerAll(engine::registry());
        return true;
    }();
    (void)registered;
}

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

// Registry, World, clock and message queue reset around each test.
class G21Effects : public ::testing::Test {
protected:
    void SetUp() override {
        registerUnits();
        World::destroy();
        game_state::reset();
        engine::gameTimer().reset(0.0);
        engine::MoeMsgQueue::get().clear();
        MACorporalDestroyed::constructWrecks();
    }
    void TearDown() override {
        engine::MoeMsgQueue::get().clear();
        MACorporalDestroyed::constructWrecks();
        World::destroy();
        game_state::reset();
        engine::gameTimer().reset(0.0);
    }

    engine::MoeEntityLibrary library;
};

} // namespace

// MA 0x001309f0 MAEffect::MAEffect: no blast, no attachment, no timers,
// player index -1, indestructible, MoeEntity's flag 0x8, shadows (0x8000)
// and 0x4000 cleared, not collidable.
TEST_F(G21Effects, EffectConstructor) {
    MAEffect e;
    EXPECT_EQ(e.blastDamage(), 0u);
    EXPECT_EQ(e.blastRadius(), 0.0f);
    EXPECT_EQ(e.blastDelay(), 0.0f);
    EXPECT_FALSE(e.blastDone());
    EXPECT_EQ(e.attachedUid(), 0u);
    EXPECT_FALSE(e.killPending());
    EXPECT_EQ(e.directDamage(), 0u);
    EXPECT_EQ(e.playerIndex(), -1);
    EXPECT_TRUE(e.indestructible());
    EXPECT_TRUE(e.hasFlag(engine::moe_flag::Group));
    EXPECT_EQ(e.corporalFlags() & (corporal_flag::CastShadows | 0x4000u), 0u);
    EXPECT_FALSE(e.isCollidable());
    EXPECT_STREQ(e.typeName(), "3D Effect/Object");
    EXPECT_EQ(e.classInfo()->name, "MAEffect");
}

// MA 0x00131740 / 0x00131490: the blast keys, the current values by
// default; the done flag an int32.
TEST_F(G21Effects, EffectProperties) {
    MAEffect e;
    moe::PropertyBag bag;
    bag.set("EffectBlastDamage", Variant::makeUInt32(120));
    bag.set("EffectBlastRadius", Variant::makeFloat(25.0f));
    bag.set("EffectBlastDelay", Variant::makeFloat(0.25f));
    ASSERT_TRUE(e.loadProperties(bag));
    EXPECT_EQ(e.blastDamage(), 120u);
    EXPECT_EQ(e.blastRadius(), 25.0f);
    EXPECT_EQ(e.blastDelay(), 0.25f);
    EXPECT_FALSE(e.blastDone());

    moe::PropertyBag out;
    ASSERT_TRUE(e.saveProperties(out));
    EXPECT_EQ(out.get("EffectBlastDamage", Variant()).type(), moe::VariantType::UInt32);
    EXPECT_EQ(out.get("EffectBlastDamage", Variant()).asUInt32(), 120u);
    EXPECT_EQ(out.get("EffectBlastRadius", Variant()).asFloat(), 25.0f);
    EXPECT_EQ(out.get("EffectBlastDamageDone", Variant()).type(), moe::VariantType::Int32);

    MAEffect copy;
    copy.copyFrom(e, false); // MA 0x00130970
    EXPECT_EQ(copy.blastDamage(), 120u);
    EXPECT_EQ(copy.blastRadius(), 25.0f);
    EXPECT_EQ(copy.blastDelay(), 0.25f);
}

// MA 0x00130820 MAEffect::Activate: the blast counts as done unless it has a
// damage and a radius above 0.
TEST_F(G21Effects, EffectActivateBlastDone) {
    auto* none = makeAs<MAEffect>(library, "MAEffect");
    ASSERT_TRUE(none->activate());
    EXPECT_TRUE(none->blastDone());

    auto* blast = makeAs<MAEffect>(library, "MAEffect");
    moe::PropertyBag bag;
    bag.set("EffectBlastDamage", Variant::makeUInt32(10));
    bag.set("EffectBlastRadius", Variant::makeFloat(5.0f));
    ASSERT_TRUE(blast->loadProperties(bag));
    ASSERT_TRUE(blast->activate());
    EXPECT_FALSE(blast->blastDone());

    auto* noRadius = makeAs<MAEffect>(library, "MAEffect");
    moe::PropertyBag zero; // (a Moe bag keeps the first value of a key)
    zero.set("EffectBlastDamage", Variant::makeUInt32(10));
    zero.set("EffectBlastRadius", Variant::makeFloat(0.0f));
    ASSERT_TRUE(noRadius->loadProperties(zero));
    ASSERT_TRUE(noRadius->activate());
    EXPECT_TRUE(noRadius->blastDone());
}

// MA 0x001312f0 MAEffect::Update: the delay counts down by the frame step
// (rounded to a float each time); at or below 0 the blast fires once.
TEST_F(G21Effects, EffectBlastDelayCountsDown) {
    auto* e = makeAs<MAEffect>(library, "MAEffect");
    moe::PropertyBag bag;
    bag.set("EffectBlastDamage", Variant::makeUInt32(10));
    bag.set("EffectBlastRadius", Variant::makeFloat(5.0f));
    bag.set("EffectBlastDelay", Variant::makeFloat(0.1f));
    ASSERT_TRUE(e->loadProperties(bag));
    ASSERT_TRUE(e->activate());
    Timer& timer = engine::gameTimer();
    timer.step(0.0333, 0.0333);
    e->update(33);
    EXPECT_EQ(e->blastDelay(), static_cast<float>(static_cast<X87>(0.1f) - 0.0333));
    EXPECT_FALSE(e->blastDone());
    timer.step(0.0333, 0.0666);
    e->update(33);
    timer.step(0.0333, 0.0999);
    e->update(33);
    EXPECT_FALSE(e->blastDone()) << "0.1 - 3 * 0.0333 is still above 0";
    timer.step(0.0333, 0.1332);
    e->update(33);
    EXPECT_TRUE(e->blastDelay() <= 0.0f);
    EXPECT_FALSE(e->blastDone()) << "the delay reaches 0 in this frame; the blast fires in the next";
    timer.step(0.0333, 0.1665);
    e->update(33);
    EXPECT_TRUE(e->blastDone());
}

// MA 0x00130b40 MAEffect::SetKillTimer and MA 0x00130860
// SetDirectDamageTimer: the pending flag is either's; the kill time the
// game time plus the seconds (as a float), the direct time as given.
TEST_F(G21Effects, EffectTimers) {
    MAEffect e;
    engine::gameTimer().reset(100.0);
    e.setKillTimer(true, 2.5f);
    EXPECT_TRUE(e.killTimerOn());
    EXPECT_TRUE(e.killPending());
    EXPECT_EQ(e.killTime(), 102.5f);
    e.setKillTimer(false, 1.0f);
    EXPECT_FALSE(e.killPending());

    e.setDirectDamageTimer(true, 7.0f, 40);
    EXPECT_TRUE(e.directDamageOn());
    EXPECT_TRUE(e.killPending());
    EXPECT_EQ(e.killTime(), 7.0f);
    EXPECT_EQ(e.directDamage(), 40u);
    EXPECT_NE(e.corporalFlags() & 0x8000000u, 0u);
    e.setDirectDamageTimer(false, 1.0f, 0);
    EXPECT_FALSE(e.killPending());
}

// MA 0x001312f0: past the kill time the effect hands its direct damage to
// the attached entity (MA 0x00130f40, at once, not posted) and deletes
// itself.
TEST_F(G21Effects, EffectKillTimeDirectHit) {
    auto* owner = makeAs<MACorporal>(library, "MACorporal");
    owner->setMaxHitPoints(100);
    owner->setHitPoints(100);
    auto* e = makeAs<MAEffect>(library, "MAEffect");
    ASSERT_TRUE(e->activate());
    // The attachment needs the owner's node (MA 0x00130d30); without one it
    // is dropped.
    e->attachTo(owner, false);
    EXPECT_EQ(e->attachedUid(), 0u);

    engine::gameTimer().reset(10.0);
    e->setDirectDamageTimer(true, 5.0f, 30);
    e->update(33);
    EXPECT_TRUE(e->hasFlag(engine::moe_flag::PendingDelete));
    EXPECT_EQ(owner->hitPoints(), 100) << "not attached: nothing is hit";
    EXPECT_TRUE(engine::MoeMsgQueue::get().empty());
}

// MA 0x00130b80: the attachment cleared on removal.
TEST_F(G21Effects, EffectOnRemove) {
    MAEffect e;
    e.onRemove();
    EXPECT_EQ(e.attachedUid(), 0u);
}

// MA 0x00123ae0 MAEffectCluster::MAEffectCluster and its keys (MA
// 0x00124270, 0x00123f30): the initial delay 3; "InitalDelay" as spelt.
TEST_F(G21Effects, ClusterConstructorAndProperties) {
    MAEffectCluster c;
    EXPECT_EQ(c.initialDelay(), 3.0f);
    EXPECT_EQ(c.numberOfEffects(), 0u);
    EXPECT_STREQ(c.typeName(), "3D Effect Cluster");
    moe::PropertyBag bag;
    bag.set("EffectUID", Variant::makeUInt32(0x1234));
    bag.set("LinearSpacing", Variant::makeFloat(4.0f));
    bag.set("NumberOfEffects", Variant::makeUInt32(3));
    bag.set("SpacingTime", Variant::makeFloat(0.5f));
    bag.set("InitalDelay", Variant::makeFloat(1.0f));
    ASSERT_TRUE(c.loadProperties(bag));
    EXPECT_EQ(c.effectUid(), 0x1234u);
    EXPECT_EQ(c.linearSpacing(), 4.0f);
    EXPECT_EQ(c.numberOfEffects(), 3u);
    EXPECT_EQ(c.spacingTime(), 0.5f);
    EXPECT_EQ(c.initialDelay(), 1.0f);
    moe::PropertyBag out;
    ASSERT_TRUE(c.saveProperties(out));
    EXPECT_EQ(out.get("InitalDelay", Variant()).asFloat(), 1.0f);
    EXPECT_EQ(out.get("NumberOfEffects", Variant()).type(), moe::VariantType::UInt32);
}

// MA 0x00123cf0 MAEffectCluster::Update: the first time past the next time
// only starts the initial delay; then one effect per SpacingTime, each
// drawing one GameRandom heading; with none left the cluster deletes itself.
TEST_F(G21Effects, ClusterSpawnsOnItsSchedule) {
    GameRandom::setSeedOverride(4357u);
    auto* c = makeAs<MAEffectCluster>(library, "MAEffectCluster");
    moe::PropertyBag bag;
    bag.set("NumberOfEffects", Variant::makeUInt32(2));
    bag.set("SpacingTime", Variant::makeFloat(0.5f));
    bag.set("InitalDelay", Variant::makeFloat(1.0f));
    ASSERT_TRUE(c->loadProperties(bag));
    ASSERT_TRUE(c->activate());
    EXPECT_EQ(c->remaining(), 2u);
    EXPECT_EQ(c->nextTime(), 0.0f);

    Timer& timer = engine::gameTimer();
    timer.reset(0.0);
    c->update(0);
    EXPECT_EQ(c->nextTime(), 0.0f) << "the game time 0 is not past 0";
    timer.reset(10.0);
    c->update(33);
    EXPECT_EQ(c->nextTime(), 11.0f) << "the initial delay";
    EXPECT_EQ(c->remaining(), 2u);
    timer.reset(10.5);
    c->update(33);
    EXPECT_EQ(c->remaining(), 2u);
    timer.reset(11.25);
    c->update(33);
    EXPECT_EQ(c->remaining(), 1u);
    EXPECT_EQ(c->nextTime(), 11.75f);
    timer.reset(12.0);
    c->update(33);
    EXPECT_EQ(c->remaining(), 0u);
    EXPECT_FALSE(c->hasFlag(engine::moe_flag::PendingDelete));
    c->update(33);
    EXPECT_TRUE(c->hasFlag(engine::moe_flag::PendingDelete));
    GameRandom::setSeedOverride(std::nullopt);
}

namespace {

// A cluster that records its spawns (slot 29, MACorporal::SpawnEffect)
// instead of instantiating templates, made by the test and entered in a
// library's UID map.
class SpyCluster : public MAEffectCluster {
public:
    struct Spawn {
        std::uint32_t templateUid;
        Vec3 at;
        float heading, pitch, roll;
        bool attach;
        std::uint32_t attachArg;
        Vec3 self; // the cluster's own position when it spawned
    };
    explicit SpyCluster(engine::MoeEntityLibrary& library) {
        setLibrary(&library);
        setUid(library.allocateUid());
        library.registerUid(*this);
    }
    void spawnEffect(std::uint32_t templateUid, const Vec3& at, float heading, float pitch, float roll,
                     bool attach, std::uint32_t attachArg) override {
        spawns.push_back({templateUid, at, heading, pitch, roll, attach, attachArg, position()});
    }
    std::vector<Spawn> spawns;
};

} // namespace

// MA 0x00123cf0 MAEffectCluster::Update (the unit's x87 review function):
// the effects lie on a line through the cluster along its right vector,
// (sin, 0, cos) of (heading + 90) degrees (heading 0 here), at
// d = Number * Spacing / 2 - remaining * Spacing: three effects 4 apart fall
// at -6, -2 and +2 along x from the cluster, each rounded to a float where
// the original stores it; the y is the cluster's (its body falls between
// the spawns); each takes a GameRandom heading in [0, 360), no pitch, no
// roll, no attachment.
TEST_F(G21Effects, ClusterSpawnsAlongItsRightVector) {
    GameRandom::setSeedOverride(4357u);
    SpyCluster c(library);
    moe::PropertyBag bag;
    bag.set("CorporalPos", Variant::makeVec3(Vec3{100.0f, 5.0f, -20.0f}));
    bag.set("EffectUID", Variant::makeUInt32(0x1234u));
    bag.set("NumberOfEffects", Variant::makeUInt32(3));
    bag.set("LinearSpacing", Variant::makeFloat(4.0f));
    bag.set("SpacingTime", Variant::makeFloat(0.5f));
    bag.set("InitalDelay", Variant::makeFloat(1.0f));
    ASSERT_TRUE(c.loadProperties(bag));
    ASSERT_TRUE(c.activate());
    if (const engine::MoePhysicsBody* body = c.physicsBody()) {
        ASSERT_EQ(body->state().heading, 0.0f);
    }

    Timer& timer = engine::gameTimer();
    for (const double t : {10.0, 11.25, 12.0, 12.75}) {
        timer.reset(t);
        c.update(33);
    }
    ASSERT_EQ(c.spawns.size(), 3u);
    EXPECT_EQ(c.remaining(), 0u);
    const float ds[3] = {-6.0f, -2.0f, 2.0f};
    for (std::size_t i = 0; i < 3; ++i) {
        const SpyCluster::Spawn& s = c.spawns[i];
        EXPECT_EQ(s.templateUid, 0x1234u);
        EXPECT_EQ(s.self.x, 100.0f) << i;
        EXPECT_EQ(s.at.x, 100.0f + ds[i]) << i;
        EXPECT_EQ(s.at.y, s.self.y) << i;
        EXPECT_EQ(s.at.z, -20.0f) << i << " (cos of the rounded quarter turn is -4.4e-8)";
        EXPECT_GE(s.heading, 0.0f);
        EXPECT_LT(s.heading, 360.0f);
        EXPECT_EQ(s.pitch, 0.0f);
        EXPECT_EQ(s.roll, 0.0f);
        EXPECT_FALSE(s.attach);
        EXPECT_EQ(s.attachArg, 0u);
    }
    EXPECT_EQ(c.attachedUid(), 0u) << "each spawn detaches the cluster";
    GameRandom::setSeedOverride(std::nullopt);
}

// MA 0x00130180 MAEffectShield::MAEffectShield and MA 0x001304a0: radius 1,
// strength 0.5 of 0.5, recharging 0.09 a second up to the maximum.
TEST_F(G21Effects, ShieldRecharges) {
    MAEffectShield s;
    EXPECT_EQ(s.radius(), 1.0f);
    EXPECT_EQ(s.maxStrength(), 0.5f);
    EXPECT_EQ(s.strength(), 0.5f);
    EXPECT_EQ(s.hitCost(), 0.09f);
    EXPECT_EQ(s.rechargeRate(), 0.09f);
    EXPECT_STREQ(s.typeName(), "Shield Effect");

    auto* shield = makeAs<MAEffectShield>(library, "MAEffectShield");
    ASSERT_TRUE(shield->activate());
    EXPECT_TRUE(shield->isCollidable()) << "MA 0x00130210: collidable after activation";
    shield->setStrength(0.1f);
    engine::gameTimer().step(1.0, 1.0);
    shield->update(1000);
    EXPECT_EQ(shield->strength(), static_cast<float>(static_cast<X87>(0.09f) * 1.0 + 0.1f));
    engine::gameTimer().step(10.0, 11.0);
    shield->update(1000);
    EXPECT_EQ(shield->strength(), 0.5f) << "kept at the maximum";
}

// MA 0x001302a0: the shield's radius goes into the source, not from it.
TEST_F(G21Effects, ShieldCopyWritesTheSource) {
    MAEffectShield tpl;
    moe::PropertyBag bag;
    bag.set("Radius", Variant::makeFloat(12.0f));
    ASSERT_TRUE(tpl.loadProperties(bag));
    MAEffectShield instance;
    instance.copyFrom(tpl, false);
    EXPECT_EQ(instance.radius(), 1.0f);
    EXPECT_EQ(tpl.radius(), 1.0f);
}

// MA 0x001302e0: an entity other than the shield modifier lets the walk go
// on.
TEST_F(G21Effects, ShieldNotifyWalksPastOtherEntities) {
    MAEffect other;
    const Vec3 direction{1.0f, 0.0f, 0.0f};
    EXPECT_TRUE(MAEffectShield::notifyShieldModifier(other, &direction));
}

// MA 0x0012fe10 MARubble::Update: the start time is the first update's game
// ms; the damage ends once start + AccumulationTime is below the game time.
TEST_F(G21Effects, RubbleDamageWindow) {
    auto* r = makeAs<MARubble>(library, "MARubble");
    moe::PropertyBag bag;
    bag.set("Damage", Variant::makeUInt32(50));
    bag.set("AccumulationTime", Variant::makeUInt32(1000));
    ASSERT_TRUE(r->loadProperties(bag));
    EXPECT_STREQ(r->typeName(), "Rubble");
    Timer& timer = engine::gameTimer();
    timer.reset(2.0);
    r->update(33);
    EXPECT_EQ(r->startTime(), 2000u);
    EXPECT_EQ(r->damage(), 50u);
    timer.reset(3.0);
    r->update(33);
    EXPECT_EQ(r->damage(), 50u) << "2000 + 1000 is not below 3000";
    timer.reset(3.5);
    r->update(33);
    EXPECT_EQ(r->damage(), 0u);
}

// MA 0x0017aca0 MACorporalDestroyed::MACorporalDestroyed, MA 0x0017aee0
// Activate and MA 0x0017b0f0 Update: 13 s of life; debris with a damage
// timer is collidable until its end; past the expiry an unregistered wreck
// is deleted.
TEST_F(G21Effects, WreckLifeTime) {
    MACorporalDestroyed d;
    EXPECT_TRUE(d.indestructible());
    EXPECT_EQ(d.corporalFlags() & corporal_flag::Flag4, 0u);
    EXPECT_STREQ(d.typeName(), "Generic 3D Object (Destroyed)");

    auto* w = makeAs<MACorporalDestroyed>(library, "MACorporalDestroyed");
    moe::PropertyBag bag;
    bag.set("DamageTimer", Variant::makeFloat(2.0f));
    bag.set("DamageAmount", Variant::makeFloat(30.0f));
    ASSERT_TRUE(w->loadProperties(bag));
    EXPECT_EQ(w->damageAmount(), 30.0f);
    engine::gameTimer().reset(100.0);
    ASSERT_TRUE(w->activate());
    EXPECT_EQ(w->expiry(), 113.0f);
    EXPECT_EQ(w->damageTimer(), 102.0f);
    EXPECT_EQ(w->collisionType(), 2);
    EXPECT_EQ(w->collisionThrottled(), 0);
    EXPECT_TRUE(w->isCollidable());
    EXPECT_FALSE(w->registered());

    engine::gameTimer().reset(113.0);
    w->update(33);
    EXPECT_FALSE(w->hasFlag(engine::moe_flag::PendingDelete)) << "not past the expiry";
    engine::gameTimer().reset(113.5);
    w->update(33);
    EXPECT_TRUE(w->hasFlag(engine::moe_flag::PendingDelete));
}

// MA 0x0017b300 RegisterWreck and MA 0x0017b0f0: a registered wreck fades
// for a second past its expiry before it is deleted.
TEST_F(G21Effects, RegisteredWreckFades) {
    auto* w = makeAs<MACorporalDestroyed>(library, "MACorporalDestroyed");
    engine::gameTimer().reset(50.0);
    ASSERT_TRUE(w->activate());
    w->registerWreck();
    EXPECT_TRUE(w->registered());
    EXPECT_EQ(w->expiry(), 63.0f);
    ASSERT_EQ(MACorporalDestroyed::wrecks().size(), 1u);
    EXPECT_EQ(MACorporalDestroyed::wrecks().front(), w->uid());
    engine::gameTimer().reset(63.5);
    w->update(33);
    EXPECT_TRUE(w->fading());
    EXPECT_EQ(w->expiry(), 64.5f);
    EXPECT_FALSE(w->hasFlag(engine::moe_flag::PendingDelete));
    engine::gameTimer().reset(65.0);
    w->update(33);
    EXPECT_TRUE(w->hasFlag(engine::moe_flag::PendingDelete));
}

// MA 0x0017b1c0 MACorporalDestroyed::EnforceWreckLimit: with more than 30
// queued, the oldest live wrecks start their fade until 30 remain; stale
// UIDs are dropped on the way, even below the limit until a live wreck is at
// the front.
TEST_F(G21Effects, WreckLimiterQueue) {
    World& world = World::get();
    world.setLevelLibrary(&library);
    engine::gameTimer().reset(10.0);
    std::vector<MACorporalDestroyed*> wrecks;
    for (int i = 0; i < 33; ++i) {
        auto* w = makeAs<MACorporalDestroyed>(library, "MACorporalDestroyed");
        w->registerWreck();
        wrecks.push_back(w);
    }
    ASSERT_EQ(MACorporalDestroyed::wrecks().size(), 33u);
    MACorporalDestroyed::enforceWreckLimit();
    EXPECT_EQ(MACorporalDestroyed::wrecks().size(), 30u);
    for (int i = 0; i < 3; ++i) {
        EXPECT_TRUE(wrecks[i]->fading()) << i;
        EXPECT_EQ(wrecks[i]->expiry(), 11.0f);
    }
    EXPECT_FALSE(wrecks[3]->fading());
    EXPECT_EQ(MACorporalDestroyed::wrecks().front(), wrecks[3]->uid());

    // Two stale UIDs, then 31 entries: the stale ones and one live wreck go.
    MACorporalDestroyed::wrecks().push_front(0xdead0001u);
    MACorporalDestroyed::wrecks().push_front(0xdead0002u);
    auto* extra = makeAs<MACorporalDestroyed>(library, "MACorporalDestroyed");
    extra->registerWreck();
    ASSERT_EQ(MACorporalDestroyed::wrecks().size(), 33u);
    MACorporalDestroyed::enforceWreckLimit();
    EXPECT_EQ(MACorporalDestroyed::wrecks().size(), 30u);
    EXPECT_TRUE(wrecks[3]->fading());
    EXPECT_FALSE(wrecks[4]->fading());

    // One over the limit with a stale front: the stale UID is popped, then the
    // live wreck at the front ends the walk at the limit.
    MACorporalDestroyed::wrecks().push_front(0xdead0003u);
    ASSERT_EQ(MACorporalDestroyed::wrecks().size(), 31u);
    MACorporalDestroyed::enforceWreckLimit();
    EXPECT_EQ(MACorporalDestroyed::wrecks().size(), 30u)
        << "the stale front is popped, then wreck 4 stops it";
    EXPECT_FALSE(wrecks[4]->fading());
    world.setLevelLibrary(nullptr);
}

// MA 0x000e6ee0 MACorporal::PreDamage and MA 0x00105c30: the damage an
// effect sender carries is its blast damage for splash, else its direct
// damage, attributed to its player index.
TEST_F(G21Effects, EffectDamageReachesTheCorporal) {
    auto* target = makeAs<MACorporal>(library, "MACorporal");
    target->setMaxHitPoints(100);
    target->setHitPoints(100);
    auto* e = makeAs<MAEffect>(library, "MAEffect");
    e->setDirectDamageTimer(false, 0.0f, 25);
    e->setPlayerIndex(2);
    MADamageMsg msg(target, e);
    msg.splash = false;
    target->preDamage(msg);
    EXPECT_EQ(target->hitPoints(), 75);
}
