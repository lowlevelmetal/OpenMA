// Unit G03: MAPlayer, the player list, the voice warnings, the statistics,
// GameOptions and MechAssaultSettings without game data. Each test names the
// original function whose rule it checks.
#include "PlayerTestSupport.h"
#include "core/X87.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntity.h"
#include "game/entity/MACorporal.h"
#include "game/player/GameOptions.h"
#include "game/player/MAInput.h"
#include "game/player/MAPlayer.h"
#include "game/player/MechAssaultSettings.h"
#include "game/player/PlayerStats.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

#include <cstring>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::MoeEntity;
using moe::Variant;
using Fixture = game::test::PlayerFixture;

namespace {

std::vector<std::byte> bytesOf(std::string_view text) {
    std::vector<std::byte> out(text.size());
    std::memcpy(out.data(), text.data(), text.size());
    return out;
}

} // namespace

// MA 0x000d3fe0 MAPlayer::MAPlayer, 0x000d2410, 0x000d2380: the members'
// initial values, the name, MoeEntity's flag 0x8.
TEST_F(Fixture, PlayerDefaults) {
    MAPlayer p;
    EXPECT_EQ(p.index(), 12);
    EXPECT_TRUE(p.isLocal());
    EXPECT_TRUE(p.canBeIt());
    EXPECT_FALSE(p.inputActive());
    EXPECT_FALSE(p.hudCreated());
    EXPECT_EQ(p.cameraUid(), 0u);
    EXPECT_EQ(p.port(), 0);
    EXPECT_EQ(p.lives(), 0);
    EXPECT_EQ(p.stats(), nullptr);
    EXPECT_EQ(p.controller(), nullptr);
    EXPECT_EQ(p.hud(), nullptr);
    EXPECT_FALSE(p.frozen());
    EXPECT_TRUE(p.bettyQueue().empty());
    EXPECT_TRUE(p.hasFlag(engine::moe_flag::Group));
    EXPECT_STREQ(p.typeName(), "Player");
    EXPECT_EQ(p.classInfo()->name, "MAPlayer");
    EXPECT_TRUE(p.isKindOf(classId("MADummyObj")));
}

// MA 0x000d23c0 (IsValidParent) and MA 0x000d43a0 (Validate): a terrain or a
// group parent, at most one corporal child.
TEST_F(Fixture, PlayerValidation) {
    auto* p = static_cast<MAPlayer*>(make("MAPlayer"));
    MoeEntity* group = make("MAGroup");
    EXPECT_FALSE(p->isValidParent(nullptr));
    EXPECT_FALSE(p->isValidParent(make("MAPlayer")));
    std::string error;
    EXPECT_FALSE(p->validate(nullptr, error));
    EXPECT_EQ(error, "Player must have a parent");
    p->attachTo(make("MAPlayer"), true);
    error.clear();
    EXPECT_FALSE(p->validate(nullptr, error));
    EXPECT_EQ(error, "Player parent must be MATerrain or MAGroup class");
    (void)group;
}

