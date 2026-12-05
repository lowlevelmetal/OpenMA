#include "fmt/Geometry.h"

#include "core/File.h"
#include "fmt/ChunkIO.h"

#include <cstring>
#include <format>
#include <utility>

namespace ma::fmt {
namespace {

bool fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
    return false;
}

constexpr std::size_t kInfoBytes = 36;

} // namespace

// MA 0x40380 VertexData::GetStride
std::uint32_t vertexStride(std::uint32_t flags) {
    std::uint32_t stride = 0;
    if (flags & fvf::kPoint)
        stride = 12;
    if (flags & fvf::kNormal)
        stride += 12;
    if (flags & fvf::kDiffuse)
        stride += 4;
    if (flags & fvf::kSpecular)
        stride += 4;
    if (flags & fvf::kRhw)
        stride += 4;
    if (flags & fvf::kUv1)
        stride += 8;
    if (flags & fvf::kUv2)
        stride += 16;
    if (flags & fvf::kUv3)
        stride += 24;
    if (flags & fvf::kUv4)
        stride += 32;
    if (flags & fvf::kPointSize)
        stride += 4;
    return stride;
}

// MA 0x33b80 ParseFVFFlagsString
std::uint32_t parseFvfFlags(std::string_view text) {
    const auto has = [&](std::string_view name) { return text.find(name) != std::string_view::npos; };
    std::uint32_t flags = has("FVF_POINT") ? fvf::kPoint : 0;
    if (has("FVF_NORMAL"))
        flags |= fvf::kNormal;
    if (has("FVF_DIFFUSE"))
        flags |= fvf::kDiffuse;
    if (has("FVF_SPECULAR"))
        flags |= fvf::kSpecular;
    if (has("FVF_RHW"))
        flags |= fvf::kRhw;
    if (has("FVF_UV1"))
        flags |= fvf::kUv1;
    if (has("FVF_UV2"))
        flags |= fvf::kUv2;
    if (has("FVF_UV3"))
        flags |= fvf::kUv3;
    if (has("FVF_UV4"))
        flags |= fvf::kUv4;
    if (has("FVF_POINTSIZE"))
        flags |= fvf::kPointSize;
    return flags;
}

// MA 0x33b20 FVFFlagsToD3DFVF
std::uint32_t d3dFvf(std::uint32_t flags) {
    std::uint32_t out = 0;
    if (flags & fvf::kPoint)
        out = 0x2; // D3DFVF_XYZ
    if (flags & fvf::kNormal)
        out |= 0x10;
    if (flags & fvf::kDiffuse)
        out |= 0x40;
    if (flags & fvf::kSpecular)
        out |= 0x80;
    if (flags & fvf::kRhw)
        out = (out & ~0x2u) | 0x4; // D3DFVF_XYZRHW
    if (flags & fvf::kUv1)
        out |= 0x100;
    if (flags & fvf::kUv2)
        out |= 0x200;
    if (flags & fvf::kUv3)
        out |= 0x300;
    if (flags & fvf::kUv4)
        out |= 0x400;
    return out;
}

std::string fvfFlagsName(std::uint32_t flags) {
    static constexpr std::pair<std::uint32_t, std::string_view> kNames[] = {
        {fvf::kPoint, "FVF_POINT"},     {fvf::kNormal, "FVF_NORMAL"},     {fvf::kPointSize, "FVF_POINTSIZE"},
        {fvf::kDiffuse, "FVF_DIFFUSE"}, {fvf::kSpecular, "FVF_SPECULAR"}, {fvf::kRhw, "FVF_RHW"},
        {fvf::kUv1, "FVF_UV1"},         {fvf::kUv2, "FVF_UV2"},           {fvf::kUv3, "FVF_UV3"},
        {fvf::kUv4, "FVF_UV4"},
    };
    std::string out;
    std::uint32_t rest = flags;
    for (const auto& [bit, name] : kNames) {
        if (!(flags & bit))
            continue;
        if (!out.empty())
            out += " | ";
        out += name;
        rest &= ~bit;
    }
    if (rest)
        out += std::format("{}{:#x}", out.empty() ? "" : " | ", rest);
    return out.empty() ? "0" : out;
}

VertexLayout vertexLayout(std::uint32_t flags) {
    VertexLayout l;
    int at = 0;
    if (flags & fvf::kPoint) {
        l.position = at;
        at += 12;
    }
    if (flags & fvf::kRhw) {
        l.rhw = at;
        at += 4;
    }
    if (flags & fvf::kNormal) {
        l.normal = at;
        at += 12;
    }
    if (flags & fvf::kPointSize) {
        l.pointSize = at;
        at += 4;
    }
    if (flags & fvf::kDiffuse) {
        l.diffuse = at;
        at += 4;
    }
    if (flags & fvf::kSpecular) {
        l.specular = at;
        at += 4;
    }
    const int sets = ((flags & fvf::kUv1) ? 1 : 0) + ((flags & fvf::kUv2) ? 2 : 0) +
                     ((flags & fvf::kUv3) ? 3 : 0) + ((flags & fvf::kUv4) ? 4 : 0);
    for (int i = 0; i < sets; ++i) {
        l.uv[static_cast<std::size_t>(i)] = at;
        at += 8;
    }
    l.uvSets = sets;
    l.stride = static_cast<std::uint32_t>(at);
    return l;
}

