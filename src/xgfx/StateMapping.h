#pragma once

// Direct3D 8 (Xbox) device state to RHI state: render states to the
// pipeline state, the fixed-function block and the depth bias; texture
// stage states to samplers; primitive types to topologies. Pure functions,
// shared by the device and the tests.

#include "render/Types.h"
#include "xgfx/XboxD3D.h"

#include <cstdint>
#include <optional>
#include <span>

namespace ma::xgfx {

render::CompareOp compareOp(std::uint32_t d3dcmp);
render::BlendFactor blendFactor(std::uint32_t d3dblend);
render::BlendOp blendOp(std::uint32_t d3dblendop);
render::StencilOp stencilOp(std::uint32_t d3dstencilop);
Vec4 colorToVec4(D3DCOLOR c);
// A pixel shader constant (r, g, b, a floats) as the D3DCOLOR the combiners
// take (D3D library 0x00268e30 D3DDevice_SetPixelShaderConstant): each
// component limited to 1 (a NaN becomes 1), then raised to 0, scaled by 255
// and rounded to the nearest integer with ties to even (the SSE conversion
// in its default rounding mode).
D3DCOLOR pixelShaderConstantColor(const float* rgba);

struct DepthBiasValues {
    bool enable = false;
    float constant = 0.0f;
    float slope = 0.0f;
};

// The pipeline state of render states `rs` (D3DRS_MAX values) without the
// topology. `hasDepth`: the pass has a depth buffer (else depth testing and
// writing are off, as with no depth-stencil surface).
render::PipelineState pipelineState(std::span<const std::uint32_t> rs, bool hasDepth);
// The polygon offset in force for the fill mode (D3DRS_SOLIDOFFSETENABLE,
// WIREFRAMEOFFSETENABLE, POINTOFFSETENABLE with POLYGONOFFSETZSLOPESCALE and
// ZOFFSET, which D3DRS_ZBIAS sets), in the RHI's sign (towards the viewer).
DepthBiasValues depthBias(std::span<const std::uint32_t> rs);
// The largest point the NV2A draws, in back-buffer pixels. The D3D
// library's point update (MA 0x0026d7f0) writes the point size register
// (method 0x43c) as unsigned 6.3 fixed point, ftol(size * 8 + 0.5) limited
// to 0x1ff = 63.875; without POINTSCALEENABLE it first lowers the size to
// POINTSIZE_MAX (64.0 by default, 0x00272510) and to 64.0f (0x0027267c).
// That every point size is held to it, a vertex program's oPts and the
// attenuated fixed-function size included, is inferred from the hardware
// (the rasteriser's register width; the NV20 family's maximum point size
// of 64): the game's particles (oPts = size * 480 / w, MA 0x00345cb0) never
// grow past it however close they come.
inline constexpr float kMaxPointSize = 63.875f;

// The D3D library's screen-space offset bias, in back-buffer pixels: MA
// 0x00265560 D3DDevice_SetScreenSpaceOffset stores 0.53125 + x and 0.53125 +
// y (the float at 0x002717b4) at device + 0xaa8 / + 0xaac, and the library
// adds them to every vertex's screen position: the fixed function's viewport
// offset (method 0xa20, MA 0x002679d0), the programs' c[-37] (MA 0x00266ec0)
// and the pre-transformed vertices' pass-through program's c[1] (MA
// 0x00263db0). Its only caller, the default-state routine MA 0x0026a840,
// passes (0, 0). The bias is half a pixel and half a step of the NV2A's
// subpixel grid (kSubpixelGrid): the hardware samples a pixel at its centre
// (i + 0.5) and cuts every screen position towards zero to 1/16 pixel, so
// the 1/32 makes the cut a rounding to the nearest step and a position on
// an integer, Direct3D's pixel centre, lands exactly on the NV2A's: a
// rectangle from 0 to 640 (MA 0x00047a20 Sprite2DMgr::DrawRect) starts at
// 0.5 and covers column 0 by the top-left rule, and a quad whose corners
// are moved by -0.5, as the 2D layer moves them (MA 0x00047c00,
// 0x000481e0), starts at 0 and samples each texel at its centre,
// u = (i + 0.5) / width. That the 0.5 and the 1/32 are these two parts is
// read from the library itself: while multisampling (device flag 0x8000
// with the global at 0x00275b10) it takes the half pixel off again and
// keeps the 1/32 (MA 0x002679d0, 0x00266ec0, 0x00263db0). That multisampled
// case is not reproduced: the game draws without multisampling unless
// started with -aa, and xgfx does not emulate the NV2A's multisampling
// modes.
inline constexpr float kScreenSpaceOffsetBias = 0.53125f;

// The NV2A's subpixel grid: screen positions are cut towards zero to 4
// fractional bits, trunc(x * 16) / 16, after the viewport offset, on every
// path (fixed function, programs, pre-transformed vertices), and pixels
// whose centres lie on an edge are decided by the top-left rule. Not in the
// executable (the rasteriser is hardware): public hardware observation, the
// nxdk_pgraph_tests rounding and TopLeftRaster tests run on an Xbox as xemu
// reproduces them (xemu pull request 2183, "Implement screen coordinate
// rounding to 4-bit fractional precision"); the library's 1/32 bias
// (kScreenSpaceOffsetBias) is half of the grid's step. Inferred: xgfx
// gives it to every draw as render::FixedState::subpixelGrid, in back-buffer
// pixels before the scale to the target.
inline constexpr float kSubpixelGrid = 16.0f;

// The alpha test, fog and point state (FixedState::rhwViewport is left to
// the caller). The point's maximum size is POINTSIZE_MAX held to
// kMaxPointSize.
render::FixedState fixedState(std::span<const std::uint32_t> rs);
// A stage's sampler from its texture stage states (D3DTSS_MAX values).
render::SamplerDesc samplerState(std::span<const std::uint32_t> tss);

// The render states D3DRS_ZBIAS sets: the D3D library's handler (0x00267440)
// converts the bias to float and sets POLYGONOFFSETZSLOPESCALE = -0.25 *
// zbias, POLYGONOFFSETZOFFSET = -zbias and the point, wireframe and solid
// offset enables to zbias != 0.
void applyZBias(std::span<std::uint32_t> rs, std::uint32_t zbias);

struct TopologyMapping {
    render::Topology topology = render::Topology::TriangleList;
    bool closeLoop = false; // LINELOOP: the first vertex is drawn again at the end
};
std::optional<TopologyMapping> topology(std::uint32_t d3dpt);

// Direct3D 8's initial render state and texture stage state values (D3D 8
// documentation; the game sets the ones it relies on, MA 0x00034200).
void defaultRenderStates(std::span<std::uint32_t> rs);
void defaultTextureStageStates(std::uint32_t stage, std::span<std::uint32_t> tss);

} // namespace ma::xgfx
