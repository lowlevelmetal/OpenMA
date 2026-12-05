#pragma once

// MoeSystem, the engine's world (vtable 0x002ed610, 9 slots; the base of Game
// and MAGame, local/re/maps/gameobj.md 1 and 6, vtables.md 7.10), the Moe
// profiler, and the tree callbacks of the Execute and activation passes.
//
// MoeSystem's first base is the message receiver (0x002ed8d4), so its first
// two slots are HandleMessage and IsExecuteEnabled. It owns the library at
// +0x4. In retail Game overrides Execute (slot 5) with its Update and runs
// the Execute pass from PostUpdate with the callbacks below.

#include "engine/moe/MoeInterfaces.h"

#include <cstdint>
#include <memory>
#include <string_view>

namespace ma::vfs {
class FileManager;
} // namespace ma::vfs

namespace ma::engine {

class MoeEntity;
class MoeEntityLibrary;

// The Moe profiler: a one-byte object (0x00368764) whose per-entity markers
// are the shared no-op MA 0x00011b30 in retail.
class MoeProfiler {
public:
    // MA 0x0006ef70 (unnamed; OpenMA: MoeProfiler::Get): created on first use.
    static MoeProfiler& get();
    // MA 0x0006eec0 (unnamed; OpenMA: MoeProfiler::Create): the old one
    // deleted, a new one made; answers whether it was.
    static bool create();
    // MA 0x0006eea0 (unnamed; OpenMA: MoeProfiler::Destroy)
    static void destroy();

    // MA 0x0006ef00 MoeProfiler::MarkPass(pass): formats the label
    // "Moe.ExePass-%d" (pass + 1) into the debug text buffer (MA 0x00200d70)
    // between two FrameHashTable::Get calls and drops it: no effect but the
    // table's creation.
    void markPass(int pass);
    // The markers around Execute: MA 0x00011b30 (no-op).
    void begin(MoeEntity& entity);
    void end(MoeEntity& entity);
};

class MoeSystem : public MoeMsgReceiver {
public:
    // An Execute-pass filter: whether to descend into the entity's children.
    using EntityFilter = bool (*)(MoeEntity& entity);
    // The activation pass's hooks (0x003685dc before, 0x003685d8 after an
    // entity; the App's loading screen installs them): false stops.
    using InitHook = bool (*)(MoeEntity& entity, int phase);

    // MA 0x0006b860 MoeSystem::MoeSystem: no library.
    MoeSystem();

    // --- vtable 0x002ed610 ----------------------------------------------------
    // slot 0 (+0x00) HandleMessage: MA 0x00011b30 (no-op)
    void handleMessage(MoeMsg& msg) override;
    // slot 1 (+0x04) IsExecuteEnabled: MA 0x00011690 (true)
    bool isExecuteEnabled() const override;
    // slot 2 (+0x08) MA 0x0006ba60 MoeSystem::ScalarDeletingDtor, MA
    // 0x0006b880 MoeSystem::~MoeSystem: the library deleted.
    virtual ~MoeSystem();
    // slot 3 (+0x0c) Init: MA 0x00011690 (true; Game::Init overrides).
    virtual bool init();
    // slot 4 (+0x10) MA 0x0006b8e0 MoeSystem::Shutdown: the library deleted;
    // true.
    virtual bool shutdown();
    // slot 5 (+0x14) MA 0x0006ba80 MoeSystem::Execute(dtMs, timeMs, filter):
    // the Execute pass pre-order from the library's root (ExecuteEntityCB,
    // context dtMs, the filter), between two profiler markers; then
    // MoeMsgQueue::DispatchAll, whose answer is returned, then the library's
    // FlushPendingDeletes. Game::Update overrides it in retail.
    virtual bool execute(std::uint32_t dtMs, std::uint32_t timeMs, EntityFilter filter);
    // slot 6 (+0x18) MA 0x0006b9b0 (named MoeSystem::Reset): the library
    // cleared (Clear(false)), the message queue cleared, the profiler and the
    // FrameHashTable destroyed; true.
    virtual bool reset();
    // slot 7 (+0x1c) MA 0x0006b970 MoeSystem::LoadRoot(path): the library loads
    // the stream with list lookups for UIDs (uidMapLookups off, on again
    // afterwards); the result becomes the library's root. False when nothing
    // loaded.
    virtual bool loadRoot(std::string_view path);
    // slot 8 (+0x20) MA 0x0006b9f0 MoeSystem::Init (CreateLibrary): the old
    // library deleted, a new MoeEntityLibrary; true.
    virtual bool createLibrary();

    // MA 0x0006b910 MoeSystem::GetLibrary (also a folded "+4" getter of other
    // classes).
    MoeEntityLibrary* library() const { return m_library.get(); }

    // OpenMA: the file manager LoadRoot reads through (the original's
    // singleton).
    void setFileManager(vfs::FileManager* files) { m_files = files; }
    vfs::FileManager* fileManager() const { return m_files; }

    // MA 0x0006b920 MoeSystem::ExecuteEntityCB(e, dtMs): counts the call
    // (0x003685cc); unless the Moe pause byte (0x003685d4, never set in
    // retail) is set, an entity with flag 0x800 runs Execute(dtMs) between
    // the profiler's markers. Answers true.
    static bool executeEntityCB(MoeEntity& entity, std::uint32_t dtMs);
    // MA 0x0006b9e0 MoeSystem::ExecuteEnabledFilter: flag 0x800.
    static bool executeEnabledFilter(MoeEntity& entity);
    // MA 0x0006bae0 MoeSystem::InitEntityCB(e, phase), the activation pass's
    // callback: the template applied (e's library); the pre-hook (false
    // stops the pass); with phase non-zero PreActivate and then Activate,
    // with phase 0 Activate; SetExecuteEnabled(whether they all succeeded);
    // the post-hook (false makes the answer false). The nesting depth
    // 0x00368614 brackets the calls (FrameHashTable::Get at depth 1).
    static bool initEntityCB(MoeEntity& entity, int phase);

    static void setInitHooks(InitHook before, InitHook after);
    static std::uint32_t executeCallbackCount(); // 0x003685cc
    static bool moePaused();                     // 0x003685d4
    static void setMoePaused(bool paused);

protected:
    std::unique_ptr<MoeEntityLibrary> m_library; // +0x04
    vfs::FileManager* m_files = nullptr;         // OpenMA
};

} // namespace ma::engine
