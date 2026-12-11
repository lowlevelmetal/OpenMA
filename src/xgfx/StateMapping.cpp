#include "xgfx/StateMapping.h"

#include <algorithm>
#include <cmath>

namespace ma::xgfx {

using namespace render;

CompareOp compareOp(std::uint32_t d3dcmp) {
    if (d3dcmp < D3DCMP_NEVER || d3dcmp > D3DCMP_ALWAYS)
        return CompareOp::Always;
    return static_cast<CompareOp>(d3dcmp - D3DCMP_NEVER);
}

BlendFactor blendFactor(std::uint32_t b) {
    switch (b) {
    case D3DBLEND_ZERO:
        return BlendFactor::Zero;
    case D3DBLEND_ONE:
        return BlendFactor::One;
    case D3DBLEND_SRCCOLOR:
        return BlendFactor::SrcColor;
    case D3DBLEND_INVSRCCOLOR:
        return BlendFactor::InvSrcColor;
    case D3DBLEND_SRCALPHA:
        return BlendFactor::SrcAlpha;
    case D3DBLEND_INVSRCALPHA:
        return BlendFactor::InvSrcAlpha;
    case D3DBLEND_DESTALPHA:
        return BlendFactor::DestAlpha;
    case D3DBLEND_INVDESTALPHA:
        return BlendFactor::InvDestAlpha;
    case D3DBLEND_DESTCOLOR:
        return BlendFactor::DestColor;
    case D3DBLEND_INVDESTCOLOR:
        return BlendFactor::InvDestColor;
    case D3DBLEND_SRCALPHASAT:
        return BlendFactor::SrcAlphaSat;
    case D3DBLEND_CONSTANTCOLOR:
        return BlendFactor::ConstantColor;
    case D3DBLEND_INVCONSTANTCOLOR:
        return BlendFactor::InvConstantColor;
    case D3DBLEND_CONSTANTALPHA:
        return BlendFactor::ConstantAlpha;
    case D3DBLEND_INVCONSTANTALPHA:
        return BlendFactor::InvConstantAlpha;
    default:
        return BlendFactor::One;
    }
}

BlendOp blendOp(std::uint32_t op) {
    switch (op) {
    case D3DBLENDOP_SUBTRACT:
        return BlendOp::Subtract;
    case D3DBLENDOP_REVSUBTRACT:
        return BlendOp::RevSubtract;
    case D3DBLENDOP_MIN:
        return BlendOp::Min;
    case D3DBLENDOP_MAX:
        return BlendOp::Max;
    default:
        return BlendOp::Add;
    }
}

StencilOp stencilOp(std::uint32_t op) {
    switch (op) {
    case D3DSTENCILOP_ZERO:
        return StencilOp::Zero;
    case D3DSTENCILOP_REPLACE:
        return StencilOp::Replace;
    case D3DSTENCILOP_INCRSAT:
        return StencilOp::IncrementClamp;
    case D3DSTENCILOP_DECRSAT:
        return StencilOp::DecrementClamp;
    case D3DSTENCILOP_INVERT:
        return StencilOp::Invert;
    case D3DSTENCILOP_INCR:
        return StencilOp::IncrementWrap;
    case D3DSTENCILOP_DECR:
        return StencilOp::DecrementWrap;
    default:
        return StencilOp::Keep;
    }
}

Vec4 colorToVec4(D3DCOLOR c) {
    return {static_cast<float>((c >> 16) & 0xFF) / 255.0f, static_cast<float>((c >> 8) & 0xFF) / 255.0f,
            static_cast<float>(c & 0xFF) / 255.0f, static_cast<float>(c >> 24) / 255.0f};
}

D3DCOLOR pixelShaderConstantColor(const float* rgba) {
    auto u8 = [](float v) {
        float x = v < 1.0f ? v : 1.0f; // the limit to 1 comes first: a NaN becomes 1
        x = x > 0.0f ? x : 0.0f;
        return static_cast<std::uint32_t>(std::nearbyint(x * 255.0f));
    };
    return D3DCOLOR_ARGB(u8(rgba[3]), u8(rgba[0]), u8(rgba[1]), u8(rgba[2]));
}

PipelineState pipelineState(std::span<const std::uint32_t> rs, bool hasDepth) {
    PipelineState s;
    if (rs[D3DRS_ALPHABLENDENABLE])
        s.blend = BlendState::d3d(blendFactor(rs[D3DRS_SRCBLEND]), blendFactor(rs[D3DRS_DESTBLEND]),
                                  blendOp(rs[D3DRS_BLENDOP]));
    else
        s.blend = BlendState{};
    const std::uint32_t cw = rs[D3DRS_COLORWRITEENABLE];
    s.colorWriteMask = static_cast<std::uint8_t>(((cw & D3DCOLORWRITEENABLE_RED) ? ColorWrite::R : 0) |
                                                 ((cw & D3DCOLORWRITEENABLE_GREEN) ? ColorWrite::G : 0) |
                                                 ((cw & D3DCOLORWRITEENABLE_BLUE) ? ColorWrite::B : 0) |
                                                 ((cw & D3DCOLORWRITEENABLE_ALPHA) ? ColorWrite::A : 0));
    // Windings are on screen as Direct3D sees them; CULLMODE names the one
    // culled (the FRONTFACE handler only picks which hardware face that is).
    s.frontFace = FrontFace::Clockwise;
    switch (rs[D3DRS_CULLMODE]) {
    case D3DCULL_CW:
        s.cull = CullMode::Front;
        break;
    case D3DCULL_CCW:
        s.cull = CullMode::Back;
        break;
    default:
        s.cull = CullMode::None;
        break;
    }
    switch (rs[D3DRS_FILLMODE]) {
    case D3DFILL_POINT:
        s.fill = FillMode::Point;
        break;
    case D3DFILL_WIREFRAME:
        s.fill = FillMode::Wireframe;
        break;
    default:
        s.fill = FillMode::Solid;
        break;
    }
    s.depthTest = hasDepth && rs[D3DRS_ZENABLE] != D3DZB_FALSE;
    s.depthWrite = s.depthTest && rs[D3DRS_ZWRITEENABLE] != 0;
    s.depthCompare = compareOp(rs[D3DRS_ZFUNC]);
    if (!s.depthTest)
        s.depthCompare = CompareOp::Always;
    s.depthBias = depthBias(rs).enable;
    s.stencil.enable = hasDepth && rs[D3DRS_STENCILENABLE] != 0;
    if (s.stencil.enable) {
        s.stencil.front.fail = stencilOp(rs[D3DRS_STENCILFAIL]);
        s.stencil.front.depthFail = stencilOp(rs[D3DRS_STENCILZFAIL]);
        s.stencil.front.pass = stencilOp(rs[D3DRS_STENCILPASS]);
        s.stencil.front.compare = compareOp(rs[D3DRS_STENCILFUNC]);
        s.stencil.back = s.stencil.front;
        s.stencil.reference = static_cast<std::uint8_t>(rs[D3DRS_STENCILREF]);
        s.stencil.readMask = static_cast<std::uint8_t>(rs[D3DRS_STENCILMASK]);
        s.stencil.writeMask = static_cast<std::uint8_t>(rs[D3DRS_STENCILWRITEMASK]);
    }
    return s;
}

DepthBiasValues depthBias(std::span<const std::uint32_t> rs) {
    DepthBiasValues d;
    switch (rs[D3DRS_FILLMODE]) {
    case D3DFILL_POINT:
        d.enable = rs[D3DRS_POINTOFFSETENABLE] != 0;
        break;
    case D3DFILL_WIREFRAME:
        d.enable = rs[D3DRS_WIREFRAMEOFFSETENABLE] != 0;
        break;
    default:
        d.enable = rs[D3DRS_SOLIDOFFSETENABLE] != 0;
        break;
    }
    if (d.enable) {
        // The NV2A's offset moves away from the viewer for positive values;
        // the RHI's towards it.
        d.constant = -DWtoF(rs[D3DRS_POLYGONOFFSETZOFFSET]);
        d.slope = -DWtoF(rs[D3DRS_POLYGONOFFSETZSLOPESCALE]);
    }
    return d;
}

void applyZBias(std::span<std::uint32_t> rs, std::uint32_t zbias) {
    const float z = static_cast<float>(zbias);
    rs[D3DRS_ZBIAS] = zbias;
    rs[D3DRS_POLYGONOFFSETZSLOPESCALE] = FtoDW(-0.25f * z);
    rs[D3DRS_POLYGONOFFSETZOFFSET] = FtoDW(-z);
    const std::uint32_t on = zbias != 0 ? 1 : 0;
    rs[D3DRS_POINTOFFSETENABLE] = on;
    rs[D3DRS_WIREFRAMEOFFSETENABLE] = on;
    rs[D3DRS_SOLIDOFFSETENABLE] = on;
}

FixedState fixedState(std::span<const std::uint32_t> rs) {
    FixedState f;
    f.alphaTest.enable = rs[D3DRS_ALPHATESTENABLE] != 0;
    f.alphaTest.compare = compareOp(rs[D3DRS_ALPHAFUNC]);
    f.alphaTest.reference = static_cast<std::uint8_t>(rs[D3DRS_ALPHAREF]);
    if (rs[D3DRS_FOGENABLE]) {
        const Vec4 c = colorToVec4(rs[D3DRS_FOGCOLOR]);
        f.fog.color = {c.x, c.y, c.z};
        f.fog.start = DWtoF(rs[D3DRS_FOGSTART]);
        f.fog.end = DWtoF(rs[D3DRS_FOGEND]);
        f.fog.density = DWtoF(rs[D3DRS_FOGDENSITY]);
        switch (rs[D3DRS_FOGTABLEMODE]) {
        case D3DFOG_LINEAR:
            f.fog.mode = FogMode::Linear;
            break;
        case D3DFOG_EXP:
            f.fog.mode = FogMode::Exp;
            break;
        case D3DFOG_EXP2:
            f.fog.mode = FogMode::Exp2;
            break;
        default:
            // No table mode: the fog distance is the fog factor itself (the
            // vertex's specular alpha or a program's oFog; 0x0026dcb0 sets a
            // linear factor of slope 1): linear from 1 to 0 gives f = d.
            f.fog.mode = FogMode::Linear;
            f.fog.start = 1.0f;
            f.fog.end = 0.0f;
            break;
        }
    }
    f.point.size = DWtoF(rs[D3DRS_POINTSIZE]);
    f.point.minSize = DWtoF(rs[D3DRS_POINTSIZE_MIN]);
    // The NV2A draws no point larger than 63.875 back-buffer pixels
    // (kMaxPointSize; MA 0x0026d7f0), whatever POINTSIZE_MAX says.
    f.point.maxSize = std::min(DWtoF(rs[D3DRS_POINTSIZE_MAX]), kMaxPointSize);
    f.point.spriteEnable = rs[D3DRS_POINTSPRITEENABLE] != 0;
    f.point.scaleEnable = rs[D3DRS_POINTSCALEENABLE] != 0;
    f.point.scaleA = DWtoF(rs[D3DRS_POINTSCALE_A]);
    f.point.scaleB = DWtoF(rs[D3DRS_POINTSCALE_B]);
    f.point.scaleC = DWtoF(rs[D3DRS_POINTSCALE_C]);
    return f;
}

SamplerDesc samplerState(std::span<const std::uint32_t> tss) {
    SamplerDesc s;
    s.filter = Filter::Custom;
    auto address = [](std::uint32_t a) {
        switch (a) {
        case D3DTADDRESS_MIRROR:
            return AddressMode::Mirror;
        case D3DTADDRESS_CLAMP:
        case D3DTADDRESS_CLAMPTOEDGE:
            return AddressMode::Clamp;
        case D3DTADDRESS_BORDER:
            return AddressMode::Border;
        default:
            return AddressMode::Wrap;
        }
    };
    auto filter = [](std::uint32_t f) {
        switch (f) {
        case D3DTEXF_NONE:
            return TexFilter::None;
        case D3DTEXF_POINT:
            return TexFilter::Point;
        case D3DTEXF_ANISOTROPIC:
            return TexFilter::Anisotropic;
        default:
            return TexFilter::Linear; // LINEAR, QUINCUNX, GAUSSIANCUBIC
        }
    };
    s.addressU = address(tss[D3DTSS_ADDRESSU]);
    s.addressV = address(tss[D3DTSS_ADDRESSV]);
    s.addressW = address(tss[D3DTSS_ADDRESSW]);
    s.magFilter = filter(tss[D3DTSS_MAGFILTER]);
    if (s.magFilter == TexFilter::None)
        s.magFilter = TexFilter::Point;
    s.minFilter = filter(tss[D3DTSS_MINFILTER]);
    if (s.minFilter == TexFilter::None)
        s.minFilter = TexFilter::Point;
    s.mipFilter = filter(tss[D3DTSS_MIPFILTER]);
    if (s.mipFilter == TexFilter::Anisotropic)
        s.mipFilter = TexFilter::Linear;
    s.maxAnisotropy = static_cast<std::uint8_t>(std::min<std::uint32_t>(tss[D3DTSS_MAXANISOTROPY], 16));
    s.mipLodBias = DWtoF(tss[D3DTSS_MIPMAPLODBIAS]);
    // The RHI's border colours: transparent black, opaque black, opaque
    // white; others take the nearest (inferred: the game uses no border).
    const D3DCOLOR b = tss[D3DTSS_BORDERCOLOR];
    s.border = (b >> 24) < 0x80
                   ? BorderColor::TransparentBlack
                   : ((b & 0xFFFFFF) >= 0x808080 ? BorderColor::OpaqueWhite : BorderColor::OpaqueBlack);
    return s;
}

std::optional<TopologyMapping> topology(std::uint32_t pt) {
    switch (pt) {
    case D3DPT_POINTLIST:
        return TopologyMapping{Topology::PointList};
    case D3DPT_LINELIST:
        return TopologyMapping{Topology::LineList};
    case D3DPT_LINELOOP:
        return TopologyMapping{Topology::LineStrip, true};
    case D3DPT_LINESTRIP:
        return TopologyMapping{Topology::LineStrip};
    case D3DPT_TRIANGLELIST:
        return TopologyMapping{Topology::TriangleList};
    case D3DPT_TRIANGLESTRIP:
        return TopologyMapping{Topology::TriangleStrip};
    case D3DPT_TRIANGLEFAN:
        return TopologyMapping{Topology::TriangleFan};
    case D3DPT_QUADLIST:
        return TopologyMapping{Topology::QuadList};
    // A quad strip (v0 v1 v3 v2, v2 v3 v5 v4, ...) covers what the triangle
    // strip of the same vertices does; a (convex) polygon what a fan does.
    case D3DPT_QUADSTRIP:
        return TopologyMapping{Topology::TriangleStrip};
    case D3DPT_POLYGON:
        return TopologyMapping{Topology::TriangleFan};
    default:
        return std::nullopt;
    }
}

void defaultRenderStates(std::span<std::uint32_t> rs) {
    std::fill(rs.begin(), rs.end(), 0u);
    rs[D3DRS_ZFUNC] = D3DCMP_LESSEQUAL;
    rs[D3DRS_ALPHAFUNC] = D3DCMP_ALWAYS;
    rs[D3DRS_SRCBLEND] = D3DBLEND_ONE;
    rs[D3DRS_DESTBLEND] = D3DBLEND_ZERO;
    rs[D3DRS_ZWRITEENABLE] = 1;
    rs[D3DRS_SHADEMODE] = D3DSHADE_GOURAUD;
    rs[D3DRS_COLORWRITEENABLE] = D3DCOLORWRITEENABLE_ALL;
    rs[D3DRS_STENCILZFAIL] = D3DSTENCILOP_KEEP;
    rs[D3DRS_STENCILPASS] = D3DSTENCILOP_KEEP;
    rs[D3DRS_STENCILFUNC] = D3DCMP_ALWAYS;
    rs[D3DRS_STENCILMASK] = 0xFF;
    rs[D3DRS_STENCILWRITEMASK] = 0xFF;
    rs[D3DRS_BLENDOP] = D3DBLENDOP_ADD;
    rs[D3DRS_FOGEND] = FtoDW(1.0f);
    rs[D3DRS_FOGDENSITY] = FtoDW(1.0f);
    rs[D3DRS_LIGHTING] = 1;
    rs[D3DRS_LOCALVIEWER] = 1;
    rs[D3DRS_COLORVERTEX] = 1;
    rs[D3DRS_DIFFUSEMATERIALSOURCE] = D3DMCS_COLOR1;
    rs[D3DRS_SPECULARMATERIALSOURCE] = D3DMCS_COLOR2;
    rs[D3DRS_AMBIENTMATERIALSOURCE] = D3DMCS_MATERIAL;
    rs[D3DRS_EMISSIVEMATERIALSOURCE] = D3DMCS_MATERIAL;
    rs[D3DRS_BACKSPECULARMATERIALSOURCE] = D3DMCS_COLOR2;
    rs[D3DRS_BACKDIFFUSEMATERIALSOURCE] = D3DMCS_COLOR1;
    rs[D3DRS_POINTSIZE] = FtoDW(1.0f);
    rs[D3DRS_POINTSIZE_MIN] = FtoDW(0.0f);
    rs[D3DRS_POINTSCALE_A] = FtoDW(1.0f);
    rs[D3DRS_POINTSIZE_MAX] = FtoDW(64.0f);
    rs[D3DRS_FILLMODE] = D3DFILL_SOLID;
    rs[D3DRS_BACKFILLMODE] = D3DFILL_SOLID;
    rs[D3DRS_ZENABLE] = D3DZB_TRUE;
    rs[D3DRS_STENCILFAIL] = D3DSTENCILOP_KEEP;
    rs[D3DRS_FRONTFACE] = D3DFRONT_CW;
    rs[D3DRS_CULLMODE] = D3DCULL_CCW;
    rs[D3DRS_TEXTUREFACTOR] = 0xFFFFFFFF;
    rs[D3DRS_LINEWIDTH] = FtoDW(1.0f);
    rs[D3DRS_MULTISAMPLEANTIALIAS] = 1;
    rs[D3DRS_MULTISAMPLEMASK] = 0xFFFFFFFF;
}

void defaultTextureStageStates(std::uint32_t stage, std::span<std::uint32_t> tss) {
    std::fill(tss.begin(), tss.end(), 0u);
    tss[D3DTSS_ADDRESSU] = D3DTADDRESS_WRAP;
    tss[D3DTSS_ADDRESSV] = D3DTADDRESS_WRAP;
    tss[D3DTSS_ADDRESSW] = D3DTADDRESS_WRAP;
    tss[D3DTSS_MAGFILTER] = D3DTEXF_POINT;
    tss[D3DTSS_MINFILTER] = D3DTEXF_POINT;
    tss[D3DTSS_MIPFILTER] = D3DTEXF_NONE;
    tss[D3DTSS_MAXANISOTROPY] = 1;
    tss[D3DTSS_COLOROP] = stage == 0 ? D3DTOP_MODULATE : D3DTOP_DISABLE;
    tss[D3DTSS_COLORARG0] = D3DTA_CURRENT;
    tss[D3DTSS_COLORARG1] = D3DTA_TEXTURE;
    tss[D3DTSS_COLORARG2] = D3DTA_CURRENT;
    tss[D3DTSS_ALPHAOP] = stage == 0 ? D3DTOP_SELECTARG1 : D3DTOP_DISABLE;
    tss[D3DTSS_ALPHAARG0] = D3DTA_CURRENT;
    tss[D3DTSS_ALPHAARG1] = D3DTA_TEXTURE;
    tss[D3DTSS_ALPHAARG2] = D3DTA_CURRENT;
    tss[D3DTSS_RESULTARG] = D3DTA_CURRENT;
    tss[D3DTSS_TEXCOORDINDEX] = stage;
}

} // namespace ma::xgfx
