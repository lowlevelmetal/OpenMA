// The backend-independent part of the Device: quad list conversion.
#include "render/Device.h"

#include "core/Log.h"
#include "render/Primitives.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace ma::render {

bool debugForceCpuBlockDecode() {
    const char* v = std::getenv("OPENMA_DEBUG_NO_BC");
    return v && *v && *v != '0';
}

void Device::noteIndexData(std::uint32_t bufferId, std::size_t offset, std::span<const std::byte> data) {
    std::vector<std::byte>& shadow = m_indexShadow[bufferId];
    if (shadow.size() < offset + data.size())
        shadow.resize(offset + data.size());
    std::memcpy(shadow.data() + offset, data.data(), data.size());
}

void Device::forgetIndexData(std::uint32_t bufferId) {
    m_indexShadow.erase(bufferId);
}

void Device::draw(const DrawCall& call) {
    if (call.state.topology != Topology::QuadList) {
        submit(call);
        return;
    }
    // The Xbox draws quads natively; both APIs get two triangles per quad.
    const std::uint32_t quads = call.count / 4;
    if (quads == 0)
        return;
    DrawCall c = call;
    c.state.topology = Topology::TriangleList;
    if (call.indices) {
        const std::size_t indexBytes = call.indexType == IndexType::U16 ? 2 : 4;
        const std::size_t begin = call.indices.offset + static_cast<std::size_t>(call.first) * indexBytes;
        const std::size_t bytes = static_cast<std::size_t>(quads) * 4 * indexBytes;
        const auto it = m_indexShadow.find(call.indices.buffer.id);
        if (it == m_indexShadow.end() || begin + bytes > it->second.size()) {
            log::warn("render: indexed quad list outside its index data; not drawn");
            return;
        }
        const std::byte* src = it->second.data() + begin;
        if (call.indexType == IndexType::U16) {
            std::vector<std::uint16_t> in(static_cast<std::size_t>(quads) * 4);
            std::memcpy(in.data(), src, bytes);
            const auto out = expandQuadIndices<std::uint16_t>(in);
            c.indices = uploadTransient(BufferKind::Index, std::span<const std::uint16_t>(out));
        } else {
            std::vector<std::uint32_t> in(static_cast<std::size_t>(quads) * 4);
            std::memcpy(in.data(), src, bytes);
            const auto out = expandQuadIndices<std::uint32_t>(in);
            c.indices = uploadTransient(BufferKind::Index, std::span<const std::uint32_t>(out));
        }
        if (!c.indices)
            return;
        c.first = 0;
        c.count = quads * 6;
        submit(c);
        return;
    }
    if (!m_quadPattern) {
        const std::vector<std::uint16_t> pattern = quadListPattern(kQuadPatternQuads);
        m_quadPattern =
            createBuffer(BufferKind::Index, pattern.size() * sizeof(std::uint16_t), pattern.data());
        if (!m_quadPattern)
            return;
    }
    c.indices = {m_quadPattern, 0};
    c.indexType = IndexType::U16;
    c.first = 0;
    for (std::uint32_t q0 = 0; q0 < quads; q0 += kQuadPatternQuads) {
        const std::uint32_t n = std::min(kQuadPatternQuads, quads - q0);
        c.count = n * 6;
        c.baseVertex = static_cast<std::int32_t>(call.first + q0 * 4);
        submit(c);
    }
}

} // namespace ma::render
