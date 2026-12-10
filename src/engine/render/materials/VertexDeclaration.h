#pragma once

// Helpers that sit in the materials' translation units (render map 8.2): the
// D3DVSD declaration of the engine's FVF flags, the vertex shader cache's
// key, and the D3DFORMAT names the texture statistics print.

#include <cstdint>
#include <string_view>

namespace ma::engine {

// MA 0x0003e370 FVFToVertexDeclaration: D3DVSD_STREAM(0), then a
// D3DVSD_REG token for each part the engine's FVF has, in this order: 0x1
// register 0 (type 0x32, or 0x42 with 0x20), 0x4 register 1 (type 0x12), 0x2
// register 2 (0x32), 0x8 register 3 (0x40), 0x10 register 4 (0x40), 0x1000,
// 0x2000, 0x4000, 0x8000 registers 9-12 (0x22), then D3DVSD_END.
// `declaration` must hold 11 words. Returns true.
bool fvfToVertexDeclaration(std::uint32_t fvf, std::uint32_t* declaration);

// MA 0x0003e420 HashVertexShader: the engine CRC of the declaration (its
// words up to and including D3DVSD_END), continued over the program (its
// header and its instructions, the count at bytes 2-3 of the header).
std::uint32_t hashVertexShader(const std::uint32_t* declaration, const std::uint32_t* function);

// MA 0x0003ae00 D3DFormatToString: the XDK's name of a D3DFORMAT ("?" for
// one it does not list).
std::string_view d3dFormatName(std::int32_t format);

} // namespace ma::engine
