// Unit G40's CD1Net without game data (docs/parity/G40-d1net.md): the
// constructor's values, the local game's set-up (the mode, the session, the
// ports' 'Mechs), the player iteration's local branch and its order, the
// start point choice, the time limit. Each test names the original function
// whose rule it checks.
#include "../world/WorldTestSupport.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "game/mission/MALevelStart.h"
#include "game/net/CD1Net.h"
#include "game/player/MAPlayer.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::MoeEntity;
using engine::MoeEntityLibrary;

namespace {

class Net : public game::test::WorldTest {
protected:
    void SetUp() override {
        WorldTest::SetUp();
        CD1Net::destroy();
        PlayerList::clear();
        MALevelStart::spawnPoints().clear();
    }
    void TearDown() override {
        CD1Net::destroy();
        PlayerList::clear();
        MALevelStart::spawnPoints().clear();
        WorldTest::TearDown();
    }

    // An active start point in the World's level library.
    MALevelStart* start(std::int32_t team, Vec3 position = {}) {
        MoeEntity* e = m_lib.createEntity(classId("MALevelStart"));
        e->setUid(m_lib.allocateUid());
        m_lib.registerUid(*e);
        auto* s = static_cast<MALevelStart*>(e);
        s->setTeamIndex(team);
        s->setPosition(position);
        EXPECT_TRUE(s->activate());
        return s;
    }

    MoeEntityLibrary m_lib;
};

struct Seen {
    std::vector<NetPlayerRecord> records;
    std::size_t stopAfter = 99;
};

bool record(NetPlayerRecord& r, void* context) {
    auto* seen = static_cast<Seen*>(context);
    seen->records.push_back(r);
    return seen->records.size() < seen->stopAfter;
}

} // namespace

// MA 0x001b0600 CD1Net::Get, MA 0x001b0240 CD1Net::CD1Net, 0x0034e19c
TEST_F(Net, ConstructorValues) {
    CD1Net& net = CD1Net::get();
    EXPECT_EQ(&net, &CD1Net::get());
    EXPECT_EQ(net.mode(), CD1Net::kSystemLink);
    EXPECT_EQ(net.gameType(), 0);
    EXPECT_EQ(net.state(), 0);
    EXPECT_EQ(net.slot(0), 0);
    EXPECT_EQ(net.slot(1), 1);
    EXPECT_EQ(net.listener(), nullptr);
    EXPECT_EQ(net.settings().gameType, 3);
    EXPECT_EQ(net.settings().points, 20);
    EXPECT_EQ(net.settings().players, 8);
    EXPECT_EQ(net.settings().timeLimit, 0);
    EXPECT_EQ(net.settings().field10, 8);
    EXPECT_EQ(CD1Net::playMask(), 1u) << "the image's value";
    CD1Net::setPlayMask(5);
    CD1Net::destroy();
    EXPECT_EQ(CD1Net::playMask(), 1u) << "back with the relaunch";
}

// MA 0x001ab570: the original's direct launch never sets the session up (mode
// 0, no lobby): the iteration finds nobody, so no player is made.
TEST_F(Net, WithoutASessionThereIsNoPlayer) {
    CD1Net& net = CD1Net::get();
    Seen seen;
    EXPECT_TRUE(net.forEachPlayer(&record, &seen, 2));
    EXPECT_TRUE(seen.records.empty());
    EXPECT_TRUE(net.createPlayers());
    EXPECT_TRUE(PlayerList::players().empty());
}

// MA 0x001b1cc0 SetMode, MA 0x001b18b0 SetupSessionFromGameInfo, MA
// 0x001af0a0 / 0x001abb20 a port's 'Mech
TEST_F(Net, LocalGameSetUp) {
    CD1Net& net = CD1Net::get();
    ASSERT_TRUE(net.setMode(CD1Net::kLocal));
    EXPECT_EQ(net.mode(), CD1Net::kLocal);
    EXPECT_FALSE(net.flag32d());
    EXPECT_EQ(net.state(), 0) << "the local game keeps the state";
    for (int port = 0; port < 4; ++port) {
        EXPECT_EQ(net.portName(port), u"undef");
        EXPECT_EQ(net.portMech(port), 0u);
        EXPECT_EQ(net.portTeam(port), 0);
    }

    CD1Net::setTickCountOverride(0x1234);
    NetSessionSettings settings;
    settings.gameType = 10;
    settings.points = 7;
    settings.timeLimit = 3;
    ASSERT_TRUE(net.setUpSession("\\Multiplay\\DES_RiverCity.wdf", nullptr, &settings));
    EXPECT_EQ(net.gameType(), 10);
    EXPECT_EQ(net.mission(), "\\Multiplay\\DES_RiverCity.wdf");
    EXPECT_EQ(net.settings().points, 7);
    EXPECT_EQ(net.settings().timeLimit, 3);
    EXPECT_EQ(CD1Net::localSeed(), 0x1234u) << "GetTickCount";
    EXPECT_EQ(net.randomSeed(), 0x1234u);
    for (int port = 0; port < 4; ++port)
        EXPECT_EQ(net.port690(port), 1);

    ASSERT_TRUE(net.setPortMech(2, 0x6e30, true));
    EXPECT_EQ(net.portMech(2), 0x6e30u);
    EXPECT_EQ(net.portMech(1), 0u);

    // A grinder has no score or time limit; no settings: the defaults.
    settings.gameType = 6;
    ASSERT_TRUE(net.setUpSession("x", nullptr, &settings));
    EXPECT_EQ(settings.points, 0);
    EXPECT_EQ(settings.timeLimit, 0);
    EXPECT_EQ(net.gameType(), 6);
    ASSERT_TRUE(net.setUpSession("y", nullptr, nullptr));
    EXPECT_EQ(net.gameType(), 3);
    EXPECT_EQ(net.settings().points, 20);
}