float VertexData::floatAt(std::uint32_t i, int offset) const {
    const std::size_t at = std::size_t{i} * stride + static_cast<std::size_t>(offset);
    if (offset < 0 || at + 4 > bytes.size())
        return 0.0f;
    return loadLE<float>(bytes.data() + at);
}

// MA 0x40a7c VertexData::LoadFile, binary branch: MA 0x40800 VertexData::LoadBinary
std::optional<VertexData> readGeomVert(std::span<const std::byte> file, std::string* error) {
    ChunkReader reader;
    if (!reader.open(file, error))
        return std::nullopt;
    if (!reader.openChunk(fourcc("VERS"))) {
        fail(error, "geomVert: no 'VERS' chunk");
        return std::nullopt;
    }
    if (!reader.findChunk(fourcc("info"), true)) {
        fail(error, "geomVert: no 'info' chunk");
        return std::nullopt;
    }
    const auto info = reader.chunkData();
    if (!info || info->size() < kInfoBytes) {
        fail(error, "geomVert: 'info' shorter than 36 bytes");
        return std::nullopt;
    }
    VertexData v;
    const std::byte* p = info->data();
    v.version = loadLE<std::uint32_t>(p);
    v.count = loadLE<std::uint32_t>(p + 4);
    v.flags = loadLE<std::uint32_t>(p + 8);
    for (std::size_t k = 0; k < 3; ++k) {
        v.boundsMin[k] = loadLE<float>(p + 12 + 4 * k);
        v.boundsMax[k] = loadLE<float>(p + 24 + 4 * k);
    }
    if (v.version != 3) {
        fail(error, std::format("geomVert: version {} (the engine reads 3)", v.version));
        return std::nullopt;
    }
    if (!reader.findChunk(fourcc("data"), false)) {
        fail(error, "geomVert: no 'data' chunk after 'info'");
        return std::nullopt;
    }
    // MA 0x40790 VertexData::Create: the buffer is count * GetStride bytes.
    v.stride = vertexStride(v.flags);
    const auto data = reader.chunkData();
    const std::uint64_t expected = std::uint64_t{v.count} * v.stride;
    if (!data || data->size() != expected) {
        fail(error, std::format("geomVert: 'data' holds {} bytes, {} vertices of {} need {}",
                                data ? data->size() : 0, v.count, v.stride, expected));
        return std::nullopt;
    }
    v.bytes.assign(data->begin(), data->end());
    return v;
}

// MA 0x41080 IndexData::LoadFile, binary branch: MA 0x40cb0 IndexData::LoadBinary
std::optional<IndexData> readGeomFace(std::span<const std::byte> file, std::string* error) {
    ChunkReader reader;
    if (!reader.open(file, error))
        return std::nullopt;
    if (!reader.openChunk(fourcc("INDX"))) {
        fail(error, "geomFace: no 'INDX' chunk");
        return std::nullopt;
    }
    IndexData d;
    if (!reader.findChunk(fourcc("vidx"), true) || !reader.readValue(d.version)) {
        fail(error, "geomFace: no 'vidx' chunk");
        return std::nullopt;
    }
    if (d.version != 1) {
        fail(error, std::format("geomFace: version {} (the engine reads 1)", d.version));
        return std::nullopt;
    }
    const auto nidx = reader.findChunk(fourcc("nidx"), false) ? reader.chunkData() : std::nullopt;
    if (!nidx || nidx->size() < 4) {
        fail(error, "geomFace: no 'nidx' chunk after 'vidx'");
        return std::nullopt;
    }
    d.count = loadLE<std::uint32_t>(nidx->data());
    if (!reader.findChunk(fourcc("data"), false)) {
        fail(error, "geomFace: no 'data' chunk after 'nidx'");
        return std::nullopt;
    }
    // MA 0x40bd0 IndexData::Create: an index buffer of count * 2 bytes.
    const auto data = reader.chunkData();
    const std::uint64_t expected = std::uint64_t{d.count} * 2;
    if (!data || data->size() != expected) {
        fail(error, std::format("geomFace: 'data' holds {} bytes, {} indices need {}",
                                data ? data->size() : 0, d.count, expected));
        return std::nullopt;
    }
    d.indices.resize(d.count);
    for (std::uint32_t i = 0; i < d.count; ++i)
        d.indices[i] = loadLE<std::uint16_t>(data->data() + std::size_t{i} * 2);
    return d;
}

} // namespace ma::fmt