// The player list: MA 0x000d3f60 (Add: the index is the list's size, a UID
// once), MA 0x000d36c0 (Remove), MA 0x000d2770 PlayerList::GetPlayer, MA
// 0x000d2740, MA 0x000d2e70 GetLocal, MA 0x000d2ec0 CountLocal, MA 0x000d2700
// MAPlayer::GetLocalIndex.
TEST_F(Fixture, PlayerList) {
    auto* a = static_cast<MAPlayer*>(make("MAPlayer"));
    auto* b = static_cast<MAPlayer*>(make("MAPlayer"));
    auto* c = static_cast<MAPlayer*>(make("MAPlayer"));
    ASSERT_TRUE(a->activate());
    ASSERT_TRUE(b->activate());
    ASSERT_TRUE(c->activate());
    PlayerList::add(a); // a UID already listed is not added again
    ASSERT_EQ(PlayerList::players().size(), 3u);
    EXPECT_EQ(a->index(), 0);
    EXPECT_EQ(c->index(), 2);
    EXPECT_NE(a->stats(), nullptr);
    EXPECT_EQ(PlayerList::getPlayer(1, nullptr), b);
    EXPECT_EQ(PlayerList::getPlayer(3, nullptr), nullptr);
    EXPECT_EQ(PlayerList::getPlayer(12, nullptr), nullptr);
    EXPECT_EQ(PlayerList::getPlayer(-1, nullptr), nullptr);
    EXPECT_EQ(PlayerList::playerUid(2), c->uid());
    EXPECT_EQ(PlayerList::playerUid(5), 0u);

    b->setLocal(false);
    EXPECT_EQ(PlayerList::countLocal(), 2);
    EXPECT_EQ(PlayerList::local(1), c);
    EXPECT_EQ(PlayerList::local(2), nullptr);
    EXPECT_EQ(a->localIndex(), 0);
    EXPECT_EQ(c->localIndex(), 1);
    EXPECT_EQ(b->localIndex(), 0) << "not counted: 0";

    a->onRemove();
    EXPECT_EQ(PlayerList::players().size(), 2u);
    EXPECT_EQ(PlayerList::getPlayer(0, nullptr), b);
    EXPECT_EQ(a->stats(), nullptr);
}

// MA 0x000d2770 with a library: the index-th MAPlayer child of the first
// MATerrain under an MARoot root. MATerrain and MARoot are not ported yet:
// the stand-ins are no such class, and the answer is none.
TEST_F(Fixture, GetPlayerFromALibraryNeedsARoot) {
    EXPECT_EQ(PlayerList::getPlayer(0, m_library.get()), nullptr);
}

// MA 0x000d2880 GetVehicle, 0x000d2840 GetVehicleUID, 0x000d2ca0
// FindFreeCamera, 0x000d28c0 (FindInput), 0x000d2da0 SetFrozen.
TEST_F(Fixture, PlayerChildren) {
    auto* p = static_cast<MAPlayer*>(make("MAPlayer"));
    EXPECT_EQ(p->vehicle(), nullptr);
    auto* camera = static_cast<MAInput*>(make("MAInput", p));
    camera->setCameraOnly(true);
    EXPECT_EQ(p->findInput(), nullptr) << "a camera-only pad is skipped";
    MoeEntity* input = make("MAInput", p);
    EXPECT_EQ(p->findInput(), input);
    auto* v = static_cast<MACorporal*>(make("MACorporal", p));
    EXPECT_EQ(p->vehicle(), v);
    EXPECT_EQ(p->vehicleUid(), v->uid());
    p->setFrozen(true);
    EXPECT_TRUE(p->frozen());
    EXPECT_TRUE(v->indestructible());
    p->setFrozen(false);
    EXPECT_FALSE(p->frozen());
    EXPECT_FALSE(v->indestructible());
}

// MA 0x000d2f90, 0x000d2fe0, 0x000d2560: the powerup timer slot.
TEST_F(Fixture, PowerupTimer) {
    MAPlayer p;
    EXPECT_EQ(p.powerupTimeLeft(0, 10.0f), 0.0);
    engine::gameTimer().reset(5.0);
    p.startPowerupTimer(7);
    EXPECT_EQ(p.powerupTimerId(0), 7);
    engine::gameTimer().reset(8.0);
    EXPECT_EQ(p.powerupTimeLeft(0, 10.0f), 7.0);
    engine::gameTimer().reset(15.0);
    EXPECT_EQ(p.powerupTimeLeft(0, 10.0f), 0.0) << "the end reached stops the timer";
    engine::gameTimer().reset(6.0);
    EXPECT_EQ(p.powerupTimeLeft(0, 10.0f), 0.0) << "stopped";
}

