#pragma once

// Vertex shader declarations (D3DVSD tokens, Xbox) and how a vertex
// program's input registers v0..v15 are fed from the RHI's vertex layout.
//
// The game passes two declarations with its programs (0x00345bdc: v0 FLOAT3,
// v2 FLOAT3, v9 FLOAT2; 0x00345d54: v0 FLOAT3, v1 FLOAT1, v2 D3DCOLOR, all
// stream 0); its other programs are created from FVF codes, whose elements
// go to the D3DVSDE registers (position v0, blend weights v1, normal v2,
// diffuse v3, specular v4, point size v6, texture coordinates v9..v12).
//
// The RHI gives each vertex attribute one of ten fixed input locations
// (render::VertexSemantic); a declared register is given the semantic of its
// D3DVSDE register when that input can hold it, else a free one, and the
// translated program reads the register from there.

#include "render/Types.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ma::xgfx {

struct VertexElement {
    std::uint8_t reg = 0;     // v0..v15
    std::uint32_t type = 0;   // D3DVSDT_*
    std::uint16_t offset = 0; // bytes into the vertex
};

struct VertexDeclaration {
    std::vector<VertexElement> elements; // stream 0
    std::uint16_t stride = 0;
};

// Parses tokens up to D3DVSD_END. Supports one stream (stream 0), FLOAT1-4,
// D3DCOLOR and SKIP; fails for other data types, other streams,
// tessellator, constant or extension tokens, and tokens without an END.
std::optional<VertexDeclaration> parseVertexDeclaration(std::span<const std::uint32_t> tokens,
                                                        std::string* error = nullptr);

// The RHI layout of a program's vertices and where each input register is.
struct InputBinding {
    render::VertexLayout layout;
    // The RHI semantic (input location) holding register n; -1 when the
    // vertex does not provide it (the program reads (0, 0, 0, 1)).
    std::array<std::int8_t, 16> slot{-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};

    bool operator==(const InputBinding& o) const { return slot == o.slot && layout == o.layout; }
};

std::optional<InputBinding> bindDeclaration(const VertexDeclaration& declaration,
                                            std::string* error = nullptr);
// An FVF program's registers (D3DVSDE); nullopt for FVF codes the RHI
// cannot draw.
std::optional<InputBinding> bindFvf(std::uint32_t fvf);

// The GLSL expression (a vec4) that reads RHI semantic `slot` in a vertex
// shader built on the RHI prelude.
const char* inputExpression(render::VertexSemantic slot);

} // namespace ma::xgfx
