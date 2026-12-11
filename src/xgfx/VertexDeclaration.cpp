#include "xgfx/VertexDeclaration.h"

#include "xgfx/XboxD3D.h"

#include <algorithm>
#include <format>

namespace ma::xgfx {

namespace {

using render::VertexAttribFormat;
using render::VertexSemantic;

bool fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
    return false;
}

// Components an input location holds (the prelude's maIn* types).
int capacity(VertexSemantic s) {
    switch (s) {
    case VertexSemantic::Normal:
        return 3;
    case VertexSemantic::PointSize:
        return 1;
    default:
        return 4;
    }
}

// The semantic matching a D3DVSDE register, if it has one.
std::optional<VertexSemantic> standardSemantic(std::uint32_t reg) {
    switch (reg) {
    case D3DVSDE_POSITION:
        return VertexSemantic::Position;
    case D3DVSDE_BLENDWEIGHT:
        return VertexSemantic::BlendWeight;
    case D3DVSDE_NORMAL:
        return VertexSemantic::Normal;
    case D3DVSDE_DIFFUSE:
        return VertexSemantic::Diffuse;
    case D3DVSDE_SPECULAR:
        return VertexSemantic::Specular;
    case D3DVSDE_POINTSIZE:
        return VertexSemantic::PointSize;
    case D3DVSDE_TEXCOORD0:
        return VertexSemantic::TexCoord0;
    case D3DVSDE_TEXCOORD0 + 1:
        return VertexSemantic::TexCoord1;
    case D3DVSDE_TEXCOORD0 + 2:
        return VertexSemantic::TexCoord2;
    case D3DVSDE_TEXCOORD0 + 3:
        return VertexSemantic::TexCoord3;
    default:
        return std::nullopt;
    }
}

struct TypeInfo {
    VertexAttribFormat format;
    int components;
    std::uint16_t bytes;
};

std::optional<TypeInfo> typeInfo(std::uint32_t type) {
    switch (type) {
    case D3DVSDT_FLOAT1:
        return TypeInfo{VertexAttribFormat::Float1, 1, 4};
    case D3DVSDT_FLOAT2:
        return TypeInfo{VertexAttribFormat::Float2, 2, 8};
    case D3DVSDT_FLOAT3:
        return TypeInfo{VertexAttribFormat::Float3, 3, 12};
    case D3DVSDT_FLOAT4:
        return TypeInfo{VertexAttribFormat::Float4, 4, 16};
    case D3DVSDT_D3DCOLOR:
        return TypeInfo{VertexAttribFormat::D3DColor, 4, 4};
    default:
        return std::nullopt;
    }
}

} // namespace

std::optional<VertexDeclaration> parseVertexDeclaration(std::span<const std::uint32_t> tokens,
                                                        std::string* error) {
    VertexDeclaration d;
    bool streamSeen = false;
    for (std::uint32_t t : tokens) {
        if (t == D3DVSD_END)
            return d;
        const std::uint32_t kind = t >> 29;
        switch (kind) {
        case D3DVSD_TOKEN_NOP:
            break;
        case D3DVSD_TOKEN_STREAM:
            if ((t & 0xF) != 0 || streamSeen) {
                fail(error, std::format("declaration uses stream {} (only stream 0 is supported)", t & 0xF));
                return std::nullopt;
            }
            streamSeen = true;
            break;
        case D3DVSD_TOKEN_STREAMDATA: {
            if (t & 0x10000000) { // SKIP: dwords of vertex data no register reads
                d.stride = static_cast<std::uint16_t>(d.stride + ((t >> 16) & 0xF) * 4);
                break;
            }
            const std::uint32_t reg = t & 0x1F;
            const std::uint32_t type = (t >> 16) & 0xFF;
            const auto info = typeInfo(type);
            if (reg >= 16 || !info) {
                fail(error, std::format("declaration token 0x{:08x}: register {} type 0x{:02x} not supported",
                                        t, reg, type));
                return std::nullopt;
            }
            d.elements.push_back({static_cast<std::uint8_t>(reg), type, d.stride});
            d.stride = static_cast<std::uint16_t>(d.stride + info->bytes);
            break;
        }
        default:
            fail(error, std::format("declaration token 0x{:08x} not supported", t));
            return std::nullopt;
        }
    }
    fail(error, "declaration without D3DVSD_END");
    return std::nullopt;
}