// PlayerStats (vtable 0x002fa3e8: MA 0x00102f70, 0x00103050, 0x00102f50) and
// MA 0x000e5850 MAPlayer::AddStat: the derived counters.
TEST(G03PlayerStats, DerivedCounters) {
    PlayerStats s;
    for (int i = 0; i < PlayerStats::kCount; ++i)
        EXPECT_EQ(s.get(i), 0) << i;
    s.set(1, 2);
    s.set(2, 10);
    s.set(6, 3);
    s.set(3, 1);
    s.set(4, 100);
    EXPECT_EQ(s.get(3), 1 + 10 + 2);
    EXPECT_EQ(s.get(4), 100 + ((10 - 2) - 3));
    s.set(8, 4);
    s.set(9, 5);
    EXPECT_EQ(s.get(10), 9);
    s.set(11, 1);
    s.set(12, 1);
    s.set(13, 1);
    EXPECT_EQ(s.get(13), 3);
    s.set(20, 2);
    s.set(21, 2);
    EXPECT_EQ(s.get(22), 4);
    s.reset();
    EXPECT_EQ(s.get(22), 0);
}

TEST_F(Fixture, AddStat) {
    auto* p = static_cast<MAPlayer*>(make("MAPlayer"));
    ASSERT_TRUE(p->activate());
    p->addStat(0x17, 1);
    p->addStat(0x17, 2);
    EXPECT_EQ(p->stats()->get(0x17), 3);
}

// Betty: MA 0x000d3dc0 (the damage check), MA 0x000d3340
// (GetHealthFraction), MA 0x000d3ce0 (Update), MA 0x000d41e0 (the schedule):
// below 0.35 of its health a vehicle queues a warning once
// 0.35 + 3.15 * (h - 0.05) / 0.3 seconds have passed since the last one; the
// update plays it (ChatterBox is pending) and notes the time.
TEST_F(Fixture, BettyDamageWarning) {
    auto* p = static_cast<MAPlayer*>(make("MAPlayer"));
    auto* v = static_cast<MACorporal*>(make("MACorporal", p));
    v->setMaxHitPoints(100);
    v->setHitPoints(30);
    EXPECT_EQ(p->healthFraction(), static_cast<X87>(static_cast<float>(30.0 / 100.0)));
    EXPECT_EQ(p->heat(), 0) << "only a mech has heat";
    engine::gameTimer().reset(2.0);
    p->scheduleBettyChecks();
    EXPECT_TRUE(p->bettyQueue().empty()) << "2 s < 0.35 + 3.15 * 0.25 / 0.3";
    engine::gameTimer().reset(10.0);
    p->scheduleBettyChecks();
    ASSERT_EQ(p->bettyQueue().size(), 1u);
    EXPECT_EQ(p->bettyQueue().front().kind, 1);
    EXPECT_EQ(p->bettyQueue().front().threshold, 0.35f);
    p->scheduleBettyChecks();
    EXPECT_EQ(p->bettyQueue().size(), 1u) << "one damage request at a time";
    p->bettyUpdate();
    EXPECT_TRUE(p->bettyQueue().empty());
    p->scheduleBettyChecks();
    EXPECT_TRUE(p->bettyQueue().empty()) << "the warning just played";

    v->setIndestructible(true);
    EXPECT_EQ(p->healthFraction(), 1.0);

    // MA 0x000d3ce0: the front request is popped whatever its kind.
    p->pushBettyRequest({7, 0.0f});
    p->bettyUpdate();
    EXPECT_TRUE(p->bettyQueue().empty()) << "a request of another kind is dropped too";
}

