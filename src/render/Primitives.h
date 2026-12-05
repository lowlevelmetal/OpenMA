#pragma once

// Primitive helpers shared by both backends: quad list conversion and
// primitive counts.

#include "render/Types.h"

#include <cstdint>
#include <span>
#include <vector>

namespace ma::render {

// Primitives drawn by `count` vertices or indices of `topology`.
std::uint32_t primitiveCount(Topology topology, std::uint32_t count);

// Triangle-list indices for `quads` consecutive quads of a non-indexed quad
// list starting at vertex 0: 4q + {0, 1, 2, 0, 2, 3}.
std::vector<std::uint16_t> quadListPattern(std::uint32_t quads);
inline constexpr std::uint32_t kQuadPatternQuads = 16384; // 65536 vertices, the 16-bit limit

// Converts quad-list indices (4 per quad; a trailing partial quad is
// dropped) to triangle-list indices.
template <class T>
std::vector<T> expandQuadIndices(std::span<const T> quads) {
    std::vector<T> out;
    out.reserve(quads.size() / 4 * 6);
    for (std::size_t q = 0; q + 4 <= quads.size(); q += 4)
        for (std::size_t i : {0, 1, 2, 0, 2, 3})
            out.push_back(quads[q + i]);
    return out;
}

} // namespace ma::render
