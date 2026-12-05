#pragma once

// Calls from unit E18 (the volumes and the spatial database) into functions
// other units port (local/re/port/PLAN.md 4.7). Each logs once per call site
// and returns a neutral value until its unit lands and replaces the call.

#include "core/Vector.h"
#include "core/X87.h"

#include <cstdint>
#include <string_view>

namespace ma::engine::e18pending {

// MA 0x0001e220 Mem::CreateHeap (unit E01): creates the named accounting heap
// (a path of nested heaps split on '\\') and returns it. The volumes and the
// spatial database create theirs on their first allocation. Returns null.
void* memCreateHeap(std::uint32_t maxBytes, std::string_view path);

// MA 0x00196aa0 (unnamed, unit G09): normalizes v in place (zero when its
// length is at or below 1e-6) and returns the length. Returns 0 and leaves v
// unchanged.
X87 vec2Normalize(Vec2& v);

} // namespace ma::engine::e18pending
