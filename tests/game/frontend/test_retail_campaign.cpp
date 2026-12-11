// Unit G33 on the retail data: a new profile runs the retail campaign.ini
// from StartCampaign through its two opening movies to the Mission01
// briefing (MA 0x0008b060 MACampaignManager::Open, MA 0x00097b10
// MACampaignMovie::Update's end, MA 0x00089d60 OnMissionEnd), and the
// mission titles answer for its missions (MA 0x0008abf0, MA 0x00089d00).
#include "FrontEndTestSupport.h"
#include "TestData.h"
#include "game/app/Launch.h"
#include "game/frontend/MACampaignManager.h"
#include "game/frontend/MACampaignMovie.h"
#include "game/frontend/MAMenuMissionBriefing.h"
#include "game/frontend/PlayerProfile.h"
#include "game/frontend/SaveGames.h"
#include "game/player/GameOptions.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;

namespace {

std::unique_ptr<vfs::FileManager> bootFiles() {
    vfs::GameSource source = *ma::test::gameSource();
    std::string error;
    auto files = vfs::mountPackages(source, vfs::bootPackagePaths(), false, &error);
    EXPECT_TRUE(files) << error;
    return files;
}

class RetailCampaign : public game::test::FrontEndTest {
protected:
    void SetUp() override {
        FrontEndTest::SetUp();
        profiles::reset();
        campaign::reset();
        savegames::reset();
        utilitydrive::reset();
        launch::store().clear();
        GameOptions::get().setString00("");
    }
    void TearDown() override {
        World::setFileManager(nullptr);
        savegames::reset();
        utilitydrive::reset();
        launch::store().clear();
        FrontEndTest::TearDown();
    }
};

} // namespace

TEST_F(RetailCampaign, NewProfileReachesTheMission01Briefing) {
    MA_REQUIRE_GAME_DATA();
    auto files = bootFiles();
    ASSERT_TRUE(files);
    World::setFileManager(files.get());
    MACampaignManager::createDefaultProfile();
    MACampaignManager::setProfileName(u"MechWarrior", 0);

    std::vector<std::string> movies;
    std::uint32_t next = 0;
    for (int step = 0; step < 8; ++step) {
        MACampaignManager manager;
        manager.open();
        next = manager.nextCommand();
        manager.close();
        if (next != MACampaignMovie::staticClassId())
            break;
        movies.push_back(MACampaignMovie::movieFile());
        // The movie played to its end (MACampaignMovie::Update's tail).
        profiles::slot(0).setMissionsEnded(profiles::slot(0).missionsEnded() + 1);
        MACampaignManager::onMissionEnd(false);
    }
    EXPECT_EQ(movies, (std::vector<std::string>{"OpeningCinema.mgv", "Dropship_Crash.mgv"}));
    EXPECT_EQ(next, MAMenuMissionBriefing::staticClassId());
    EXPECT_EQ(GameOptions::get().string00(), "\\Missions\\Mission01.wdf");
    const PlayerProfile& p = profiles::slot(0);
    EXPECT_EQ(p.section(), "LEVEL01");
    EXPECT_EQ(p.file(), "Mission01.wdf");
    EXPECT_EQ(p.recordCount(), 2);
    EXPECT_EQ(p.recordFile(1), "Dropship_Crash.mgv");

    // The mission titles name Mission01 (title text 215, mission 1).
    MACampaignManager manager;
    EXPECT_EQ(manager.loadMissionTitles(), 25);
    std::int32_t title = 0;
    std::int32_t number = 0;
    EXPECT_TRUE(manager.lookupMissionTitle("Mission01.wdf", &title, &number));
    EXPECT_EQ(title, 215);
    EXPECT_EQ(number, 1);
    EXPECT_FALSE(manager.lookupMissionTitle("Nowhere.wdf", &title, &number));
}
