#include "engine/fx/Manager.h"

#include "engine/fx/Module.h"
#include "engine/fx/Sequencer.h"
#include "engine/scene/SceneNode.h"
#include "vfs/FileManager.h"
#include "vfs/Path.h"
#include "vfs/StreamIO.h"

#include <algorithm>
#include <string>
#include <vector>

namespace ma::engine::mgfx {

// MA 0x0005cab0 Manager::Manager
Manager::Manager() = default;

// MA 0x0005cb20 Manager::~Manager (with the scalar deleting destructor, MA
// 0x0005cbc0): the lists emptied, the sequencers left to their owners.
Manager::~Manager() = default;

// MA 0x0005ca30 Manager::RegisterModule
std::int32_t Manager::registerModule(Module* module, std::uint8_t slot) {
    if (module != nullptr && m_modules[slot] == nullptr)
        m_modules[slot] = module;
    return 0;
}

// MA 0x0005ca50 Manager::CreateController
std::int32_t Manager::createController(Sequencer* owner, std::uint8_t slot, std::uint16_t type,
                                       Controller** out) {
    if (Module* module = m_modules[slot])                              // OpenMA: the original has no test
        module->createController(owner, static_cast<std::int16_t>(type), out); // slot 8
    return 0;
}

// MA 0x0005ca80 Manager::CreateEmitter
std::int32_t Manager::createEmitter(Sequencer* owner, std::uint8_t slot, std::uint16_t type, Emitter** out) {
    if (Module* module = m_modules[slot])                           // OpenMA: the original has no test
        module->createEmitter(owner, static_cast<std::int16_t>(type), out); // slot 9
    return 0;
}

// MA 0x0005cd70 Manager::LoadSequencer
Sequencer* Manager::loadSequencer(std::string_view path) {
    // Path::Split (MA 0x000285f0) into the folder and the file name; an empty
    // path gives neither (the original then reads its uninitialised buffers).
    const auto parts = vfs::path::split(path);
    const std::string directory = parts ? parts->dir : std::string();
    const std::string name = parts ? parts->file : std::string();
    if (m_files == nullptr) // OpenMA: no file manager, no file
        return nullptr;
    vfs::CurrentDirectory& cwd = m_files->currentDirectory();
    cwd.push(directory); // Path::PushDir (MA 0x00028f70)
    vfs::StreamIO in;
    if (!in.open(m_files, name, vfs::StreamIO::kRead | vfs::StreamIO::kWholeFile)) { // flags 9
        cwd.pop(); // Path::PopDir (MA 0x00028e00)
        return nullptr;
    }
    auto* sequencer = new Sequencer(this); // the "mgFX\Sequencer" heap
    cwd.pop();
    sequencer->setDirectory(directory);
    sequencer->load(in);
    if (sequencer->clock().state() == Clock::kRunning)
        m_running.push_back(sequencer);
    else
        m_idle.push_back(sequencer);
    in.close();
    return sequencer;
}

// MA 0x0005cce0 Manager::AddSequencer
void Manager::addSequencer(Sequencer* sequencer) {
    if (sequencer->clock().state() == Clock::kRunning)
        m_running.push_back(sequencer);
    else
        m_idle.push_back(sequencer);
}

// MA 0x0005cd20 Manager::RelinkSequencer
void Manager::relinkSequencer(Sequencer* sequencer) {
    if (sequencer->clock().state() == Clock::kRunning) {
        m_idle.remove(sequencer);
        m_running.push_back(sequencer);
    } else {
        m_running.remove(sequencer);
        m_idle.push_back(sequencer);
    }
}

// MA 0x0005cb80 Manager::DestroySequencer
void Manager::destroySequencer(Sequencer* sequencer) {
    if (sequencer->clock().state() == Clock::kRunning)
        m_running.remove(sequencer);
    else
        m_idle.remove(sequencer);
    delete sequencer; // slot 0 (deleting)
}

// MA 0x0005cbe0 Manager::Update
void Manager::update() {
    std::vector<Sequencer*> finished; // a std::list in the original
    for (Sequencer* sequencer : m_running) {
        if (!sequencer->update())
            finished.push_back(sequencer);
    }
    for (Sequencer* sequencer : finished) {
        // OpenMA: a sequencer an earlier holder took with it is skipped (the
        // original reads the freed one; a placeholder holds one effect, so
        // the game never gets there).
        if (std::ranges::find(m_running, sequencer) == m_running.end())
            continue;
        // MA 0x0005cf80 Sequencer::GetHolderNode; the holder's slot 4.
        if (engine::SceneNode* holder = sequencer->holderNode())
            holder->destroyTree();
    }
}

} // namespace ma::engine::mgfx
