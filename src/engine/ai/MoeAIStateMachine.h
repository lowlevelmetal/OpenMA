#pragma once

// The AI's hierarchical state machine (ai.md 2.1, 2.2; vtables.md 7.7):
//
//   MoeAIStateMachine (vtable 0x003206a0, 5 slots, 0x1c bytes): a list of
//     sub-states and the current one;
//   MoeAIState : MoeAIStateMachine (vtable 0x003206b4, 10 slots, 0x34
//     bytes): a named state with a priority and a key (the behaviour class
//     id it serves), itself a machine of sub-states; the 26 states of the
//     game (G12, G42) derive from it;
//   MoeAIBrainRoot : MoeAIStateMachine (vtable 0x0032065c, 8 slots): the
//     machine at the top, a unit's brain (MAAIBrain, G11, derives from it).
//
// Every call down the machine carries the brain at the top, which the
// states read their unit from.
//
// Each think, a machine not in sequence mode asks every sub-state whether it
// can run and picks, among those of the lowest priority value, one at random
// with the C runtime's rand() (the process's one stream, core's crtRand()).
// It switches to it when there is no current state, when the current one has
// priority 3 (finished), when the current one can no longer run, or when the
// candidate's priority value is strictly lower. In sequence mode it moves to
// the next sub-state (wrapping) when the current one says it is done. Then
// the current state updates. Parity record: docs/parity/E17-pathfinding-ai.md.

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ma::engine {

class MoeAIBrainRoot;
class MoeAIState;
class MoeEntity;

class MoeAIStateMachine {
public:
    // MA 0x0021bc10: no current state, no sub-states, not in sequence mode.
    MoeAIStateMachine();
    // Slot 0: MA 0x0021be00 (scalar deleting), MA 0x0021bc30 (the body:
    // every sub-state deleted, the list freed).
    virtual ~MoeAIStateMachine();

    MoeAIStateMachine(const MoeAIStateMachine&) = delete;
    MoeAIStateMachine& operator=(const MoeAIStateMachine&) = delete;

    // Slot 1, MA 0x0021b9d0: setSubState (slot 2) with the index-th
    // sub-state.
    virtual void setSubStateByIndex(std::uint32_t index, MoeAIBrainRoot* brain);
    // Slot 2, MA 0x0021b930: unless `state` is current already, the current
    // state's onExit, then `state` current and its onEnter.
    virtual void setSubState(MoeAIState* state, MoeAIBrainRoot* brain);
    // Slot 3, MA 0x0021c1b0: one decision and the current state's update
    // (above).
    virtual void think(MoeAIBrainRoot* brain);
    // Slot 4, MA 0x0021be20: the sub-states that can run (slot 9), those of
    // the lowest priority value below 1000, and one of them by
    // rand() % count; null when none can run (and then no rand() is drawn).
    virtual MoeAIState* selectBestSubState(MoeAIBrainRoot* brain);

    // MA 0x0021b970: the first sub-state whose key is `key` (the last
    // sub-state when none is) made current: the current one's onExit and
    // the new one's onEnter, even when it is current already. False for key
    // 0 or no sub-states.
    bool forceSubStateByKey(std::uint32_t key, MoeAIBrainRoot* brain);
    // MA 0x0021ba30: every sub-state deleted and the list emptied.
    void clearSubStates();
    // MA 0x0021c140: `state` appended, its key set.
    void addSubState(std::unique_ptr<MoeAIState> state, std::uint32_t key);

    MoeAIState* currentSubState() const { return m_current; }
    const std::vector<std::unique_ptr<MoeAIState>>& subStates() const { return m_subStates; }
    bool sequential() const { return m_sequential; }
    void setSequential(bool on) { m_sequential = on; }
    std::uint32_t sequenceIndex() const { return m_sequenceIndex; }

protected:
    MoeAIState* m_current = nullptr;                      // +0x04
    std::vector<std::unique_ptr<MoeAIState>> m_subStates; // +0x08
    bool m_sequential = false;                            // +0x14
    std::uint32_t m_sequenceIndex = 0;                    // +0x18

private:
    void deleteSubStates();
};

class MoeAIState : public MoeAIStateMachine {
public:
    // MA 0x0021bd20 MoeAIState::MoeAIState(name): priority 1, done, key 0.
    explicit MoeAIState(std::string_view name);
    // Slot 0: MA 0x0021c190 (scalar deleting), MA 0x0021bda0 (the body: the
    // name freed, then the machine's).
    ~MoeAIState() override;

    // MA 0x001891c0, the states' operator new(size, heap = 0): the
    // "Moe\AIState" heap (made on first use, flag 0x1000) when none is
    // given. OpenMA allocates with C++.
    static void* operator new(std::size_t size);
    static void operator delete(void* p) noexcept;

    // Slot 5, MA 0x0021b9f0: in sequence mode, the sequence restarted on the
    // first sub-state (slot 2) and the new current state's done flag
    // cleared.
    virtual void onEnter(MoeAIStateMachine* machine, MoeAIBrainRoot* brain);
    // Slot 6, MA 0x0021c280: think (MA 0x0021c1b0, not through the slot)
    // with the brain: the state runs its own sub-states.
    virtual void onUpdate(MoeAIStateMachine* machine, MoeAIBrainRoot* brain);
    // Slot 7, MA 0x00011b40 (the shared `ret 8`): nothing.
    virtual void onExit(MoeAIStateMachine* /*machine*/, MoeAIBrainRoot* /*brain*/) {}
    // Slot 8, MA 0x0021b910: machine->setSubStateByIndex(index, brain), the
    // state itself unused.
    virtual void setMachineSubState(MoeAIStateMachine* machine, std::uint32_t index, MoeAIBrainRoot* brain);
    // Slot 9, MA 0x0021b900: whether the priority is not 3.
    virtual bool canRun(MoeAIBrainRoot* brain);

    std::string m_name;          // +0x1c
    std::int32_t m_priority = 1; // +0x28 lower runs first; 3 means finished
    bool m_done = true;          // +0x2c in a sequence: move on
    std::uint32_t m_key = 0;     // +0x30 the behaviour class id (addSubState)
};

class MoeAIBrainRoot : public MoeAIStateMachine {
public:
    // MA 0x0021b360: the machine's, enabled, no owner.
    MoeAIBrainRoot();
    // Slot 0: MA 0x0021b3b0 (scalar deleting), MA 0x0021b380 (the body).
    ~MoeAIBrainRoot() override;

    // Slot 5, MA 0x0021b390: the owner kept. True.
    virtual bool attach(MoeEntity* owner);
    // Slot 6, MA 0x0021b3a0: when enabled, think (not through the slot) with
    // itself as the brain.
    virtual void update();
    // Slot 7, MA 0x000117e0 (the shared `ret`): nothing; MAAIBrain's Refresh.
    virtual void refresh() {}

    bool m_enabled = true;        // +0x1c
    MoeEntity* m_owner = nullptr; // +0x20 the unit (MAAIBrain's owner mover)
};

} // namespace ma::engine
