#pragma once

// MA 0x001a2d90 (unnamed; OpenMA: UnpackVertex): a helper that sits among
// the AI states (unit G42) by link order but serves the building damage
// code of unit G20 (its callers are MA 0x001a4450 and 0x001a4ae0). It
// copies one packed vertex into the full record: the position always, then
// in the packed order the normal (flag 0x2), a first texture pair (flags
// 0x3000) and a second (flag 0x2000). The words are copied as they are.
// Parity record: docs/parity/G42-ai-states-2.md.

#include "core/Math.h"

#include <cstdint>

namespace ma::game {

struct UnpackedVertex {
    Vec3 position; // +0x00
    Vec3 normal;   // +0x0c
    Vec2 uv0;      // +0x18
    Vec2 uv1;      // +0x20
};

// MA 0x001a2d90: `packed` holds the vertex's floats in the order above.
// Fields the flags leave out are not written.
void unpackVertex(const float* packed, std::uint32_t flags, UnpackedVertex& out);

} // namespace ma::game
