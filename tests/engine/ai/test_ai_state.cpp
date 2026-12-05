// Unit E17: the AI state machine (MA 0x0021b360-0x0021c28c, 0x001891c0;
// ai.md 2.2, vtables.md 7.7; docs/parity/E17-pathfinding-ai.md).
#include "core/Random.h"
#include "engine/ai/MoeAIStateMachine.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

// A state that records the calls it gets.
class TestState : public MoeAIState {
public:
    TestState(std::string_view name, std::vector<std::string>& log, std::int32_t priority = 1)
        : MoeAIState(name), m_log(log) {
        m_priority = priority;
    }
    void onEnter(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) override {
        m_log.push_back("enter " + m_name);
        MoeAIState::onEnter(machine, brain);
    }
    void onUpdate(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) override {
        m_log.push_back("update " + m_name);
        lastBrain = brain;
        lastMachine = machine;
        MoeAIState::onUpdate(machine, brain);
    }
    void onExit(MoeAIStateMachine*, MoeAIBrainRoot*) override { m_log.push_back("exit " + m_name); }
    bool canRun(MoeAIBrainRoot* brain) override {
        lastBrain = brain;
        return runnable && MoeAIState::canRun(brain);
    }

    bool runnable = true;
    MoeAIBrainRoot* lastBrain = nullptr;
    MoeAIStateMachine* lastMachine = nullptr;

private:
    std::vector<std::string>& m_log;
};

struct Machine {
    MoeAIBrainRoot brain;
    std::vector<std::string> log;

    TestState* add(std::string_view name, std::int32_t priority, std::uint32_t key = 0) {
        auto state = std::make_unique<TestState>(name, log, priority);
        TestState* raw = state.get();
        brain.addSubState(std::move(state), key);
        return raw;
    }
};

// rand() as the C runtime computes it, from a state.
int crtRandFrom(std::uint32_t& s) {
    s = s * 214013u + 2531011u;
    return static_cast<int>((s >> 16) & 0x7fffu);
}

} // namespace

// MA 0x0021bd20 MoeAIState::MoeAIState, 0x0021bc10, 0x0021b360.
TEST(ParityAIState, ConstructedAsTheOriginal) {
    std::vector<std::string> log;
    TestState state("Mech Patrol", log);
    EXPECT_EQ(state.m_name, "Mech Patrol");
    EXPECT_EQ(MoeAIState("x").m_priority, 1);
    EXPECT_TRUE(state.m_done);
    EXPECT_EQ(state.m_key, 0u);
    EXPECT_EQ(state.currentSubState(), nullptr);
    EXPECT_FALSE(state.sequential());
    MoeAIBrainRoot brain;
    EXPECT_TRUE(brain.m_enabled);
    EXPECT_EQ(brain.m_owner, nullptr);
    EXPECT_TRUE(brain.attach(nullptr));
}

// MA 0x0021be20: the runnable sub-states of the lowest priority value, one
// of them by rand() % count from the shared stream; no draw when none runs.
TEST(ParityAIState, SelectsAmongTheLowestPriorityWithTheSharedRand) {
    Machine m;
    TestState* patrol = m.add("patrol", 2);
    TestState* attack1 = m.add("attack1", 0);
    TestState* attack2 = m.add("attack2", 0);
    TestState* done = m.add("done", 3); // CanRun is false at priority 3
    (void)done;
    crtRand().seed(1);
    std::uint32_t s = 1;
    const int draw = crtRandFrom(s);
    EXPECT_EQ(draw, 41);
    MoeAIState* chosen = m.brain.selectBestSubState(&m.brain);
    EXPECT_EQ(chosen, draw % 2 == 0 ? attack1 : attack2);
    EXPECT_EQ(crtRand().state(), s);
    EXPECT_EQ(attack1->lastBrain, &m.brain);

    attack1->runnable = false;
    attack2->runnable = false;
    EXPECT_EQ(m.brain.selectBestSubState(&m.brain), patrol); // one candidate: a draw all the same
    crtRandFrom(s);
    EXPECT_EQ(crtRand().state(), s);
    patrol->runnable = false;
    EXPECT_EQ(m.brain.selectBestSubState(&m.brain), nullptr);
    EXPECT_EQ(crtRand().state(), s);

    MoeAIBrainRoot empty;
    EXPECT_EQ(empty.selectBestSubState(&empty), nullptr);
}

