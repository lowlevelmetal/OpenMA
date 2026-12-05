#pragma once

// Vertex and index data (GraphRend\Geometry): the .geomVert and .geomFace
// files every .mesh names. Retail files are ChunkIO files; the engine falls
// back to a text form ([vertex info] / [face info]) when the file is not one,
// which no retail file uses. Format notes: docs/formats/geometry.md.
//
// .geomVert: top chunk 'VERS' with 'info' (36 bytes: u32 version, which must
// be 3, u32 vertex count, u32 vertex flags, f32 bbox min[3], f32 bbox max[3])
// and 'data' (count * stride bytes, the vertices interleaved in D3D FVF
// order). .geomFace: top chunk 'INDX' with 'vidx' (u8 version, which must be
// 1), 'nidx' (u32 index count) and 'data' (count u16 indices, a triangle
// list).

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ma::fmt {

// The engine's vertex flags (VertexData+0x20; the names are the strings
// ParseFVFFlagsString looks for).
namespace fvf {
inline constexpr std::uint32_t kPoint = 0x1;     // FVF_POINT: float3 position
inline constexpr std::uint32_t kNormal = 0x2;    // FVF_NORMAL: float3
inline constexpr std::uint32_t kPointSize = 0x4; // FVF_POINTSIZE: float (no D3D FVF bit)
inline constexpr std::uint32_t kDiffuse = 0x8;   // FVF_DIFFUSE: D3DCOLOR
inline constexpr std::uint32_t kSpecular = 0x10; // FVF_SPECULAR: D3DCOLOR
inline constexpr std::uint32_t kRhw = 0x20;      // FVF_RHW: float (XYZRHW)
inline constexpr std::uint32_t kUv1 = 0x1000;    // FVF_UV1: one float2 set
inline constexpr std::uint32_t kUv2 = 0x2000;    // FVF_UV2: two sets
inline constexpr std::uint32_t kUv3 = 0x4000;    // FVF_UV3: three sets
inline constexpr std::uint32_t kUv4 = 0x8000;    // FVF_UV4: four sets
} // namespace fvf

// MA 0x40380 VertexData::GetStride: 12 position, 12 normal, 4 diffuse,
// 4 specular, 4 rhw, n * 8 for each FVF_UVn flag (so UV1|UV2 adds 24), and 4
// point size.
std::uint32_t vertexStride(std::uint32_t flags);

// MA 0x33b80 ParseFVFFlagsString: each FVF_* name found anywhere in the text
// sets its flag (strstr, so "FVF_UV1" also matches inside "FVF_UV10").
std::uint32_t parseFvfFlags(std::string_view text);

// MA 0x33b20 FVFFlagsToD3DFVF: the D3DFVF the engine creates its buffers
// with (XYZ 0x2 or XYZRHW 0x4, NORMAL 0x10, DIFFUSE 0x40, SPECULAR 0x80,
// TEX1..TEX4 or-ed together from the UVn flags; FVF_POINTSIZE has none).
std::uint32_t d3dFvf(std::uint32_t flags);

// OpenMA: "FVF_POINT | FVF_NORMAL | FVF_UV1" for tools and messages.
std::string fvfFlagsName(std::uint32_t flags);

// Where each attribute starts inside a vertex, in D3D FVF order (position,
// rhw, normal, point size, diffuse, specular, texture sets); -1 when absent.
// Inferred from the D3D FVF the buffers are created with; the retail files
// only use position, normal and one or two texture sets.
struct VertexLayout {
    int position = -1;
    int rhw = -1;
    int normal = -1;
    int pointSize = -1;
    int diffuse = -1;
    int specular = -1;
    std::array<int, 10> uv{-1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
    int uvSets = 0;
    std::uint32_t stride = 0;
};
VertexLayout vertexLayout(std::uint32_t flags);

struct VertexData {
    std::uint32_t version = 0; // 'info' +0x00, 3
    std::uint32_t count = 0;   // +0x04
    std::uint32_t flags = 0;   // +0x08, the fvf:: flags
    std::array<float, 3> boundsMin{};
    std::array<float, 3> boundsMax{};
    std::uint32_t stride = 0;     // vertexStride(flags)
    std::vector<std::byte> bytes; // count * stride

    VertexLayout layout() const { return vertexLayout(flags); }
    // One float of vertex `i` at byte offset `offset` (OpenMA convenience).
    float floatAt(std::uint32_t i, int offset) const;
};

// MA 0x40a7c VertexData::LoadFile (the binary branch) and 0x40800
// VertexData::LoadBinary: 'VERS', then 'info' found from the first child and
// version 3, then 'data' found after it. The original copies the whole 'data'
// payload into a buffer of count * stride bytes; OpenMA rejects a payload of
// any other size instead of overrunning or leaving the buffer half filled.
std::optional<VertexData> readGeomVert(std::span<const std::byte> file, std::string* error = nullptr);

struct IndexData {
    std::uint8_t version = 0; // 'vidx', 1
    std::uint32_t count = 0;  // 'nidx'
    std::vector<std::uint16_t> indices;
};

// MA 0x41080 IndexData::LoadFile (binary branch) and 0x40cb0
// IndexData::LoadBinary: 'INDX', 'vidx' (u8, must be 1) from the first child,
// then 'nidx' and 'data' each found after the previous one. As for vertices, a
// 'data' payload other than count * 2 bytes is rejected.
std::optional<IndexData> readGeomFace(std::span<const std::byte> file, std::string* error = nullptr);

} // namespace ma::fmt
