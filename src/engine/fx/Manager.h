#pragma once

// The effects manager (mgFX::Manager, vtable 0x2ecd10, one slot, 0x410
// bytes; local/re/maps/fx.md 1, 3). The World makes one (World::InitFX, MA
// 0x000c7510, World+0x1c) and registers the two effect modules in it: slot 0
// the standard controller module (Sine Wave, Linear Fade, Exponential Fade
// controllers), slot 1 the particle module (the emitters and their shared
// particle pool); both are unit E12's. The manager loads effect files
// (.cfx) into sequencers, keeps every sequencer in one of two lists (the
// running ones, in the order they started, and the others) and updates the
// running ones once per game frame (Game::Update, after the scene update).
// The parity record is docs/parity/E11-fx-sequencer.md.

#include <array>
#include <cstddef>
#include <cstdint>
#include <list>
#include <string_view>

namespace ma::vfs {
class FileManager;
}

namespace ma::engine::mgfx {

class Controller; // unit E12: mgFX::Controller (vtable 0x31fdfc)
class Emitter;    // unit E12: mgFX::Emitter (vtable 0x31fcb0)
class Module;     // unit E12: the modules' interface (StdCtrlModule 0x31fb68, ParticleModule 0x31fab0)
class Sequencer;

class Manager {
public:
    static constexpr std::size_t kModuleSlots = 256;

    // MA 0x0005cab0 Manager::Manager: both lists empty, every module slot
    // empty.
    Manager();
    // slot 0 MA 0x0005cbc0 Manager::`scalar deleting dtor', MA 0x0005cb20
    // Manager::~Manager: empties both lists (the sequencers belong to their
    // effect nodes, which destroy them through destroySequencer).
    virtual ~Manager();
    Manager(const Manager&) = delete;
    Manager& operator=(const Manager&) = delete;

    // OpenMA: the file manager the effect files and the files they name are
    // opened with (the original's FileManager singleton and its current
    // directory). Without one nothing loads.
    void setFileManager(vfs::FileManager* files) { m_files = files; }
    vfs::FileManager* fileManager() const { return m_files; }

    // MA 0x0005ca30 Manager::RegisterModule: stores the module in its slot
    // when there is one and the slot is empty. Returns 0.
    std::int32_t registerModule(Module* module, std::uint8_t slot);
    // MA 0x0005ca50 Manager::CreateController: the module's slot 8 (+0x20)
    // with (owner, type, out). Returns 0. OpenMA: without a module in the
    // slot (the original would call through a null pointer) *out is left
    // as it was.
    std::int32_t createController(Sequencer* owner, std::uint8_t slot, std::uint16_t type, Controller** out);
    // MA 0x0005ca80 Manager::CreateEmitter: the module's slot 9 (+0x24).
    // Returns 0; the same OpenMA guard.
    std::int32_t createEmitter(Sequencer* owner, std::uint8_t slot, std::uint16_t type, Emitter** out);

    // MA 0x0005cd70 Manager::LoadSequencer: splits the path, pushes its
    // folder as the current directory, opens the file (StreamIO flags 9);
    // when it opens: a new sequencer (the "mgFX\Sequencer" heap), the folder
    // popped, the folder kept in the sequencer, Sequencer::Load, the
    // sequencer linked into the list its clock state says (stopped after a
    // load: the idle list), the file closed. When it does not open, the
    // folder popped and nullptr.
    Sequencer* loadSequencer(std::string_view path);
    // MA 0x0005cce0 Manager::AddSequencer: appends the sequencer to the
    // running list when its clock runs, else to the idle list.
    void addSequencer(Sequencer* sequencer);
    // MA 0x0005cd20 Manager::RelinkSequencer: a running sequencer leaves the
    // idle list (every occurrence) and is appended to the running list; any
    // other leaves the running list and is appended to the idle list.
    void relinkSequencer(Sequencer* sequencer);
    // MA 0x0005cb80 Manager::DestroySequencer: the sequencer leaves the list
    // its clock state names (every occurrence), then is deleted.
    void destroySequencer(Sequencer* sequencer);
    // MA 0x0005cbe0 Manager::Update: every running sequencer's update, in
    // list order; then, for each that reported it is finished, in the same
    // order, its holder node (if any) is destroyed (slot 4, which deletes
    // the placeholder and with it the effect node and its sequencer).
    // Finished sequencers without a holder stay in the list.
    void update();

    Module* module(std::uint8_t slot) const { return m_modules[slot]; }
    const std::list<Sequencer*>& running() const { return m_running; }
    const std::list<Sequencer*>& idle() const { return m_idle; }

private:
    // +0x04: not written by the constructor.
    std::list<Sequencer*> m_running;                  // +0x08 clock state 1
    std::list<Sequencer*> m_idle;                     // +0x0c every other state
    std::array<Module*, kModuleSlots> m_modules = {}; // +0x10

    // OpenMA
    vfs::FileManager* m_files = nullptr;
};

} // namespace ma::engine::mgfx
