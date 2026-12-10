// Unit G27: the mission's scripting state (docs/parity/G27-mission.md),
// the global and nation statistics and the multiplayer game types.
#include "game/mission/MPGameType.h"
#include "game/mission/MissionState.h"
#include "game/mission/MissionStats.h"
#include "game/world/WorldTestSupport.h"

#include <gtest/gtest.h>

#include <string>

using namespace ma;
using namespace ma::game;

namespace {

class MissionStateTest : public game::test::WorldTest {
protected:
    void SetUp() override {
        WorldTest::SetUp();
        state().reset();
    }
    void TearDown() override {
        state().reset();
        WorldTest::TearDown();
    }
    static MissionState& state() { return MissionState::get(); }
};

} // namespace

// MA 0x000fc440 MissionState::Reset
TEST_F(MissionStateTest, ResetMakesEveryVariableTrueAndEveryObjectiveEmpty) {
    MissionState& s = state();
    s.setCurrentObjective(4);
    s.objective(3).objects = {7, 8};
    s.objective(3).complete = true;
    s.reset();
    EXPECT_EQ(s.currentObjective(), 0);
    for (int i = 0; i < MissionState::kVariableCount; ++i) {
        EXPECT_EQ(s.variable(i), 1);
        EXPECT_EQ(s.variableName(i), "Variable " + std::to_string(i));
    }
    for (int i = 0; i < MissionState::kObjectiveCount; ++i) {
        const MissionObjective& o = s.objective(i);
        EXPECT_EQ(o.editorName, "Objective " + std::to_string(i));
        EXPECT_FALSE(o.enabled);
        EXPECT_FALSE(o.complete);
        EXPECT_EQ(o.unknown59, 1);
        EXPECT_EQ(o.textId, 0u);
        EXPECT_EQ(o.descId, 0u);
        EXPECT_TRUE(o.image.empty());
        EXPECT_TRUE(o.soundEvent.empty());
        EXPECT_TRUE(o.objects.empty());
        for (std::int32_t v : o.variables)
            EXPECT_EQ(v, -1);
    }
}

// The names are copied with strncpy(name, text, 0x3c).
TEST_F(MissionStateTest, VariableNamesKeepSixtyCharacters) {
    const std::string longName(80, 'x');
    state().setVariableName(2, longName);
    EXPECT_EQ(state().variableName(2), std::string(0x3c, 'x'));
    state().setVariableName(2, "short");
    EXPECT_EQ(state().variableName(2), "short");
}

// MA 0x000fc210 MissionObjectives::Update: an enabled objective completes
// when every variable it names is set; the current one then advances past
// the enabled, complete objectives (MA 0x000fc1a0).
TEST_F(MissionStateTest, AnObjectiveCompletesWhenAllItsVariablesAreSet) {
    MissionState& s = state();
    for (int i = 0; i < MissionState::kVariableCount; ++i)
        s.setVariable(i, 0);
    MissionObjective& first = s.objective(0);
    first.enabled = true;
    first.variables[0] = 3;
    first.variables[4] = 5;
    s.objective(1).enabled = true;
    s.objective(1).variables[0] = 6;

    s.setVariable(3, 1);
    s.updateObjectives();
    EXPECT_FALSE(first.complete);
    EXPECT_EQ(s.currentObjective(), 0);

    s.setVariable(5, 1);
    s.updateObjectives();
    EXPECT_TRUE(first.complete);
    EXPECT_EQ(s.currentObjective(), 1);
    EXPECT_EQ(s.variable(MissionState::kAllObjectivesCompleteVariable), 0) << "objective 1 is still open";

    s.setVariable(6, 1);
    s.updateObjectives();
    EXPECT_TRUE(s.objective(1).complete);
    // Objective 2 is disabled: the current one stops there.
    EXPECT_EQ(s.currentObjective(), 2);
    EXPECT_EQ(s.variable(MissionState::kAllObjectivesCompleteVariable), 1);
}

// Slots of -1 and of 30 or more are skipped; an objective with none never
// completes; disabled objectives neither complete nor count.
TEST_F(MissionStateTest, ObjectivesWithoutVariablesNeverComplete) {
    MissionState& s = state();
    s.objective(0).enabled = true;
    s.objective(0).variables[0] = 30;
    s.objective(0).variables[1] = 99;
    s.objective(2).variables[0] = 1; // disabled
    s.updateObjectives();
    EXPECT_FALSE(s.objective(0).complete);
    EXPECT_FALSE(s.objective(2).complete);
    EXPECT_EQ(s.currentObjective(), 0);

    // With no enabled objective, variable 29 is left alone.
    s.setVariable(MissionState::kAllObjectivesCompleteVariable, 0);
    s.objective(0).enabled = false;
    s.updateObjectives();
    EXPECT_EQ(s.variable(MissionState::kAllObjectivesCompleteVariable), 0);
}

// The variables are ANDed as bytes: the first slot with 1, the others with
// the running value, so a variable holding 2 is not "set".
TEST_F(MissionStateTest, VariablesAreAndedAsBytes) {
    MissionState& s = state();
    s.objective(0).enabled = true;
    s.objective(0).variables[0] = 4;
    s.setVariable(4, 2);
    s.updateObjectives();
    EXPECT_FALSE(s.objective(0).complete);

    s.objective(1).enabled = true;
    s.objective(1).variables[2] = 4; // a later slot: 1 & 2
    s.updateObjectives();
    EXPECT_FALSE(s.objective(1).complete);

    s.setVariable(4, 3);
    s.updateObjectives();
    EXPECT_TRUE(s.objective(0).complete);
    EXPECT_TRUE(s.objective(1).complete);
}