// MA 0x001ab570, the local branch: each port of the play mask, up from 0
// when the mask's first port is the first slot's, else down from 3; the
// records' fields; a false answer stops the iteration.
TEST_F(Net, LocalPlayersInSlotOrder) {
    CD1Net& net = CD1Net::get();
    net.setMode(CD1Net::kLocal);
    CD1Net::setPlayMask(0b0101);
    net.setPortMech(0, 11, false);
    net.setPortMech(2, 22, false);
    net.setSlot(0, 0);
    net.setSlot(1, 2);
    Seen seen;
    ASSERT_TRUE(net.forEachPlayer(&record, &seen, 2));
    ASSERT_EQ(seen.records.size(), 2u);
    EXPECT_EQ(seen.records[0].port, 0);
    EXPECT_EQ(seen.records[1].port, 2);
    const NetPlayerRecord& r = seen.records[1];
    EXPECT_EQ(std::u16string(r.name), u"undef");
    EXPECT_EQ(r.netId, 2);
    EXPECT_EQ(r.globalId, 0);
    EXPECT_EQ(r.mech, 22u);
    EXPECT_EQ(r.team, 0);
    EXPECT_EQ(r.index, 2);
    EXPECT_EQ(r.field20, 1) << "not the first slot's port";
    EXPECT_EQ(seen.records[0].field20, 0);
    EXPECT_TRUE(r.active);
    EXPECT_TRUE(r.local);
    EXPECT_TRUE(r.voice);
    EXPECT_TRUE(r.field2c);
    EXPECT_FALSE(r.field25);
    EXPECT_FALSE(r.field28);
    EXPECT_EQ(r.peerInfo, 0u);

    // The first slot on port 2: down from 3.
    net.setSlot(0, 2);
    net.setSlot(1, 0);
    seen.records.clear();
    ASSERT_TRUE(net.forEachPlayer(&record, &seen, 0));
    ASSERT_EQ(seen.records.size(), 2u);
    EXPECT_EQ(seen.records[0].port, 2);
    EXPECT_EQ(seen.records[1].port, 0);

    seen.records.clear();
    seen.stopAfter = 1;
    EXPECT_FALSE(net.forEachPlayer(&record, &seen, 2));
    EXPECT_EQ(seen.records.size(), 1u);
}

// MA 0x001b28b0: the start points of no team or of team + 1, the (seed mod
// count)-th; none such: the first start point.
TEST_F(Net, StartPointChoice) {
    World::get().setLevelLibrary(&m_lib);
    EXPECT_EQ(CD1Net::pickStartPoint(0, 0), 0u) << "OpenMA: no start point";
    MALevelStart* any = start(0);
    MALevelStart* teamTwo = start(3); // team index 2 + 1
    MALevelStart* teamOne = start(2);
    MALevelStart* any2 = start(0);
    // Team 2: any, teamTwo, any2.
    EXPECT_EQ(CD1Net::pickStartPoint(0, 2), any->uid());
    EXPECT_EQ(CD1Net::pickStartPoint(1, 2), teamTwo->uid());
    EXPECT_EQ(CD1Net::pickStartPoint(5, 2), any2->uid());
    // Team 1: any, teamOne, any2.
    EXPECT_EQ(CD1Net::pickStartPoint(4, 1), teamOne->uid());
    // Seeds are unsigned (the seed + i of PlaceStartingMechs wraps).
    EXPECT_EQ(CD1Net::pickStartPoint(0xffffffffu, 2), any->uid()); // 4294967295 mod 3 = 0
    // Only team points and another team: the first start point.
    MALevelStart::spawnPoints() = {teamTwo->uid(), teamOne->uid()};
    EXPECT_EQ(CD1Net::pickStartPoint(7, 5), teamTwo->uid());
    World::get().setLevelLibrary(nullptr);
}

// MA 0x001adbe0: a listed player by its network key (+0xb4).
TEST_F(Net, PlayerByNetKey) {
    MAPlayer a;
    MAPlayer b;
    a.setUid(1);
    b.setUid(2);
    a.setNetKey(0x0101);
    b.setNetKey(0x0302);
    PlayerList::add(&a);
    PlayerList::add(&b);
    EXPECT_EQ(CD1Net::findPlayerByNetKey(0x0302), &b);
    EXPECT_EQ(CD1Net::findPlayerByNetKey(0x0101), &a);
    EXPECT_EQ(CD1Net::findPlayerByNetKey(0x0001), nullptr);
    PlayerList::clear();
}

// MA 0x001a9ce0, 0x001aaca0, 0x001a9d30: the local game's time limit.
TEST_F(Net, TimeLimit) {
    CD1Net& net = CD1Net::get();
    EXPECT_FALSE(net.hasTimeLimit());
    net.setMode(CD1Net::kLocal);
    NetSessionSettings settings;
    settings.timeLimit = 5;
    net.setUpSession("m", nullptr, &settings);
    EXPECT_TRUE(net.hasTimeLimit());
    engine::gameTimer().reset(12.25);
    net.startTimeLimit();
    EXPECT_TRUE(net.timeLimitRunning());
    EXPECT_EQ(net.timeLimitSeconds(), 300.0f);
    EXPECT_EQ(net.timeElapsed(), 0.0f);
    EXPECT_EQ(net.timeLimitStart(), 12.25f);
    EXPECT_EQ(net.timeLeft(), 300.0);
    engine::gameTimer() = Timer();
}
