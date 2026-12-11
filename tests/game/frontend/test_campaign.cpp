// Unit G33: the player profiles and their saves, the campaign manager's
// state machine over a campaign.ini, and the small rules of the campaign's
// screens. Each test names the original function whose rule it checks.
#include "FrontEndTestSupport.h"
#include "TestData.h"
#include "core/File.h"
#include "engine/core/GameTimer.h"
#include "game/app/Launch.h"
#include "game/frontend/MACampaignManager.h"
#include "game/frontend/MACampaignMovie.h"
#include "game/frontend/MAMenuConfirm.h"
#include "game/frontend/MAMenuCredits.h"
#include "game/frontend/MAMenuMissionBriefing.h"
#include "game/frontend/MAMenuPause.h"
#include "game/frontend/MAMenuSelect.h"
#include "game/frontend/MAPlayerProfileSelect.h"
#include "game/frontend/MAPlayerSetup.h"
#include "game/frontend/PlayerProfile.h"
#include "game/frontend/SaveGames.h"
#include "game/player/GameOptions.h"
#include "vfs/FileManager.h"
#include "vfs/XdvdfsImage.h"

#include <gtest/gtest.h>

#include <span>

using namespace ma;
using namespace ma::game;

namespace ma::game {
// RegisterG33.cpp: the unit's globals as a new process has them.
void resetG33ProcessState();
} // namespace ma::game

