// Unit G21: the pickups without game data: the power-up's properties, its
// armour, its usefulness and collection, its expiry and fade, the active
// power-ups' limiter queue, the HUD icon table, the power-up drop and the
// crate generator (docs/parity/G21-effects-pickups.md). Each test names the
// original function whose rule it checks. The calls into units not ported
// yet answer their neutral values (game/fx/G21Pending.h): no mech armour, no
// terrain entity, a full loadout.
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeMsg.h"
#include "engine/render/mgTexture.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/entity/MACorporal.h"
#include "game/entity/MAEntity.h"
#include "game/pickups/MACrateGenerator.h"
#include "game/pickups/MAPowerUp.h"
#include "game/pickups/MAPowerupDrop.h"
#include "game/player/GameOptions.h"
#include "game/world/Game.h"
#include "game/world/MAGameState.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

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

// A texture that counts its references (the HUD icon table's).
class CountedTexture final : public engine::mgTexture {
public:
    bool lockRect(void**, std::int32_t*, std::uint32_t) override { return false; }
    bool unlockRect(std::uint32_t) override { return false; }
    bool getSize(std::int32_t* w, std::int32_t* h) override {
        *w = *h = 1;
        return true;
    }
    bool isLinear() const override { return true; }
    std::int32_t format() const override { return 0; }
    const char* name() const override { return "icon"; }
    std::int32_t dataSize() const override { return 0; }
    int refCount() const override { return refs; }
    void addRef() override { ++refs; }
    int release() override { return --refs; }
    int refs = 1;
};

// A network game's hook that records the spawns it is asked to send.
class FakeNet final : public NetGameHook {
public:
    struct Spawn {
        std::int32_t count, index;
        Vec3 position;
        std::uint32_t templateUid, number;
    };
    bool host = true;
    std::vector<Spawn> spawns;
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
    std::uint32_t sendSpawnEffect(std::int32_t count, std::int32_t index, const Vec3& position,
                                  std::uint32_t templateUid, std::uint32_t number) override {
        spawns.push_back({count, index, position, templateUid, number});
        return 1;
    }
    std::uint32_t slot9(engine::MoeEntity*, engine::MoeEntity*) override { return 0; }
    std::uint32_t sendKill(MoeEntity*, std::uint16_t, MoeEntity*, std::uint16_t) override { return 0; }
    std::uint32_t announceIt(MoeEntity*, std::uint8_t) override { return 0; }
    std::uint32_t sendDefense(MoeEntity*, std::uint8_t) override { return 0; }
    std::uint32_t sendTriggerFired(MoeEntity*) override { return 0; }
    std::int32_t slot15() override { return 0; }
    std::int32_t timeLimitSeconds() override { return 0; }
    void slot18(MoeEntity*, bool) override {}
};

class G21Pickups : public ::testing::Test {
protected:
    void SetUp() override {
        registerUnits();
        World::destroy();
        game_state::reset();
        engine::gameTimer().reset(0.0);
        engine::MoeMsgQueue::get().clear();
        GameOptions::get().setMultiplayer(false);
        MAPowerUp::constructActive();
        MAPowerUp::constructHudIcons();
    }
    void TearDown() override {
        MAPowerUp::constructActive();
        MAPowerUp::constructHudIcons();
        GameOptions::get().setMultiplayer(false);
        engine::MoeMsgQueue::get().clear();
        World::destroy();
        game_state::reset();
        engine::gameTimer().reset(0.0);
    }

    engine::MoeEntityLibrary library;
};

} // namespace

// MA 0x000cfa50 MAPowerUp::MAPowerUp: nothing granted, HUD icon -1,
// collidable, no shadows.
TEST_F(G21Pickups, PowerUpConstructor) {
    MAPowerUp p;
    EXPECT_EQ(p.armor(), 0);
    for (int i = 0; i < MAPowerUp::kWeaponClasses; ++i)
        EXPECT_EQ(p.weaponUpgrade(i), 0);
    EXPECT_FALSE(p.refillAmmo());
    EXPECT_FALSE(p.cloaking());
    EXPECT_EQ(p.hudIconIndex(), -1);
    EXPECT_TRUE(p.hudIcon().empty());
    EXPECT_TRUE(p.sound().empty());
    EXPECT_TRUE(p.isCollidable());
    EXPECT_EQ(p.corporalFlags() & (corporal_flag::CastShadows | 0x4000u), 0u);
    EXPECT_STREQ(p.typeName(), "Powerup Crate");
    EXPECT_EQ(p.classInfo()->name, "MAPowerUp");
}