// MA 0x0021c1b0 Think: switches when there is no current state, when the
// current one is finished (3) or cannot run, or for a strictly lower
// priority value; then the current state updates.
TEST(ParityAIState, ThinkSwitchesByPriority) {
    Machine m;
    TestState* patrol = m.add("patrol", 2);
    TestState* attack = m.add("attack", 0);
    attack->runnable = false;
    crtRand().seed(1);
    m.brain.update();
    EXPECT_EQ(m.brain.currentSubState(), patrol);
    EXPECT_EQ(m.log, (std::vector<std::string>{"enter patrol", "update patrol"}));
    EXPECT_EQ(patrol->lastMachine, &m.brain);
    EXPECT_EQ(patrol->lastBrain, &m.brain);

    // A strictly lower value takes over.
    m.log.clear();
    attack->runnable = true;
    m.brain.update();
    EXPECT_EQ(m.brain.currentSubState(), attack);
    EXPECT_EQ(m.log, (std::vector<std::string>{"exit patrol", "enter attack", "update attack"}));

    // An equal or higher value does not, while the current one can run.
    m.log.clear();
    patrol->m_priority = 0;
    crtRand().seed(2); // rand() gives 45: the second, attack, which is current
    m.brain.update();
    EXPECT_EQ(m.brain.currentSubState(), attack);
    EXPECT_EQ(m.log, (std::vector<std::string>{"update attack"}));

    // The current one finished (3): the candidate takes over.
    m.log.clear();
    attack->m_priority = 3;
    m.brain.update();
    EXPECT_EQ(m.brain.currentSubState(), patrol);
    EXPECT_EQ(m.log, (std::vector<std::string>{"exit attack", "enter patrol", "update patrol"}));

    // The current one can no longer run: the candidate takes over even with
    // a higher value.
    m.log.clear();
    attack->m_priority = 5;
    patrol->runnable = false;
    m.brain.update();
    EXPECT_EQ(m.brain.currentSubState(), attack);
    EXPECT_EQ(m.log, (std::vector<std::string>{"exit patrol", "enter attack", "update attack"}));

    // Disabled, the brain does nothing.
    m.log.clear();
    m.brain.m_enabled = false;
    m.brain.update();
    EXPECT_TRUE(m.log.empty());
}

// Sequence mode (+0x14): MA 0x0021b9f0 restarts on the first sub-state;
// think moves on, wrapping, when the current one is done.
TEST(ParityAIState, SequenceModeWalksTheSubStates) {
    std::vector<std::string> log;
    MoeAIBrainRoot brain;
    auto outer = std::make_unique<TestState>("outer", log);
    TestState* outerRaw = outer.get();
    outer->setSequential(true);
    std::vector<TestState*> steps;
    for (const char* name : {"a", "b", "c"}) {
        auto step = std::make_unique<TestState>(name, log);
        steps.push_back(step.get());
        outer->addSubState(std::move(step), 0);
    }
    brain.addSubState(std::move(outer), 0);
    crtRand().seed(1);
    brain.update();
    EXPECT_EQ(brain.currentSubState(), outerRaw);
    EXPECT_EQ(outerRaw->currentSubState(), steps[0]);
    EXPECT_FALSE(steps[0]->m_done);
    EXPECT_EQ(log, (std::vector<std::string>{"enter outer", "enter a", "update outer", "update a"}));
    EXPECT_EQ(steps[0]->lastMachine, outerRaw);

    log.clear();
    brain.update(); // a not done: stays
    EXPECT_EQ(outerRaw->currentSubState(), steps[0]);
    steps[0]->m_done = true;
    log.clear();
    brain.update();
    EXPECT_EQ(outerRaw->currentSubState(), steps[1]);
    EXPECT_EQ(outerRaw->sequenceIndex(), 1u);
    EXPECT_FALSE(steps[1]->m_done);
    EXPECT_EQ(log, (std::vector<std::string>{"update outer", "exit a", "enter b", "update b"}));
    steps[1]->m_done = true;
    brain.update();
    steps[2]->m_done = true;
    brain.update();
    EXPECT_EQ(outerRaw->currentSubState(), steps[0]);
    EXPECT_EQ(outerRaw->sequenceIndex(), 0u);
}

