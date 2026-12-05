#pragma once

// The table at 0x0036476c (boot map 13 and open question 6): a hash map of
// 100 buckets (0x30-byte nodes) with a CRC table of its own, 0x41c bytes,
// created on first use. The App clears its map at the start of every frame
// (GameSession::Frame and the front-end loop, with MA 0x00014020).
//
// Everything else the executable does with it is fetch it and drop the
// pointer: about 40 functions call FrameHashTable::Get in pairs around their
// work (the frame's phases, level loading, material and vertex-data loads,
// IniFile), the calls that would have used it being compiled out of the
// retail build. It looks like a profiler's per-frame section table. Nothing
// inserts into it, so what its nodes hold is not known; the port keeps the
// object, its lazy creation and the per-frame clear, and stores nothing.

#include <cstddef>
#include <cstdint>
#include <unordered_map>

namespace ma::engine {

class FrameHashTable {
public:
    // MA 0x00021f40 (named FrameHashTable::Get): the table, created first if
    // there is none.
    static FrameHashTable* get();
    // MA 0x00021eb0 (named FrameHashTable::Create): any table destroyed, a
    // new one made (MA 0x00021e50). True when there is one.
    static bool create();
    // MA 0x00021e20: the table destroyed (MA 0x00021dc0), the pointer
    // cleared.
    static void destroy();

    // The App's per-frame clear of the map (MA 0x00014020 on it).
    void clear() { m_entries.clear(); }
    std::size_t size() const { return m_entries.size(); }

private:
    // The map (hash_map, 100 buckets); its nodes' contents are not known.
    std::unordered_map<std::uint32_t, std::uint32_t> m_entries;
};

} // namespace ma::engine
