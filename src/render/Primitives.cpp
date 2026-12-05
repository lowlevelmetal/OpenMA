#include "render/Primitives.h"

namespace ma::render {

std::uint32_t primitiveCount(Topology topology, std::uint32_t count) {
    switch (topology) {
    case Topology::TriangleList:
        return count / 3;
    case Topology::TriangleStrip:
    case Topology::TriangleFan:
        return count > 2 ? count - 2 : 0;
    case Topology::LineList:
        return count / 2;
    case Topology::LineStrip:
        return count > 1 ? count - 1 : 0;
    case Topology::PointList:
        return count;
    case Topology::QuadList:
        return count / 4;
    }
    return 0;
}

std::vector<std::uint16_t> quadListPattern(std::uint32_t quads) {
    std::vector<std::uint16_t> out;
    out.reserve(static_cast<std::size_t>(quads) * 6);
    for (std::uint32_t q = 0; q < quads; ++q)
        for (std::uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u})
            out.push_back(static_cast<std::uint16_t>(q * 4 + i));
    return out;
}

} // namespace ma::render