// MA 0x0021b970: the sub-state with the key, the last one when none has it,
// switched to even when current; MA 0x0021b9d0 and 0x0021b910 by index.
TEST(ParityAIState, ForcesAndSetsSubStates) {
    Machine m;
    TestState* patrol = m.add("patrol", 2, 0x100);
    TestState* follow = m.add("follow", 1, 0x200);
    TestState* attack = m.add("attack", 0, 0x300);
    EXPECT_EQ(follow->m_key, 0x200u);
    EXPECT_FALSE(m.brain.forceSubStateByKey(0, &m.brain));
    EXPECT_TRUE(m.brain.forceSubStateByKey(0x200, &m.brain));
    EXPECT_EQ(m.brain.currentSubState(), follow);
    EXPECT_TRUE(m.brain.forceSubStateByKey(0x200, &m.brain));
    EXPECT_EQ(m.log, (std::vector<std::string>{"enter follow", "exit follow", "enter follow"}));
    EXPECT_TRUE(m.brain.forceSubStateByKey(0x999, &m.brain));
    EXPECT_EQ(m.brain.currentSubState(), attack);

    m.log.clear();
    m.brain.setSubStateByIndex(0, &m.brain);
    EXPECT_EQ(m.brain.currentSubState(), patrol);
    m.brain.setSubState(patrol, &m.brain); // current already: nothing
    EXPECT_EQ(m.log, (std::vector<std::string>{"exit attack", "enter patrol"}));
    attack->setMachineSubState(&m.brain, 1, &m.brain);
    EXPECT_EQ(m.brain.currentSubState(), follow);

    m.brain.clearSubStates();
    EXPECT_TRUE(m.brain.subStates().empty());
    EXPECT_EQ(m.brain.currentSubState(), nullptr);
    MoeAIBrainRoot empty;
    EXPECT_FALSE(empty.forceSubStateByKey(1, &empty));
}

namespace {

// A state that records its deletion.
class DyingState : public MoeAIState {
public:
    DyingState(std::string_view name, std::vector<std::string>& log) : MoeAIState(name), m_log(log) {}
    ~DyingState() override { m_log.push_back("delete " + m_name); }

private:
    std::vector<std::string>& m_log;
};

} // namespace

// MA 0x0021ba30 ClearSubStates and 0x0021bc30 (the machine's destructor):
// the sub-states are deleted first to last.
TEST(ParityAIState, DeletesSubStatesFirstToLast) {
    std::vector<std::string> log;
    {
        MoeAIBrainRoot brain;
        for (const char* name : {"a", "b", "c"})
            brain.addSubState(std::make_unique<DyingState>(name, log), 0);
        brain.clearSubStates();
        EXPECT_EQ(log, (std::vector<std::string>{"delete a", "delete b", "delete c"}));
        log.clear();
        for (const char* name : {"d", "e"})
            brain.addSubState(std::make_unique<DyingState>(name, log), 0);
    }
    EXPECT_EQ(log, (std::vector<std::string>{"delete d", "delete e"}));
}
