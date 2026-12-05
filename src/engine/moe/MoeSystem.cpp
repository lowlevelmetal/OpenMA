#include "engine/moe/MoeSystem.h"

#include "engine/moe/E15Pending.h"
#include "engine/moe/MoeEntity.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeMsg.h"

#include <format>
#include <string>

namespace ma::engine {
namespace {

std::unique_ptr<MoeProfiler>& profilerSlot() { // 0x00368764
    static std::unique_ptr<MoeProfiler> profiler;
    return profiler;
}

std::uint32_t g_executeCalls = 0;           // 0x003685cc
bool g_moePaused = false;                    // 0x003685d4
MoeSystem::InitHook g_initAfter = nullptr;   // 0x003685d8
MoeSystem::InitHook g_initBefore = nullptr;  // 0x003685dc
int g_initDepth = 0;                         // 0x00368614

} // namespace

// --- MoeProfiler -----------------------------------------------------------------

// MA 0x0006ef70 (unnamed)
MoeProfiler& MoeProfiler::get() {
    if (!profilerSlot())
        create();
    return *profilerSlot();
}

// MA 0x0006eec0 (unnamed)
bool MoeProfiler::create() {
    profilerSlot() = std::make_unique<MoeProfiler>();
    return profilerSlot() != nullptr;
}

// MA 0x0006eea0 (unnamed)
void MoeProfiler::destroy() {
    profilerSlot().reset();
}

// MA 0x0006ef00 MoeProfiler::MarkPass. The label goes nowhere in retail.
void MoeProfiler::markPass(int pass) {
    e15_pending::FrameHashTable_Get();
    const std::string label = std::format("Moe.ExePass-{}", pass + 1);
    (void)label;
    e15_pending::FrameHashTable_Get();
}

// MA 0x00011b30 (no-op)
void MoeProfiler::begin(MoeEntity& /*entity*/) {}

// MA 0x00011b30 (no-op)
void MoeProfiler::end(MoeEntity& /*entity*/) {}

// --- MoeSystem -------------------------------------------------------------------

// MA 0x0006b860 MoeSystem::MoeSystem
MoeSystem::MoeSystem() = default;

// MA 0x0006b880 MoeSystem::~MoeSystem
MoeSystem::~MoeSystem() {
    m_library.reset();
}

// MA 0x00011b30
void MoeSystem::handleMessage(MoeMsg& /*msg*/) {}

// MA 0x00011690
bool MoeSystem::isExecuteEnabled() const {
    return true;
}

// MA 0x00011690
bool MoeSystem::init() {
    return true;
}

// MA 0x0006b8e0 MoeSystem::Shutdown
bool MoeSystem::shutdown() {
    m_library.reset();
    return true;
}

// MA 0x0006ba80 MoeSystem::Execute. (OpenMA: a library without a root, which
// the original would dereference, executes nothing.)
bool MoeSystem::execute(std::uint32_t dtMs, std::uint32_t /*timeMs*/, EntityFilter filter) {
    MoeEntity* root = m_library->root();
    MoeProfiler::get().markPass(1);
    if (root)
        traversePreOrder(*root, [dtMs](MoeEntity& e) { return executeEntityCB(e, dtMs); }, filter);
    MoeProfiler::get().markPass(1);
    const bool result = MoeMsgQueue::get().dispatchAll();
    m_library->flushPendingDeletes();
    return result;
}

// MA 0x0006b9b0 (named MoeSystem::Reset)
bool MoeSystem::reset() {
    m_library->clear(false);
    MoeMsgQueue::get().clear();
    MoeProfiler::destroy();
    e15_pending::FrameHashTable_Destroy();
    return true;
}

// MA 0x0006b970 MoeSystem::LoadRoot
bool MoeSystem::loadRoot(std::string_view path) {
    m_library->setUidMapLookups(false);
    MoeEntity* root = m_library->load(m_files, path, false);
    m_library->setUidMapLookups(true);
    if (!root)
        return false;
    m_library->setRoot(root); // MA 0x00071650 on the library
    return true;
}

// MA 0x0006b9f0 MoeSystem::Init
bool MoeSystem::createLibrary() {
    m_library.reset();
    m_library = std::make_unique<MoeEntityLibrary>();
    return true;
}

// MA 0x0006b920 MoeSystem::ExecuteEntityCB
bool MoeSystem::executeEntityCB(MoeEntity& entity, std::uint32_t dtMs) {
    ++g_executeCalls;
    if (!g_moePaused && entity.hasFlag(moe_flag::ExecuteEnabled)) {
        MoeProfiler::get().begin(entity);
        entity.execute(dtMs);
        MoeProfiler::get().end(entity);
    }
    return true;
}

// MA 0x0006b9e0 MoeSystem::ExecuteEnabledFilter
bool MoeSystem::executeEnabledFilter(MoeEntity& entity) {
    return entity.hasFlag(moe_flag::ExecuteEnabled);
}

// MA 0x0006bae0 MoeSystem::InitEntityCB
bool MoeSystem::initEntityCB(MoeEntity& entity, int phase) {
    bool result = true;
    entity.library()->applyTemplate(entity);
    if (g_initBefore && !g_initBefore(entity, phase))
        return false;
    if (++g_initDepth == 1)
        e15_pending::FrameHashTable_Get();
    bool ok = true;
    if (phase != 0) {
        if (!entity.preActivate() || !entity.activate())
            ok = false;
    } else if (!entity.activate()) {
        ok = false;
    }
    if (g_initDepth == 1)
        e15_pending::FrameHashTable_Get();
    --g_initDepth;
    entity.setExecuteEnabled(ok);
    if (g_initAfter && !g_initAfter(entity, phase))
        result = false;
    return result;
}

void MoeSystem::setInitHooks(InitHook before, InitHook after) {
    g_initBefore = before;
    g_initAfter = after;
}

std::uint32_t MoeSystem::executeCallbackCount() {
    return g_executeCalls;
}

bool MoeSystem::moePaused() {
    return g_moePaused;
}

void MoeSystem::setMoePaused(bool paused) {
    g_moePaused = paused;
}

} // namespace ma::engine