std::optional<InputBinding> bindDeclaration(const VertexDeclaration& d, std::string* error) {
    InputBinding b;
    std::array<bool, render::kVertexSemanticCount> used{};
    b.layout.count = 0;
    b.layout.stride = d.stride;
    for (const VertexElement& e : d.elements) {
        const auto info = typeInfo(e.type);
        if (!info || b.slot[e.reg] >= 0) {
            fail(error, std::format("v{} declared twice or with an unsupported type", e.reg));
            return std::nullopt;
        }
        std::optional<VertexSemantic> slot;
        if (auto s = standardSemantic(e.reg);
            s && !used[static_cast<std::size_t>(*s)] && capacity(*s) >= info->components)
            slot = s;
        // Otherwise the first free input that holds it: the vec4 inputs
        // first, then the normal (3) and point size (1).
        static constexpr VertexSemantic kOrder[] = {VertexSemantic::Position,  VertexSemantic::BlendWeight,
                                                    VertexSemantic::Diffuse,   VertexSemantic::Specular,
                                                    VertexSemantic::TexCoord0, VertexSemantic::TexCoord1,
                                                    VertexSemantic::TexCoord2, VertexSemantic::TexCoord3,
                                                    VertexSemantic::Normal,    VertexSemantic::PointSize};
        for (VertexSemantic s : kOrder) {
            if (slot)
                break;
            if (!used[static_cast<std::size_t>(s)] && capacity(s) >= info->components)
                slot = s;
        }
        if (!slot) {
            fail(error, "declaration needs more inputs than the RHI has");
            return std::nullopt;
        }
        used[static_cast<std::size_t>(*slot)] = true;
        b.slot[e.reg] = static_cast<std::int8_t>(*slot);
        b.layout.attributes[b.layout.count++] = {*slot, info->format, e.offset};
    }
    return b;
}

std::optional<InputBinding> bindFvf(std::uint32_t fvf) {
    const auto layout = render::VertexLayout::fromFvf(fvf);
    if (!layout || layout->pretransformed)
        return std::nullopt;
    InputBinding b;
    b.layout = *layout;
    for (std::uint32_t reg = 0; reg < 16; ++reg)
        if (auto s = standardSemantic(reg); s && layout->find(*s))
            b.slot[reg] = static_cast<std::int8_t>(*s);
    return b;
}

const char* inputExpression(render::VertexSemantic slot) {
    switch (slot) {
    case VertexSemantic::Position:
        return "maInPosition";
    case VertexSemantic::BlendWeight:
        return "maInBlendWeight";
    case VertexSemantic::Normal:
        return "vec4(maInNormal, 1.0)";
    case VertexSemantic::PointSize:
        return "vec4(maInPointSize, 0.0, 0.0, 1.0)";
    case VertexSemantic::Diffuse:
        return "maInDiffuse";
    case VertexSemantic::Specular:
        return "maInSpecular";
    case VertexSemantic::TexCoord0:
        return "maInTexCoord0";
    case VertexSemantic::TexCoord1:
        return "maInTexCoord1";
    case VertexSemantic::TexCoord2:
        return "maInTexCoord2";
    case VertexSemantic::TexCoord3:
        return "maInTexCoord3";
    }
    return "vec4(0.0, 0.0, 0.0, 1.0)";
}

StreamFit streamFit(std::uint64_t hi, std::uint32_t stride, std::uint64_t vertexBytes, std::uint64_t size) {
    // The vertices' own bytes: each vertex to the stride, or to the shader's
    // width when that is narrower (a buffer may end with the last vertex's
    // last element).
    if (hi * stride + std::min<std::uint64_t>(stride, vertexBytes) > size)
        return StreamFit::VerticesPastEnd;
    return hi * stride + vertexBytes > size ? StreamFit::TailPastEnd : StreamFit::Inside;
}

} // namespace ma::xgfx
