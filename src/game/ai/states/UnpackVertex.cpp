#include "game/ai/states/UnpackVertex.h"

namespace ma::game {

// MA 0x001a2d90 (unnamed; OpenMA: UnpackVertex)
void unpackVertex(const float* packed, std::uint32_t flags, UnpackedVertex& out) {
    out.position = Vec3{packed[0], packed[1], packed[2]};
    const float* next = packed + 3;
    if ((flags & 0x2u) != 0) {
        out.normal = Vec3{next[0], next[1], next[2]};
        next += 3;
    }
    if ((flags & 0x3000u) != 0) {
        out.uv0 = Vec2{next[0], next[1]};
        next += 2;
    }
    if ((flags & 0x2000u) != 0)
        out.uv1 = Vec2{next[0], next[1]};
}

} // namespace ma::game
