#pragma once

// Calls into original functions that OpenMA has not ported yet.
//
// The game is ported unit by unit (local/re/port/PLAN.md 4.7). A unit that
// calls a function another unit owns, before that unit has landed, calls a
// stub instead: one function per target, named after it, in the calling
// unit's <UnitId>Pending.cpp, whose body is
//
//     MA_PENDING(0x000f3990, "MAMech::Update");
//     return {}; // the neutral value: 0, false, nullptr or the unchanged input
//
// The first time a call site runs it logs "pending: 0x000f3990
// MAMech::Update" as a warning; later calls are silent. When the owning unit
// lands, its port replaces every stub found by searching the tree for
// "MA_PENDING(0x<its address>" with the real call, and deletes the stub.
// Write the address as 0x followed by eight hex digits, as citations are, so
// that the search finds it.

#include <atomic>
#include <cstdint>
#include <string_view>
#include <vector>

namespace ma::pending {

// Logs the call (log::warn) and remembers the address. MA_PENDING calls it
// once per call site.
void report(std::uint32_t address, std::string_view name);

// The addresses reported so far, each once, in the order first reported.
std::vector<std::uint32_t> reported();
bool wasReported(std::uint32_t address);

} // namespace ma::pending

#define MA_PENDING(address, name)                                                                            \
    do {                                                                                                     \
        static std::atomic<bool> maPendingReported{false};                                                   \
        if (!maPendingReported.exchange(true, std::memory_order_relaxed))                                    \
            ::ma::pending::report((address), (name));                                                        \
    } while (false)