// MA 0x000d0890 MAPowerUp::LoadProperties: the first three upgrades load from
// PowerupPrimary/Secondary/Tactical, then again from the weapon classes (the
// classes win); MA 0x000d0230 saves only the classes.
TEST_F(G21Pickups, PowerUpProperties) {
    MAPowerUp p;
    moe::PropertyBag bag;
    bag.set("PowerupArmor", Variant::makeInt32(-1));
    bag.set("RefillAllAmmo", Variant::makeInt32(1));
    bag.set("PowerupPrimary", Variant::makeInt32(2));
    bag.set("PowerupSecondary", Variant::makeInt32(1));
    bag.set("PowerupWeaponFireClass1", Variant::makeInt32(0));
    bag.set("PowerupWeaponFireClass4", Variant::makeInt32(1));
    bag.set("PowerupSound", Variant::makeString("Powerup-Armor"));
    bag.set("HUDIconImage", Variant::makeString("\\Sprites\\icon.tif"));
    bag.set("EnableCloaking", Variant::makeInt32(1));
    bag.set("CloakingDuration", Variant::makeFloat(20.0f));
    ASSERT_TRUE(p.loadProperties(bag));
    EXPECT_EQ(p.armor(), -1);
    EXPECT_TRUE(p.refillAmmo());
    EXPECT_EQ(p.weaponUpgrade(0), 2);
    EXPECT_EQ(p.weaponUpgrade(1), 0) << "the class key wins";
    EXPECT_EQ(p.weaponUpgrade(2), 0);
    EXPECT_EQ(p.weaponUpgrade(4), 1);
    EXPECT_EQ(p.sound(), "Powerup-Armor");
    EXPECT_EQ(p.hudIcon(), "\\Sprites\\icon.tif");
    EXPECT_TRUE(p.cloaking());
    EXPECT_EQ(p.cloakingDuration(), 20.0f);

    moe::PropertyBag out;
    ASSERT_TRUE(p.saveProperties(out));
    EXPECT_EQ(out.find(moe::PropertyBag::hashKey("PowerupPrimary")), nullptr);
    EXPECT_EQ(out.get("PowerupWeaponFireClass0", Variant()).asInt32(), 2);
    EXPECT_EQ(out.get("PowerupWeaponFireClass4", Variant()).asInt32(), 1);
    EXPECT_EQ(out.get("RefillAllAmmo", Variant()).type(), moe::VariantType::Int32);
    EXPECT_EQ(out.get("CloakingDuration", Variant()).asFloat(), 20.0f);

    // MA 0x000d0160: everything but the cloak's two fields.
    MAPowerUp copy;
    copy.copyFrom(p, false);
    EXPECT_EQ(copy.armor(), -1);
    EXPECT_TRUE(copy.refillAmmo());
    EXPECT_EQ(copy.weaponUpgrade(4), 1);
    EXPECT_EQ(copy.sound(), "Powerup-Armor");
    EXPECT_EQ(copy.hudIcon(), "\\Sprites\\icon.tif");
    EXPECT_FALSE(copy.cloaking());
    EXPECT_EQ(copy.cloakingDuration(), 0.0f);
}

