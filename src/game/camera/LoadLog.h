#pragma once

// The load log (the singleton 0x00352484, 0x160 bytes, made by MA 0x00011890
// MissionTextFile::Get; unit G15 by its address, though it has nothing to do
// with the cameras): during a level load the App opens it, the loading
// screen records each entity that fails to initialise (MA 0x000de1e0, unit
// G17's), and with the -showiniterrors option World::ShowEntityInitErrors
// (MA 0x000ddca0) lists the records before the App closes it.
//
// It starts with a StreamIO (+0x00), apparently for a log file; retail never
// opens it (Open ignores its path), so the error screen's "See file %s"
// names the stream's empty name.

#include "game/world/World.h"
#include "vfs/StreamIO.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ma::game {

class LoadLog {
public:
    // MA 0x000ddc10 (unnamed; OpenMA: LoadLog::LoadLog): the stream
    // (StreamIO::StreamIO), no records, not open, +0x158 and +0x15c 20. (MA
    // 0x000dd930, which clears the singleton, is the constructor's unwinding
    // action, reached only by an exception.)
    LoadLog();
    LoadLog(const LoadLog&) = delete;
    LoadLog& operator=(const LoadLog&) = delete;

    // MA 0x000dd910 (unnamed; OpenMA: Open(path)): open. The path is not
    // used. Answers true.
    bool open(std::string_view path);
    // MA 0x000dd9f0 (unnamed; OpenMA: Close): when open, every record freed
    // and the records emptied, not open (true); false when it was not open.
    bool close();

    bool isOpen() const { return m_open; }
    // MA 0x000de1e0 (unnamed; OpenMA: LoadLog::Record(entity); in unit G17's
    // range, ported at the wave-4 merge): an entity that did not activate
    // recorded: its type name (slot 4), its description (MA 0x0006d9a0),
    // its template id (MA 0x0006d530) and its UID (+0x28), appended.
    void record(const engine::MoeEntity& entity);
    // +0x148: the records MA 0x000de1e0 appends (16 bytes each).
    std::vector<EntityInitError>& records() { return m_records; }
    const std::vector<EntityInitError>& records() const { return m_records; }
    // The stream's name (+0x1c), what the error screen names as the file.
    const std::string& fileName() const { return m_stream.name(); }
    std::uint32_t unknown158() const { return m_unknown158; }
    std::uint32_t unknown15c() const { return m_unknown15c; }

private:
    vfs::StreamIO m_stream;                 // +0x000
    std::vector<EntityInitError> m_records; // +0x148
    bool m_open = false;                    // +0x154
    std::uint32_t m_unknown158 = 20;        // +0x158 (no reader found)
    std::uint32_t m_unknown15c = 20;        // +0x15c (no reader found)
};

} // namespace ma::game
