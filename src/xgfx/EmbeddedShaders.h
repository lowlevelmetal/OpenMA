#pragma once

// The shaders the game embeds in its executable's .data, read from the
// user's own XBE at run time (Xbe.h), never kept in OpenMA.
//
// Vertex programs (census.md 4.12; NV2A microcode, VertexProgram.h): the
// game creates them through the renderer's CreateVertexShader virtuals
// (+0xe8 with a declaration, +0xec with an FVF). Each is checked by its
// header (type 0x2078 and the instruction count below) before use.
//
// Pixel shaders (render.md 7): four D3DPIXELSHADERDEFs (0xF0 bytes) chosen by
// MA 0x00044820 DetailBlendedMaterial::CreatePixelShader for the
// DETAIL_BLENDED material, checked by their combiner count.

#include "xgfx/VertexProgram.h"
#include "xgfx/XboxD3D.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace ma::xgfx {

class XbeImage;

struct EmbeddedVertexProgram {
    std::uint32_t address;
    std::uint16_t instructions;
    const char* use; // the MA function that creates it
};

inline constexpr EmbeddedVertexProgram kEmbeddedVertexPrograms[] = {
    {0x00345b38, 10, "0x0003b9f0 renderer, with the declaration at 0x00345bdc"},
    {0x00345bf0, 6, "0x0003c170 renderer, FVF 0x1001"},
    {0x00345cb0, 10, "0x00041e90 point-list draw (particles), with the declaration at 0x00345d54"},
    {0x00346140, 18, "0x00058fb0 LightmapPassShader (road lightmap pass)"},
    {0x00346268, 14, "0x00059200 / 0x000592b0 shadow volumes, FVF 0x1003"},
    {0x00346350, 10, "0x0005c810 light glow, FVF 0x1001"},
    {0x00346420, 17, "0x00068000 TerrainVertexShader"},
    {0x0034dad0, 33, "0x00193ea0 MAModSubObjectShield shader, FVF 0x1003"},
    {0x0034dce8, 10, "0x001942a0 MAModSubObjectUVAnimate shader (fogged), FVF 0x1003"},
    {0x0034dd90, 9, "0x001942a0 MAModSubObjectUVAnimate shader (unfogged), FVF 0x1003"},
    {0x0034de28, 18,
     "0x00194750 heat sink / alpha falloff shader (callers 0x00154760, 0x001562a0), FVF 0x1003"},
    {0x0034df50, 34, "0x00194c80 tree rustle shader (caller 0x00158440), FVF 0x1003"},
    {0x00350d68, 10, "0x00212ab0 mgFX particles"},
    {0x00350e10, 21, "0x00212e60 mgFX oriented particles, FVF 0x1003"},
};

// The two vertex declarations the game passes with its programs.
inline constexpr std::uint32_t kEmbeddedDeclarations[] = {0x00345bdc, 0x00345d54};

struct EmbeddedPixelShader {
    std::uint32_t address;
    std::uint8_t combiners;
    const char* use;
};

inline constexpr EmbeddedPixelShader kEmbeddedPixelShaders[] = {
    {0x00345d78, 5, "DETAIL_BLENDED, fourth texture, no detail_2 option"},
    {0x00345e68, 4, "DETAIL_BLENDED default"},
    {0x00345f58, 6, "DETAIL_BLENDED, fourth texture, detail_2 option"},
    {0x00346048, 5, "DETAIL_BLENDED, detail_2 option"},
};

// The program at `address`, checked against kEmbeddedVertexPrograms' count
// when listed there (any count when not). Fails when the bytes are not in the
// image, the header is not a vertex program, or it does not decode.
std::optional<nv2a::VertexProgram> loadEmbeddedVertexProgram(const XbeImage& xbe, std::uint32_t address,
                                                             std::string* error = nullptr);
// The program's raw dwords (header and instructions), as the game passes them
// to CreateVertexShader.
std::optional<std::vector<std::uint32_t>>
loadEmbeddedVertexProgramWords(const XbeImage& xbe, std::uint32_t address, std::string* error = nullptr);
// A declaration's tokens up to and including D3DVSD_END (at most 32).
std::optional<std::vector<std::uint32_t>> loadEmbeddedDeclaration(const XbeImage& xbe, std::uint32_t address,
                                                                  std::string* error = nullptr);
std::optional<D3DPIXELSHADERDEF> loadEmbeddedPixelShader(const XbeImage& xbe, std::uint32_t address,
                                                         std::string* error = nullptr);

} // namespace ma::xgfx
