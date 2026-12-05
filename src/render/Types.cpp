// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "render/Types.h"

#include <bit>

namespace ma::render {

namespace {

// Packs small fields into a 64-bit key, low bits first.
class KeyPacker {
public:
    void put(std::uint64_t v, int bits) {
        m_key |= (v & ((std::uint64_t{1} << bits) - 1)) << m_shift;
        m_shift += bits;
    }
    std::uint64_t key() const { return m_key; }

private:
    std::uint64_t m_key = 0;
    int m_shift = 0;
};

template <class E>
constexpr std::uint64_t u(E e) {
    return static_cast<std::uint64_t>(e);
}

} // namespace

std::uint64_t SamplerDesc::key() const {
    KeyPacker k;
    k.put(u(filter), 2);
    k.put(u(addressU), 2);
    k.put(u(addressV), 2);
    k.put(u(addressW), 2);
    k.put(u(magFilter), 2);
    k.put(u(minFilter), 2);
    k.put(u(mipFilter), 2);
    k.put(maxAnisotropy, 8);
    k.put(u(border), 2);
    k.put(std::bit_cast<std::uint32_t>(mipLodBias), 32);
    return k.key();
}

PipelineKey PipelineState::key() const {
    KeyPacker k;
    k.put(u(vertexFormat), 1);
    k.put(u(topology), 3);
    k.put(blend.enable, 1);
    if (blend.enable) {
        k.put(u(blend.srcColor), 4);
        k.put(u(blend.dstColor), 4);
        k.put(u(blend.colorOp), 3);
        k.put(u(blend.srcAlpha), 4);
        k.put(u(blend.dstAlpha), 4);
        k.put(u(blend.alphaOp), 3);
    } else {
        k.put(0, 22);
    }
    k.put(colorWriteMask, 4);
    k.put(u(cull), 2);
    k.put(u(frontFace), 1);
    k.put(u(fill), 2);
    k.put(depthTest, 1);
    k.put(depthWrite, 1);
    k.put(u(depthCompare), 3);
    k.put(depthBias, 1); // 44 bits
    KeyPacker s;
    s.put(stencil.enable, 1);
    if (stencil.enable) {
        s.put(stencil.twoSided, 1);
        const StencilFace& back = stencil.twoSided ? stencil.back : stencil.front;
        for (const StencilFace* f : {&stencil.front, &back}) {
            s.put(u(f->fail), 3);
            s.put(u(f->depthFail), 3);
            s.put(u(f->pass), 3);
            s.put(u(f->compare), 3);
        }
    }
    return {k.key(), s.key()};
}

void d3dCull(PipelineState& state, D3DCull cull) {
    // Direct3D's front faces are clockwise, so CCW culls back faces.
    state.frontFace = FrontFace::Clockwise;
    switch (cull) {
    case D3DCull::None: state.cull = CullMode::None; break;
    case D3DCull::CW: state.cull = CullMode::Front; break;
    case D3DCull::CCW: state.cull = CullMode::Back; break;
    }
}

std::uint32_t attribSize(VertexAttribFormat format) {
    switch (format) {
    case VertexAttribFormat::Float1: return 4;
    case VertexAttribFormat::Float2: return 8;
    case VertexAttribFormat::Float3: return 12;
    case VertexAttribFormat::Float4: return 16;
    case VertexAttribFormat::D3DColor: return 4;
    case VertexAttribFormat::UByte4N: return 4;
    }
    return 0;
}

VertexLayout& VertexLayout::add(VertexSemantic semantic, VertexAttribFormat format) {
    if (count < attributes.size()) {
        attributes[count++] = {semantic, format, stride};
        stride = static_cast<std::uint16_t>(stride + attribSize(format));
    }
    return *this;
}

const VertexAttribute* VertexLayout::find(VertexSemantic semantic) const {
    for (std::uint32_t i = 0; i < count; ++i)
        if (attributes[i].semantic == semantic)
            return &attributes[i];
    return nullptr;
}

std::uint32_t VertexLayout::semanticMask() const {
    std::uint32_t mask = 0;
    for (std::uint32_t i = 0; i < count; ++i)
        mask |= 1u << static_cast<std::uint32_t>(attributes[i].semantic);
    return mask;
}

std::uint64_t VertexLayout::hash() const {
    // FNV-1a over the fields that matter.
    std::uint64_t h = 0xcbf29ce484222325ull;
    auto mix = [&h](std::uint64_t v) {
        for (int i = 0; i < 8; ++i) {
            h ^= (v >> (i * 8)) & 0xFF;
            h *= 0x100000001b3ull;
        }
    };
    mix(count | (static_cast<std::uint64_t>(stride) << 8) | (static_cast<std::uint64_t>(pretransformed) << 24));
    for (std::uint32_t i = 0; i < count; ++i)
        mix(u(attributes[i].semantic) | (u(attributes[i].format) << 8) |
            (static_cast<std::uint64_t>(attributes[i].offset) << 16));
    return h;
}

bool VertexLayout::operator==(const VertexLayout& o) const {
    if (count != o.count || stride != o.stride || pretransformed != o.pretransformed)
        return false;
    for (std::uint32_t i = 0; i < count; ++i)
        if (!(attributes[i] == o.attributes[i]))
            return false;
    return true;
}

std::optional<VertexLayout> VertexLayout::fromFvf(std::uint32_t fvf) {
    using F = VertexAttribFormat;
    VertexLayout l;
    const std::uint32_t pos = fvf & Fvf::PositionMask;
    switch (pos) {
    case Fvf::XYZ: l.add(VertexSemantic::Position, F::Float3); break;
    case Fvf::XYZRHW:
        l.add(VertexSemantic::Position, F::Float4);
        l.pretransformed = true;
        break;
    case Fvf::XYZB1:
    case Fvf::XYZB2:
    case Fvf::XYZB3:
    case Fvf::XYZB4: {
        // XYZB1 = 0x006 holds one weight, each next code one more.
        l.add(VertexSemantic::Position, F::Float3);
        const std::uint32_t weights = (pos - Fvf::XYZRHW) / 2;
        l.add(VertexSemantic::BlendWeight, static_cast<F>(u(F::Float1) + weights - 1));
        break;
    }
    default: return std::nullopt; // no position, or XYZB5
    }
    if (fvf & Fvf::Normal)
        l.add(VertexSemantic::Normal, F::Float3);
    if (fvf & Fvf::PSize)
        l.add(VertexSemantic::PointSize, F::Float1);
    if (fvf & Fvf::Diffuse)
        l.add(VertexSemantic::Diffuse, F::D3DColor);
    if (fvf & Fvf::Specular)
        l.add(VertexSemantic::Specular, F::D3DColor);
    const std::uint32_t sets = (fvf & Fvf::TexCountMask) >> Fvf::TexCountShift;
    if (sets > 4)
        return std::nullopt;
    for (std::uint32_t s = 0; s < sets; ++s) {
        static constexpr F kSizes[4] = {F::Float2, F::Float3, F::Float4, F::Float1};
        const std::uint32_t code = (fvf >> (16 + s * 2)) & 3u;
        l.add(static_cast<VertexSemantic>(u(VertexSemantic::TexCoord0) + s), kSizes[code]);
    }
    return l;
}

} // namespace ma::render