// MA 0x0016f570 (the constructor), 0x0016f4d0, 0x0016f7d0 / 0x0016f9e0,
// 0x0016f490: MechAssaultSettings.
TEST(G03Settings, MechAssaultSettings) {
    MechAssaultSettings s;
    EXPECT_EQ(s.mechLives(), 3);
    EXPECT_TRUE(s.respawnSpot());
    EXPECT_FALSE(s.reloadMission());
    EXPECT_EQ(s.flags(), engine::moe_flag::Flag100);
    EXPECT_STREQ(s.typeName(), "Mech Assault Settings");
    moe::PropertyBag bag;
    bag.set("MechLives", Variant::makeInt32(5));
    bag.set("ReloadMsn", Variant::makeInt32(1));
    ASSERT_TRUE(s.loadProperties(bag));
    EXPECT_EQ(s.mechLives(), 5);
    EXPECT_TRUE(s.respawnSpot()) << "a missing key keeps the value";
    EXPECT_TRUE(s.reloadMission());
    moe::PropertyBag out;
    ASSERT_TRUE(s.saveProperties(out));
    EXPECT_EQ(out.get("MechLives", Variant::makeInt32(0)).asInt32(), 5);
    EXPECT_EQ(out.get("RespawnSpot", Variant::makeInt32(0)).asInt32(), 1);
    EXPECT_EQ(out.get("ReloadMsn", Variant::makeInt32(0)).asInt32(), 1);
    MechAssaultSettings copy;
    copy.copyFrom(s, true);
    EXPECT_EQ(copy.mechLives(), 5);
    EXPECT_TRUE(copy.reloadMission()) << "copied whatever keepIdentity says";
}

// MA 0x000e52d0 GameOptions::GameOptions, 0x000e5620 Get, 0x000e57c0 /
// 0x000e57e0, 0x000e5800, 0x000e5290, 0x000e54a0 (the settings entity's
// fallback), 0x000e5100 LoadGameOptIni.
TEST_F(Fixture, GameOptions) {
    GameOptions& o = GameOptions::get();
    EXPECT_EQ(&o, &GameOptions::get());
    EXPECT_FALSE(o.isMultiplayer());
    EXPECT_TRUE(o.byte85());
    EXPECT_TRUE(o.invertY());
    EXPECT_TRUE(o.vibration());
    EXPECT_TRUE(o.footVibration());
    EXPECT_EQ(o.stickConfig(), 0);
    EXPECT_EQ(o.buttonConfig(), 0);
    EXPECT_EQ(o.missionEndRequest(), 0);
    EXPECT_EQ(o.game(), nullptr);
    EXPECT_NE(o.playerLibrary(), nullptr);

    EXPECT_TRUE(o.setPlayerMechUid(3, 77));
    EXPECT_FALSE(o.setPlayerMechUid(4, 77));
    EXPECT_EQ(o.playerMechUid(3), 77u);
    EXPECT_EQ(o.playerMechUid(-1), 0u);
    EXPECT_EQ(o.playerLoadout(0), nullptr);
    o.setAllowedMechs({1, 2});
    o.clearAllowedMechs();
    EXPECT_TRUE(o.allowedMechs().empty());

    const auto* settings = asMechAssaultSettings(o.settingsEntity());
    ASSERT_NE(settings, nullptr) << "the default instance without a global library";
    EXPECT_EQ(settings->mechLives(), 3);
    EXPECT_EQ(o.settingsEntity(), settings) << "found once";

    EXPECT_FALSE(o.loadGameOptIni()) << "no T:\\gameopt.ini";
    const auto ini = bytesOf("[Controller]\r\nStickConfig = 1\r\nButtonConfig=2\r\nInvertYAxis = no\r\n"
                             "Vibration = 0\r\nFootVibration = yes\r\n");
    EXPECT_TRUE(o.loadGameOptIni(ini));
    EXPECT_EQ(o.stickConfig(), 1);
    EXPECT_EQ(o.buttonConfig(), 2);
    EXPECT_FALSE(o.invertY());
    EXPECT_FALSE(o.vibration());
    EXPECT_TRUE(o.footVibration());

    // MA 0x000d2cd0 (ResetLives): every listed player gets MechLives.
    auto* p = static_cast<MAPlayer*>(make("MAPlayer"));
    ASSERT_TRUE(p->activate());
    PlayerList::resetLives();
    EXPECT_EQ(p->lives(), 3);
}
