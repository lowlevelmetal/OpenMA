#include "engine/ai/MoeAIStateMachine.h"

#include "core/Random.h"
#include "engine/core/Memory.h"

#include <new>
#include <utility>

namespace ma::engine {
namespace {

// MA 0x00525ea0: the "Moe\AIState" heap, made on the first state's
// allocation.
mem::Heap* s_stateHeap = nullptr;

// The priority value SelectBestSubState starts from (0x3e8).
constexpr std::int32_t kNoPriority = 1000;
// The priority of a finished state.
constexpr std::int32_t kFinished = 3;

} // namespace

// MA 0x0021bc10 MoeAIStateMachine::MoeAIStateMachine
MoeAIStateMachine::MoeAIStateMachine() = default;

// MA 0x0021be00 MoeAIStateMachine::`scalar deleting destructor'
// MA 0x0021bc30 MoeAIStateMachine::~MoeAIStateMachine
MoeAIStateMachine::~MoeAIStateMachine() {
    deleteSubStates();
}

// The sub-states deleted first to last, as the original's loops in
// 0x0021bc30 and 0x0021ba30 do (the order std::vector destroys its elements
// in is the library's).
void MoeAIStateMachine::deleteSubStates() {
    for (auto& state : m_subStates)
        state.reset();
    m_subStates.clear();
}

// MA 0x0021b9d0
void MoeAIStateMachine::setSubStateByIndex(std::uint32_t index, MoeAIBrainRoot* brain) {
    setSubState(m_subStates[index].get(), brain);
}

// MA 0x0021b930 MoeAIStateMachine::SetSubState
void MoeAIStateMachine::setSubState(MoeAIState* state, MoeAIBrainRoot* brain) {
    if (m_current == state)
        return;
    if (m_current != nullptr)
        m_current->onExit(this, brain);
    m_current = state;
    state->onEnter(this, brain);
}

// MA 0x0021c1b0 MoeAIStateMachine::Think
void MoeAIStateMachine::think(MoeAIBrainRoot* brain) {
    if (!m_sequential) {
        MoeAIState* candidate = MoeAIStateMachine::selectBestSubState(brain);
        if (candidate != nullptr) {
            MoeAIState* current = m_current;
            if (current == nullptr || current->m_priority == kFinished) {
                if (current != candidate) {
                    if (current != nullptr)
                        current->onExit(this, brain);
                    m_current = candidate;
                    candidate->onEnter(this, brain);
                }
            } else if (!current->canRun(brain) || candidate->m_priority < m_current->m_priority) {
                MoeAIStateMachine::setSubState(candidate, brain);
            }
        }
    } else if (m_current != nullptr && m_current->m_done) {
        ++m_sequenceIndex;
        if (m_sequenceIndex >= static_cast<std::uint32_t>(m_subStates.size()))
            m_sequenceIndex = 0;
        setSubState(m_subStates[m_sequenceIndex].get(), brain);
        if (m_current != nullptr)
            m_current->m_done = false;
    }
    if (m_current != nullptr)
        m_current->onUpdate(this, brain);
}

// MA 0x0021be20 MoeAIStateMachine::SelectBestSubState
MoeAIState* MoeAIStateMachine::selectBestSubState(MoeAIBrainRoot* brain) {
    if (m_subStates.empty())
        return nullptr;
    std::vector<MoeAIState*> runnable;
    for (const auto& state : m_subStates)
        if (state->canRun(brain))
            runnable.push_back(state.get());
    std::vector<MoeAIState*> best;
    std::int32_t bestPriority = kNoPriority;
    for (MoeAIState* state : runnable) {
        if (state->m_priority < bestPriority) {
            best.clear();
            best.push_back(state);
            bestPriority = state->m_priority;
        } else if (state->m_priority == bestPriority) {
            best.push_back(state);
        }
    }
    if (best.empty())
        return nullptr;
    // MA 0x001d2934 rand, the shared stream; an unsigned remainder.
    const auto draw = static_cast<std::uint32_t>(crtRand().next());
    return best[draw % static_cast<std::uint32_t>(best.size())];
}

// MA 0x0021b970 MoeAIStateMachine::ForceSubStateByKey
bool MoeAIStateMachine::forceSubStateByKey(std::uint32_t key, MoeAIBrainRoot* brain) {
    if (key == 0 || m_subStates.empty())
        return false;
    MoeAIState* target = nullptr;
    for (const auto& state : m_subStates) {
        target = state.get();
        if (target->m_key == key)
            break;
    }
    if (m_current != nullptr)
        m_current->onExit(this, brain);
    m_current = target;
    target->onEnter(this, brain);
    return true;
}

// MA 0x0021ba30 MoeAIStateMachine::ClearSubStates
void MoeAIStateMachine::clearSubStates() {
    // The original leaves +4 on the deleted state; its callers (G11's state
    // list builders 0x0018c770, 0x0018cd00, 0x001907e0) run before the
    // first think, when there is none (inferred). OpenMA forgets it.
    m_current = nullptr;
    deleteSubStates();
}

// MA 0x0021c140 MoeAIStateMachine::AddSubState
void MoeAIStateMachine::addSubState(std::unique_ptr<MoeAIState> state, std::uint32_t key) {
    MoeAIState* added = state.get();
    m_subStates.push_back(std::move(state));
    added->m_key = key;
}

// MA 0x0021bd20 MoeAIState::MoeAIState
MoeAIState::MoeAIState(std::string_view name) : m_name(name) {}

// MA 0x0021c190 MoeAIState::`scalar deleting destructor'
// MA 0x0021bda0 MoeAIState::~MoeAIState
MoeAIState::~MoeAIState() = default;

// MA 0x001891c0 MoeAIState::operator new
void* MoeAIState::operator new(std::size_t size) {
    // The original also keeps the heap as the current pool (0x00525e9c),
    // which nothing in E17 reads. OpenMA: the memory is the C++ allocator's;
    // the heap is an accounting category (engine/core/Memory.h).
    mem::createHeapOnce(s_stateHeap, 0x7fffffff, "Moe\\AIState", mem::kHeapUsePools);
    return ::operator new(size);
}

void MoeAIState::operator delete(void* p) noexcept {
    ::operator delete(p);
}

// MA 0x0021b9f0
void MoeAIState::onEnter(MoeAIStateMachine*, MoeAIBrainRoot* brain) {
    if (!m_sequential)
        return;
    m_sequenceIndex = 0;
    setSubState(m_subStates[0].get(), brain);
    if (m_current != nullptr)
        m_current->m_done = false;
}

// MA 0x0021c280
void MoeAIState::onUpdate(MoeAIStateMachine*, MoeAIBrainRoot* brain) {
    MoeAIStateMachine::think(brain);
}

// MA 0x0021b910
void MoeAIState::setMachineSubState(MoeAIStateMachine* machine, std::uint32_t index, MoeAIBrainRoot* brain) {
    machine->setSubStateByIndex(index, brain);
}

// MA 0x0021b900 MoeAIState::CanRun
bool MoeAIState::canRun(MoeAIBrainRoot*) {
    return m_priority != kFinished;
}

// MA 0x0021b360 MoeAIBrainRoot::MoeAIBrainRoot
MoeAIBrainRoot::MoeAIBrainRoot() = default;

// MA 0x0021b3b0 MoeAIBrainRoot::`scalar deleting destructor'
// MA 0x0021b380 MoeAIBrainRoot::~MoeAIBrainRoot
MoeAIBrainRoot::~MoeAIBrainRoot() = default;

// MA 0x0021b390
bool MoeAIBrainRoot::attach(MoeEntity* owner) {
    m_owner = owner;
    return true;
}

// MA 0x0021b3a0
void MoeAIBrainRoot::update() {
    if (m_enabled)
        MoeAIStateMachine::think(this);
}

} // namespace ma::engine