namespace {

// A campaign.ini as the retail one is laid out: an INIT start, two movies,
// two levels (the first with its set-up), the end.
constexpr std::string_view kCampaign = "[StartCampaign]\r\n"
                                       "type = INIT\r\n"
                                       "next = BEGINMOVIE\r\n"
                                       "[BEGINMOVIE]\r\n"
                                       "type = MOVIE\r\n"
                                       "file = OpeningCinema.mgv\r\n"
                                       "next = LEVEL01\r\n"
                                       "[LEVEL01]\r\n"
                                       "type = LEVEL\r\n"
                                       "file = Mission01.wdf\r\n"
                                       "levelsetup = true\r\n"
                                       "next = LEVEL02\r\n"
                                       "[LEVEL02]\r\n"
                                       "type = LEVEL\r\n"
                                       "file = Mission02.wdf\r\n"
                                       "next = EndCampaign\r\n"
                                       "[EndCampaign]\r\n"
                                       "type = END\r\n";

std::unique_ptr<vfs::FileManager> campaignFiles() {
    auto manager = std::make_unique<vfs::FileManager>();
    auto image = vfs::XdvdfsImage::openImage(
        std::make_shared<MemoryFile>(ma::test::makeXdvdfsImage(
            {{"Common.mgf",
              ma::test::makeMgfArchive({{"\\Missions\\campaign.ini", ma::test::bytesOf(kCampaign)}})}})),
        "test");
    EXPECT_TRUE(image);
    manager->mapDrive('D', image);
    EXPECT_TRUE(manager->addPackage("D:\\Common.mgf"));
    return manager;
}

// A clean process: the World, the profiles, the campaign, the saves, the
// utility drive and the launch store as at a boot.
class CampaignTest : public game::test::FrontEndTest {
protected:
    void SetUp() override {
        FrontEndTest::SetUp();
        profiles::reset();
        campaign::reset();
        savegames::reset();
        utilitydrive::reset();
        launch::store().clear();
        GameOptions::get().setMissionEndRequest(0);
        GameOptions::get().setByte86(false);
        GameOptions::get().setString00("");
        // An App made by an earlier test in this process leaves its deleted
        // Game in GameOptions (+0x124; the original's App is never deleted).
        GameOptions::get().setGame(nullptr);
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

// MA 0x00088db0 MACampaignManager::ResetProfile: cleared, "StartCampaign",
// +0x11c, +0x11d, +0x128 bytes and the +0x134 dword 1.
TEST_F(CampaignTest, NewProfileHasTheOriginalDefaults) {
    PlayerProfile p;
    p.setU32(0x500, 0xdeadbeef);
    p.setDefaults();
    EXPECT_EQ(p.section(), "StartCampaign");
    EXPECT_EQ(p.text(0x14, 0x40).size(), 13u);
    EXPECT_TRUE(p.invertY());
    EXPECT_TRUE(p.vibration());
    EXPECT_TRUE(p.footVibration());
    EXPECT_EQ(p.difficulty(), 1u);
    EXPECT_EQ(p.thumbstickLayout(), 0u);
    EXPECT_EQ(p.buttonLayout(), 0u);
    EXPECT_EQ(p.u32(0x500), 0u);
    EXPECT_EQ(p.u8(0x11c), 1);
    EXPECT_EQ(p.u32(0x128), 1u); // the byte, the rest of the dword zero
}

// MA 0x00089150 MACampaignManager::SaveProfile and MA 0x00088f90 LoadProfile:
// MASave.sav is the size 0x1884, a 20-byte signature and the 0x186c bytes.
TEST_F(CampaignTest, MASaveRoundTripIsByteExact) {
    PlayerProfile p;
    for (std::size_t i = 0; i < PlayerProfile::kSize; ++i)
        p.bytes()[i] = static_cast<std::byte>((i * 37 + 11) & 0xff);
    const std::vector<std::byte> file = masave::encode(p);
    ASSERT_EQ(file.size(), 0x1884u);
    EXPECT_EQ(file[0], std::byte{0x84});
    EXPECT_EQ(file[1], std::byte{0x18});
    EXPECT_EQ(file[2], std::byte{0});
    EXPECT_EQ(file[3], std::byte{0});
    EXPECT_TRUE(std::equal(p.bytes().begin(), p.bytes().end(), file.begin() + 0x18));
    const auto back = masave::decode(file);
    ASSERT_TRUE(back);
    EXPECT_TRUE(*back == p);
    EXPECT_EQ(masave::encode(*back), file);

    // A changed byte fails the signature, a wrong size the size check.
    std::vector<std::byte> bad = file;
    bad[0x18 + 0x100] ^= std::byte{1};
    EXPECT_FALSE(masave::decode(bad));
    std::vector<std::byte> longer = file;
    longer.push_back(std::byte{0});
    EXPECT_FALSE(masave::decode(longer));
    EXPECT_FALSE(masave::decode(std::span<const std::byte>(file).first(0x20)));
}

// XCreateSaveGame / XFindFirstSaveGame / XDeleteSaveGame (OpenMA's store).
TEST_F(CampaignTest, SaveGamesAreMadeListedAndDeleted) {
    EXPECT_FALSE(savegames::create(u"Alpha", false));
    EXPECT_TRUE(savegames::create(u"Alpha", true));
    EXPECT_TRUE(savegames::create(u"Bravo", true));
    EXPECT_TRUE(savegames::create(u"Alpha", false));
    EXPECT_EQ(savegames::list(), (std::vector<std::u16string>{u"Alpha", u"Bravo"}));
    EXPECT_TRUE(savegames::writeFile(u"Alpha", "MASave.sav", ma::test::bytesOf("abc")));
    EXPECT_EQ(savegames::readFile(u"Alpha", "masave.sav"), ma::test::bytesOf("abc"));
    EXPECT_TRUE(savegames::remove(u"Alpha"));
    EXPECT_FALSE(savegames::exists(u"Alpha"));
    EXPECT_FALSE(savegames::freeBytes()); // memory saves: the drive does not answer
}

TEST_F(CampaignTest, SaveGamesPersistInTheirFolder) {
    ma::test::TempDir dir("g33saves");
    savegames::setFolder(dir.path());
    ASSERT_TRUE(savegames::create(u"Kerensky", true));
    ASSERT_TRUE(savegames::writeFile(u"Kerensky", "MASave.sav", ma::test::bytesOf("profile")));
    savegames::reset();
    savegames::setFolder(dir.path());
    EXPECT_EQ(savegames::list(), (std::vector<std::u16string>{u"Kerensky"}));
    EXPECT_EQ(savegames::readFile(u"Kerensky", "MASave.sav"), ma::test::bytesOf("profile"));
    EXPECT_TRUE(savegames::freeBytes());
    savegames::reset();
}

// MA 0x00089ac0 MACampaignManager::CreateDefaultProfile, then LoadProfile of
// the "MechWarrior" save into player 2's slot.
TEST_F(CampaignTest, DefaultProfileIsSavedAsMechWarrior) {
    MACampaignManager::createDefaultProfile();
    EXPECT_TRUE(MACampaignManager::saveGameExists(u"MechWarrior"));
    EXPECT_TRUE(MACampaignManager::loadProfile(u"MechWarrior", 1));
    EXPECT_TRUE(profiles::slot(1) == profiles::slot(0));
    EXPECT_FALSE(MACampaignManager::loadProfile(u"MechWarrior", 2));
    EXPECT_FALSE(MACampaignManager::loadProfile(u"Nobody", 0));
    EXPECT_FALSE(MACampaignManager::loadProfile(u"", 0));
}

// MA 0x00088cd0 CacheProfileNames writes 64 wide characters per name; MA
// 0x000895b0 reads 0x40 bytes per name, so player 2's comes from the second
// half of player 1's buffer.
TEST_F(CampaignTest, CachedNamesReadBackAsTheOriginalDoes) {
    MACampaignManager::setProfileName(u"Foxtrot", 0);
    MACampaignManager::setProfileName(u"Golf", 1);
    profiles::name(0).assign(u"");
    profiles::name(1).assign(u"Hotel");
    MACampaignManager::loadCurrentProfile();
    EXPECT_EQ(profiles::name(0).view(), u"Foxtrot");
    EXPECT_EQ(profiles::name(1).view(), u""); // bytes 0x40-0x7f: the zeros after "Foxtrot"
}

// MA 0x000892b0 PersistProfileNames and MA 0x00089330 RestoreProfileNames.
TEST_F(CampaignTest, ProfileNamesCrossTheRelaunch) {
    profiles::name(0).assign(u"India");
    MACampaignManager::persistProfileNames();
    EXPECT_TRUE(launch::store().has("profile_1"));
    EXPECT_FALSE(launch::store().has("profile_2"));
    EXPECT_EQ(launch::store().get("profile_1")->size(), 12u); // (5 + 1) * 2
    profiles::reset();
    MACampaignManager::restoreProfileNames();
    EXPECT_EQ(profiles::name(0).view(), u"India");
}

// MA 0x00089b40 MACampaignManager::EvaluateState over campaign.ini: INIT is
// stepped over, the file follows the section, a missing section is "Error".
TEST_F(CampaignTest, EvaluateStateWalksTheCampaign) {
    auto files = campaignFiles();
    World::setFileManager(files.get());
    campaign::setCurrentSection("StartCampaign");
    EXPECT_EQ(MACampaignManager::evaluateState(false), 4);
    EXPECT_EQ(campaign::currentSection(), "BEGINMOVIE");
    EXPECT_EQ(campaign::currentFile(), "OpeningCinema.mgv");
    EXPECT_EQ(MACampaignManager::evaluateState(true), 2);
    EXPECT_EQ(campaign::currentFile(), "Mission01.wdf");
    EXPECT_EQ(MACampaignManager::evaluateState(true), 3);
    EXPECT_EQ(MACampaignManager::evaluateState(true), 1);
    campaign::setCurrentSection("Nowhere");
    EXPECT_EQ(MACampaignManager::evaluateState(false), -1);
    EXPECT_EQ(campaign::currentSection(), "Error");
    EXPECT_EQ(MACampaignManager::evaluateState(true), -1);
}

// MA 0x0008b060 MACampaignManager::Open, MA 0x00097b10 MACampaignMovie::Update
// and MA 0x00089d60 OnMissionEnd: a new profile plays the opening movie,
// then (its end recorded) the first level with its briefing.
TEST_F(CampaignTest, NewProfileReachesTheFirstBriefing) {
    auto files = campaignFiles();
    World::setFileManager(files.get());
    MACampaignManager::createDefaultProfile();
    MACampaignManager::setProfileName(u"MechWarrior", 0);

    MACampaignManager first;
    first.open();
    EXPECT_TRUE(campaign::active());
    EXPECT_EQ(first.nextCommand(), MACampaignMovie::staticClassId());
    EXPECT_EQ(MACampaignMovie::movieFile(), "OpeningCinema.mgv");
    EXPECT_EQ(MACampaignMovie::moviePath(MACampaignMovie::movieFile()),
              "Movie\\OpeningCinema\\OpeningCinema.mgv");
    EXPECT_EQ(profiles::slot(0).section(), "BEGINMOVIE");
    EXPECT_EQ(first.update(), MACampaignMovie::staticClassId()); // no form: the next command at once
    first.close();

    // The movie's end (MACampaignMovie::Update's tail).
    profiles::slot(0).setMissionsEnded(profiles::slot(0).missionsEnded() + 1);
    MACampaignManager::onMissionEnd(false);
    EXPECT_TRUE(profiles::slot(0).missionEndPending());

    MACampaignManager second;
    second.open();
    EXPECT_EQ(second.nextCommand(), MAMenuMissionBriefing::staticClassId());
    EXPECT_EQ(GameOptions::get().string00(), "\\Missions\\Mission01.wdf");
    const PlayerProfile& p = profiles::slot(0);
    EXPECT_FALSE(p.missionEndPending());
    EXPECT_EQ(p.recordCount(), 1);
    EXPECT_EQ(p.recordSection(0), "BEGINMOVIE");
    EXPECT_EQ(p.recordFile(0), "OpeningCinema.mgv");
    EXPECT_EQ(p.recordMissionsEnded(0), 1u);
    EXPECT_EQ(p.section(), "LEVEL01");
    EXPECT_EQ(p.file(), "Mission01.wdf");
    // The profile was saved as it went.
    const auto saved = savegames::readFile(u"MechWarrior", "MASave.sav");
    ASSERT_TRUE(saved);
    const auto loaded = masave::decode(*saved);
    ASSERT_TRUE(loaded);
    EXPECT_EQ(loaded->section(), "LEVEL01");
    EXPECT_EQ(launch::store().get("menu_start")->size(), 4u);
    second.close();
}

// MA 0x00089d60 MACampaignManager::OnMissionEnd(true): a mission won (end
// reason 2) leaves its end pending; one failed (1) shows the mission select;
// a restart (+0x86) asks for "mretry" instead.
TEST_F(CampaignTest, MissionEndReasonsSetTheNextStep) {
    GameOptions::get().setMissionEndRequest(2);
    MACampaignManager::onMissionEnd(true);
    EXPECT_TRUE(profiles::slot(0).missionEndPending());
    EXPECT_EQ(profiles::slot(0).missionsEnded(), 1u);
    EXPECT_FALSE(campaign::missionSelect());

    profiles::slot(0).setMissionEndPending(false);
    GameOptions::get().setMissionEndRequest(1);
    MACampaignManager::onMissionEnd(true);
    EXPECT_TRUE(campaign::missionSelect());
    EXPECT_EQ((*launch::store().get("mission_sel"))[0], std::byte{1});
    EXPECT_FALSE(launch::store().has("mretry"));

    GameOptions::get().setByte86(true);
    MACampaignManager::onMissionEnd(true);
    EXPECT_FALSE(campaign::missionSelect());
    EXPECT_TRUE(launch::store().has("mretry"));
    EXPECT_EQ(profiles::slot(0).missionsEnded(), 3u);

    MACampaignManager::onMissionEnd(false); // "mretry" removed first
    EXPECT_FALSE(launch::store().has("mretry"));
    EXPECT_TRUE(profiles::slot(0).missionEndPending());
}

// MA 0x00096ed0 MAMenuConfirmRestart::OnActivate.
TEST_F(CampaignTest, ConfirmRestartAsksForTheRetry) {
    MAMenuConfirmRestart screen;
    engine::GoGuiComponent cancel;
    cancel.setTabId(2);
    EXPECT_EQ(screen.onActivate(&cancel), engine::kCommandReject);
    EXPECT_FALSE(GameOptions::get().byte86());
    engine::GoGuiComponent restart;
    restart.setTabId(1);
    EXPECT_EQ(screen.onActivate(&restart), engine::kCommandNone);
    EXPECT_EQ(GameOptions::get().missionEndRequest(), 3);
    EXPECT_TRUE(GameOptions::get().byte86());
    EXPECT_TRUE(launch::store().has("mretry"));
}

// MA 0x000982c0 (MAKeyboardNameEntry's key labels, the table 0x0034b1e4).
TEST_F(CampaignTest, KeyboardKeysHaveFourLabels) {
    MAKeyboardNameEntry keyboard;
    EXPECT_EQ(MAKeyboardNameEntry::keys().size(), 44u);
    EXPECT_EQ(keyboard.keyText(22, false), 0x7c2b);
    EXPECT_EQ(keyboard.keyText(22, true), 0x7d47);
    EXPECT_EQ(keyboard.keyText(4, true), 0x7c1f);
    EXPECT_EQ(keyboard.keyText(5, false), -1);
    EXPECT_EQ(keyboard.keyText(99, false), 0);
}

// MA 0x00097370 (MAMenuCredits' scroll step): ((1 / 20) * dt) * 480 + the
// carried fraction, truncated; the fraction kept as a float.
TEST_F(CampaignTest, CreditsScrollTwentyFourLinesASecond) {
    MAMenuCredits credits;
    engine::gameTimer() = Timer();
    // Without a frame time nothing moves.
    EXPECT_EQ(credits.scrollStep(), 0);
    EXPECT_EQ(credits.offset(), 0);
    EXPECT_EQ(credits.fraction(), 0.0f);

    // One game frame (two NTSC fields): 0.8008 of a line, carried in the
    // float fraction until a whole line is due.
    const double dt = 1001.0 / 30000.0;
    engine::gameTimer().step(dt, 0.0);
    ASSERT_EQ(engine::gameTimer().frameDt(), dt);
    EXPECT_EQ(credits.scrollStep(), 0);
    const double first = ((1.0 / 20.0) * dt) * 480.0;
    EXPECT_EQ(credits.fraction(), static_cast<float>(first));
    EXPECT_EQ(credits.scrollStep(), -1); // the components move up a line
    EXPECT_EQ(credits.fraction(),
              static_cast<float>(first + static_cast<double>(static_cast<float>(first)) - 1.0));
    EXPECT_EQ(credits.offset(), 1);

    // A second of game frames scrolls 24 lines; a page (480 lines) takes
    // the page time, 20 seconds, then the next page starts at line 0.
    std::int32_t lines = 1;
    for (int frame = 2; frame < 30; ++frame)
        lines -= credits.scrollStep();
    EXPECT_EQ(lines, 24);
    EXPECT_EQ(credits.offset(), 24);
    for (int frame = 30; frame < 600; ++frame)
        lines -= credits.scrollStep();
    EXPECT_EQ(lines, 480);
    EXPECT_EQ(credits.page(), 1);
    EXPECT_EQ(credits.offset(), 0);

    // Without the carry (0x0034b18c clear) the fraction is dropped each
    // frame and nothing ever moves at 30 frames a second.
    MAMenuCredits plain;
    MAMenuCredits::setCarryFraction(false);
    for (int frame = 0; frame < 30; ++frame)
        EXPECT_EQ(plain.scrollStep(), 0);
    EXPECT_EQ(plain.fraction(), 0.0f);
    MAMenuCredits::setCarryFraction(true);
    engine::gameTimer() = Timer();
}

// RegisterG33's reset at every boot and relaunch (OpenMA): the screens'
// globals start again as the original's zeroed and static data, so the
// first objective focused after a mission's relaunch counts as a change
// (MA 0x000a2450 plays its voice) and the briefing's return flag is gone.
TEST_F(CampaignTest, RelaunchStartsTheScreensGlobalsAgain) {
    MAPlayerProfileCampaignSelect::setReturnToCampaign(true);
    MAMenuCredits::setCarryFraction(false);
    resetG33ProcessState();
    EXPECT_FALSE(MAPlayerProfileCampaignSelect::returnToCampaign());
    EXPECT_FALSE(MAPlayerProfileCampaignSelect::hasProfiles());
    EXPECT_TRUE(MAMenuCredits::carryFraction());
    EXPECT_EQ(MAMenuObjectives::lastFocusTab(), 0u);
    EXPECT_EQ(MAPlayerProfileSelect::field34b650(), -1);
    EXPECT_TRUE(MAMenuMechStats::formPath().empty());
}

// MA 0x00095ec0 / MA 0x00095dc0 (0x00383c88): the briefing's back button
// sends the profile choice straight back to the campaign.
TEST_F(CampaignTest, ProfileChoiceReturnsToTheCampaign) {
    MAPlayerProfileCampaignSelect select;
    MAPlayerProfileCampaignSelect::setReturnToCampaign(true);
    select.open();
    EXPECT_EQ(select.update(), MACampaignManager::staticClassId());
    EXPECT_FALSE(MAPlayerProfileCampaignSelect::returnToCampaign());
}