// MA 0x000fc1a0 MissionObjectives::AdvanceCurrent: at most 9 first, then on
// past enabled and complete objectives, up to 10.
TEST_F(MissionStateTest, AdvanceCurrentSkipsCompletedObjectives) {
    MissionState& s = state();
    for (int i = 1; i < 4; ++i) {
        s.objective(i).enabled = true;
        s.objective(i).complete = true;
    }
    s.advanceCurrent();
    EXPECT_EQ(s.currentObjective(), 4);

    s.setCurrentObjective(9);
    s.advanceCurrent();
    EXPECT_EQ(s.currentObjective(), 9);
    s.objective(9).enabled = true;
    s.objective(9).complete = true;
    s.advanceCurrent();
    EXPECT_EQ(s.currentObjective(), 10);
}

// The objective part of MA 0x000c8790: objective 0 points at the vehicle.
TEST_F(MissionStateTest, TheItVehicleBecomesObjectiveZero) {
    MissionState& s = state();
    s.setCurrentObjective(3);
    MissionObjective& o = s.objective(0);
    o.complete = true;
    o.textId = 5;
    o.objects = {1, 2};
    s.trackItVehicle(0x1234);
    EXPECT_EQ(s.currentObjective(), 0);
    EXPECT_TRUE(o.enabled);
    EXPECT_FALSE(o.complete);
    EXPECT_EQ(o.textId, 0u);
    EXPECT_TRUE(o.editorName.empty());
    EXPECT_EQ(o.objects, (std::vector<std::uint32_t>{0x1234}));
    for (std::int32_t v : o.variables)
        EXPECT_EQ(v, 30);
    // Its slots are all ignored: it never completes.
    s.updateObjectives();
    EXPECT_FALSE(o.complete);
}

// MA 0x00103100 MAGlobalStats::Get, MA 0x00103150 MAGlobalStats::Set: the
// user statistics are stored; TimeLeft, Alive and Dead are computed (no
// network game and no players here).
TEST_F(MissionStateTest, GlobalStatisticsStoreTheUserValues) {
    MAGlobalStats::values().fill(0);
    EXPECT_EQ(MAGlobalStats::set(3, 42), 42);
    EXPECT_EQ(MAGlobalStats::get(3), 42);
    EXPECT_EQ(MAGlobalStats::set(MAGlobalStats::kAlive, 5), 0);
    EXPECT_EQ(MAGlobalStats::values()[MAGlobalStats::kAlive], 5);
    EXPECT_EQ(MAGlobalStats::get(MAGlobalStats::kAlive), 0);
    EXPECT_EQ(MAGlobalStats::get(MAGlobalStats::kDead), 0);
    EXPECT_EQ(MAGlobalStats::get(MAGlobalStats::kTimeLeft), 0);
    EXPECT_EQ(MAGlobalStats::get(11), 0);
    MAGlobalStats::values().fill(0);
    EXPECT_EQ(MANationStats::get(1, 1), 0);
    EXPECT_FALSE(MANationStats::isNationPresent(1));
}

// The game type tables (MA 0x000fdfe0-0x000fe400).
TEST(MPGameType, PredicatesFollowTheSwitchTables) {
    using namespace mp_game_type;
    std::string teams;
    std::string lms;
    for (std::int32_t t = 0; t < kCount; ++t) {
        teams += isTeamGame(t) ? '1' : '0';
        lms += isLastManStanding(t) ? '1' : '0';
    }
    EXPECT_EQ(teams, "0111010010000");
    EXPECT_EQ(lms, "0100000001000");
    EXPECT_TRUE(isGrinder(6));
    EXPECT_TRUE(isGrinder(13));
    EXPECT_FALSE(isGrinder(12));
    EXPECT_TRUE(isTerritories(8));
    EXPECT_TRUE(isTerritories(12));
    EXPECT_TRUE(isKingOfTheHill(5));
    EXPECT_TRUE(isKingOfTheHill(11));
    EXPECT_FALSE(isScoreLimited(10));
    EXPECT_TRUE(isScoreLimited(4));
    EXPECT_FALSE(isFreeForAll(8));
    EXPECT_TRUE(isFreeForAll(4));
    EXPECT_FALSE(allowsTeamSelect(9));
    EXPECT_TRUE(allowsTeamSelect(8));
    EXPECT_TRUE(hasRespawn(12));
    EXPECT_FALSE(hasRespawn(9));
    EXPECT_EQ(maxSides(2), 2);
    EXPECT_EQ(maxSides(6), 4);
    EXPECT_EQ(maxSides(7), 12);
    const std::int32_t menu[] = {6, 10, 3, 9, 1, 11, 5, 12, 8, 2, 4, 7, 0};
    for (std::int32_t i = 0; i < kCount; ++i)
        EXPECT_EQ(fromMenuIndex(i), menu[i]);
    EXPECT_EQ(fromMenuIndex(13), 0);
    EXPECT_TRUE(name(13).empty());
}
