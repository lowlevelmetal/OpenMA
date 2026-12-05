// Unit E18's calls into functions other units port, as MA_PENDING stubs
// (core/Pending.h, local/re/port/PLAN.md 4.7).
#include "engine/spatial/E18Pending.h"

#include "core/Pending.h"

namespace ma::engine::e18pending {

void* memCreateHeap(std::uint32_t maxBytes, std::string_view path) {
    MA_PENDING(0x0001e220, "Mem::CreateHeap");
    (void)maxBytes;
    (void)path;
    return nullptr;
}

X87 vec2Normalize(Vec2& v) {
    MA_PENDING(0x00196aa0, "Vector2::Normalize");
    (void)v;
    return 0.0;
}

} // namespace ma::engine::e18pending