// MA 0x000cf1e0 MAPowerUp::ApplyArmor on an entity that is no mech: the hit
// points get the armour (a negative armour fills them), kept at the maximum,
// and the percentage follows. Without a player above, the scale is 1.
TEST_F(G21Pickups, ApplyArmorToAnEntity) {
    auto* target = makeAs<MACorporal>(library, "MACorporal");
    target->setMaxHitPoints(200);
    target->setHitPoints(50);
    auto* p = makeAs<MAPowerUp>(library, "MAPowerUp");
    moe::PropertyBag bag;
    bag.set("PowerupArmor", Variant::makeInt32(100));
    ASSERT_TRUE(p->loadProperties(bag));
    p->applyArmor(target);
    EXPECT_EQ(target->hitPoints(), 150);
    EXPECT_EQ(target->hitPercent(), 75);
    p->applyArmor(target);
    EXPECT_EQ(target->hitPoints(), 200) << "kept at the maximum";

    target->setHitPoints(10);
    moe::PropertyBag fill; // (a Moe bag keeps the first value of a key)
    fill.set("PowerupArmor", Variant::makeInt32(-1));
    ASSERT_TRUE(p->loadProperties(fill));
    p->applyArmor(target);
    EXPECT_EQ(target->hitPoints(), 200) << "a negative armour fills them";
}

// MA 0x000cedf0: armour is useful to an entity below 100%; nothing else is
// without a loadout.
TEST_F(G21Pickups, IsUseful) {
    auto* target = makeAs<MACorporal>(library, "MACorporal");
    target->setMaxHitPoints(100);
    target->setHitPoints(100);
    target->updateHitPercent();
    auto* p = makeAs<MAPowerUp>(library, "MAPowerUp");
    EXPECT_FALSE(p->isUseful(target));
    moe::PropertyBag bag;
    bag.set("PowerupArmor", Variant::makeInt32(10));
    ASSERT_TRUE(p->loadProperties(bag));
    EXPECT_FALSE(p->isUseful(target)) << "full health";
    target->setHitPoints(90);
    target->updateHitPercent();
    EXPECT_TRUE(p->isUseful(target));
}

// MA 0x000cf3b0: collected once; the armour applied, the destruction effect
// (none here) spawned.
TEST_F(G21Pickups, CollectOnce) {
    auto* target = makeAs<MACorporal>(library, "MACorporal");
    target->setMaxHitPoints(100);
    target->setHitPoints(40);
    auto* p = makeAs<MAPowerUp>(library, "MAPowerUp");
    moe::PropertyBag bag;
    bag.set("PowerupArmor", Variant::makeInt32(10));
    ASSERT_TRUE(p->loadProperties(bag));
    p->collect(target);
    EXPECT_TRUE(p->collected());
    EXPECT_EQ(target->hitPoints(), 50);
    p->collect(target);
    EXPECT_EQ(target->hitPoints(), 50) << "only once";
}

// MA 0x000cef60 and MA 0x000cf4e0: a timed power-up counts down 60 s, then
// fades over a second and is deleted.
TEST_F(G21Pickups, ExpiryAndFade) {
    auto* p = makeAs<MAPowerUp>(library, "MAPowerUp");
    p->startExpiry();
    EXPECT_TRUE(p->timed());
    EXPECT_EQ(p->timer(), MAPowerUp::kNetworkLifeTime);
    Timer& timer = engine::gameTimer();
    timer.step(30.0, 30.0);
    p->update(33);
    EXPECT_EQ(p->timer(), 30.0f);
    EXPECT_FALSE(p->expiring());
    timer.step(30.0, 60.0);
    p->update(33);
    EXPECT_TRUE(p->expiring());
    EXPECT_EQ(p->timer(), MAPowerUp::kFadeTime);
    timer.step(0.5, 60.5);
    p->update(33);
    EXPECT_EQ(p->timer(), 0.5f);
    EXPECT_FALSE(p->hasFlag(engine::moe_flag::PendingDelete));
    timer.step(0.5, 61.0);
    p->update(33);
    EXPECT_TRUE(p->hasFlag(engine::moe_flag::PendingDelete));
}

// MA 0x000cf780 MAPowerUp::EnforceActiveLimit: with more than 50 queued, the
// oldest live power-ups start their fade until 50 remain; stale UIDs are
// dropped on the way.
TEST_F(G21Pickups, ActiveLimiterQueue) {
    World::get().setLevelLibrary(&library);
    std::vector<MAPowerUp*> powerUps;
    for (int i = 0; i < 53; ++i) {
        auto* p = makeAs<MAPowerUp>(library, "MAPowerUp");
        p->pushActive();
        powerUps.push_back(p);
    }
    MAPowerUp::enforceActiveLimit();
    EXPECT_EQ(MAPowerUp::active().size(), 50u);
    for (int i = 0; i < 3; ++i) {
        EXPECT_TRUE(powerUps[i]->expiring()) << i;
        EXPECT_EQ(powerUps[i]->timer(), MAPowerUp::kFadeTime);
    }
    EXPECT_FALSE(powerUps[3]->expiring());

    MAPowerUp::active().push_front(0xdead0001u);
    MAPowerUp::enforceActiveLimit();
    EXPECT_EQ(MAPowerUp::active().size(), 50u) << "the stale front is dropped; the live one stops the walk";
    EXPECT_FALSE(powerUps[3]->expiring());

    // A queue of only stale UIDs over the limit is emptied.
    MAPowerUp::constructActive();
    for (std::uint32_t i = 0; i < 51; ++i)
        MAPowerUp::active().push_back(0xdead1000u + i);
    MAPowerUp::enforceActiveLimit();
    EXPECT_TRUE(MAPowerUp::active().empty());
    World::get().setLevelLibrary(nullptr);
}

// MA 0x000cfd10, 0x000cf360, 0x000cf000 and 0x000cf630: the HUD icon table
// keeps one reference per texture; the index is the texture's place;
// lookups outside the table give nothing.
TEST_F(G21Pickups, HudIconTable) {
    CountedTexture a;
    CountedTexture b;
    MAPowerUp p1;
    MAPowerUp p2;
    MAPowerUp p3;
    EXPECT_FALSE(p1.registerHudIcon(nullptr));
    EXPECT_TRUE(p1.registerHudIcon(&a));
    EXPECT_EQ(p1.hudIconIndex(), 0);
    EXPECT_EQ(a.refs, 2);
    EXPECT_TRUE(p2.registerHudIcon(&b));
    EXPECT_EQ(p2.hudIconIndex(), 1);
    EXPECT_TRUE(p3.registerHudIcon(&a));
    EXPECT_EQ(p3.hudIconIndex(), 0);
    EXPECT_EQ(a.refs, 2) << "entered once";

    EXPECT_EQ(MAPowerUp::hudIconTexture(1), &b);
    EXPECT_EQ(b.refs, 3);
    EXPECT_EQ(MAPowerUp::hudIconTexture(2), nullptr);
    EXPECT_EQ(MAPowerUp::hudIconTexture(-1), nullptr);

    MAPowerUp::releaseHudIcons();
    EXPECT_TRUE(MAPowerUp::hudIcons().empty());
    EXPECT_EQ(a.refs, 1);
    EXPECT_EQ(b.refs, 2);
}

// MA 0x00188db0 (the inline constructor), MA 0x00189020 / 0x00188ea0 and
// slot 3 MA 0x00188890: one power-up, children not updated; the parent an
// MACorporal or an MACrateGenerator.
TEST_F(G21Pickups, PowerupDrop) {
    MAPowerupDrop d;
    EXPECT_EQ(d.powerupTemplate(), 0u);
    EXPECT_EQ(d.numPowerups(), 1u);
    EXPECT_FALSE(d.updatesChildren());
    EXPECT_TRUE(d.hasFlag(engine::moe_flag::Group));
    EXPECT_STREQ(d.typeName(), "Powerup Drop");
    moe::PropertyBag bag;
    bag.set("PowerupDrop", Variant::makeUInt32(0x4321));
    bag.set("NumPowerups", Variant::makeUInt32(3));
    ASSERT_TRUE(d.loadProperties(bag));
    EXPECT_EQ(d.powerupTemplate(), 0x4321u);
    EXPECT_EQ(d.numPowerups(), 3u);
    moe::PropertyBag out;
    ASSERT_TRUE(d.saveProperties(out));
    EXPECT_EQ(out.get("NumPowerups", Variant()).type(), moe::VariantType::UInt32);

    MACorporal corporal;
    MACrateGenerator generator;
    MAEntity entity;
    EXPECT_TRUE(d.isValidParent(&corporal));
    EXPECT_TRUE(d.isValidParent(&generator));
    EXPECT_FALSE(d.isValidParent(&entity));
    EXPECT_FALSE(d.isValidParent(nullptr));

    // MA 0x001889b0: the template, not the count.
    MAPowerupDrop copy;
    copy.copyFrom(d, false);
    EXPECT_EQ(copy.powerupTemplate(), 0x4321u);
    EXPECT_EQ(copy.numPowerups(), 1u);
}

// MA 0x00188ae0 MAPowerupDrop::SpawnPowerups in a network game: the host
// sends the drop to its peers; the index counts on everywhere.
TEST_F(G21Pickups, NetworkDropIsSent) {
    FakeNet net;
    World::get().setNetGame(&net);
    GameOptions::get().setMultiplayer(true);
    auto* d = makeAs<MAPowerupDrop>(library, "MAPowerupDrop");
    moe::PropertyBag bag;
    bag.set("PowerupDrop", Variant::makeUInt32(0x77));
    bag.set("NumPowerups", Variant::makeUInt32(2));
    ASSERT_TRUE(d->loadProperties(bag));
    std::int32_t spawned = 4;
    d->spawnPowerups(6, &spawned, Vec3{1.0f, 2.0f, 3.0f}, false, 0, false);
    EXPECT_EQ(spawned, 5);
    ASSERT_EQ(net.spawns.size(), 1u);
    EXPECT_EQ(net.spawns[0].count, 6);
    EXPECT_EQ(net.spawns[0].index, 4);
    EXPECT_EQ(net.spawns[0].position, (Vec3{1.0f, 2.0f, 3.0f}));
    EXPECT_EQ(net.spawns[0].templateUid, 0x77u);
    EXPECT_EQ(net.spawns[0].number, 2u);

    net.host = false;
    d->spawnPowerups(6, &spawned, Vec3{}, false, 0, false);
    EXPECT_EQ(spawned, 6);
    EXPECT_EQ(net.spawns.size(), 1u) << "a client sends nothing";
    World::get().setNetGame(nullptr);
}

// MA 0x00179d90 MACrateGenerator::MACrateGenerator, its keys (MA 0x0017a260,
// 0x0017a180) and MA 0x00179eb0: 120 s; the drops are used in turn.
TEST_F(G21Pickups, CrateGenerator) {
    MACrateGenerator g;
    EXPECT_EQ(g.respawnTime(), 120.0f);
    EXPECT_EQ(g.byte80(), 0);
    EXPECT_EQ(g.flags() & 0x588u, 0x508u);
    EXPECT_STREQ(g.typeName(), "Powerup respawner (Multiplayer only)");
    moe::PropertyBag bag;
    bag.set("RespawnTime", Variant::makeFloat(30.0f));
    ASSERT_TRUE(g.loadProperties(bag));
    EXPECT_EQ(g.respawnTime(), 30.0f);

    auto* gen = makeAs<MACrateGenerator>(library, "MACrateGenerator");
    EXPECT_EQ(gen->nextDrop(), nullptr);
    auto* a = makeAs<MAPowerupDrop>(library, "MAPowerupDrop");
    auto* b = makeAs<MAPowerupDrop>(library, "MAPowerupDrop");
    a->attachTo(gen, true);
    b->attachTo(gen, true);
    EXPECT_EQ(gen->nextDrop(), a);
    EXPECT_EQ(gen->nextDrop(), b);
    EXPECT_EQ(gen->nextDrop(), a) << "after the last, the first again";
    EXPECT_FALSE(gen->powerupNearby()) << "no terrain entity";

    // MA 0x00179e00: the wait starts at activation.
    engine::gameTimer().reset(42.0);
    ASSERT_TRUE(gen->activate());
    EXPECT_EQ(gen->lastRespawn(), 42.0f);
}
