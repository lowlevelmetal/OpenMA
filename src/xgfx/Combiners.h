#pragma once

// Xbox pixel shaders: NV2A register combiner programs (D3DPIXELSHADERDEF),
// translated to GLSL and evaluated on the CPU for tests.
//
// A program has up to 8 general combiner stages and a final combiner. Each
// general stage has an RGB and an alpha portion. A portion reads four inputs
// A, B, C, D (input words: A in bits 24-31, B 16-23, C 8-15, D 0-7), each a
// byte holding a register (bits 0-3), the channel (bit 4: alpha, else RGB for
// the RGB portion and blue for the alpha portion) and a mapping (bits 5-7:
// unsigned identity max(0,x), unsigned invert 1-clamp(x,0,1), expand normal
// 2max(0,x)-1, expand negate 1-2max(0,x), half-bias normal max(0,x)-1/2,
// half-bias negate 1/2-max(0,x), signed identity x, signed negate -x). It
// computes AB = A*B (or A.B with the dot flag), CD = C*D (or C.D) and AB+CD
// (or a mux of AB and CD on r0.alpha), scales and biases all three ((x +
// bias) * scale: identity, -1/2, *2, *2 with bias, *4, /2) and writes them,
// clamped to -1..1, to the destinations of the output word (CD bits 0-3, AB
// 4-7, sum 8-11; flags from bit 12: CD dot, AB dot, mux, scale/bias (3
// bits), CD blue to alpha, AB blue to alpha). Every read of a stage happens
// before its writes. Registers: 0 zero/discard, 1 C0, 2 C1, 3 fog (colour,
// factor), 4 V0 (diffuse), 5 V1 (specular), 8..11 T0..T3 (textures), 12 R0,
// 13 R1; R0.alpha starts as T0.alpha. The final combiner computes
// A*B + (1-A)*C + D on RGB and G on alpha from unsigned inputs, with E*F and
// V1+R0 (optionally complemented and clamped) as extra inputs.
//
// These are the NV_register_combiners semantics, the NV2A's combiner
// hardware, and the XDK's D3DPIXELSHADERDEF encoding as publicly documented
// (inferred). The game's four programs (EmbeddedShaders.h, render.md 7)
// decode to the expected detail-texture blend with them.
//
// A program whose final combiner words are both zero keeps the D3D
// library's own final combiner, which adds the specular colour and applies
// fog (D3D library 0x00268c30 SetPixelShader only loads a non-zero final
// combiner; 0x0026dcb0 sets the fixed-function one: without fog D = R0, or
// V1+R0 with SPECULARENABLE, G = R0.alpha; with fog A = fog factor, B = R0 or
// V1+R0, C = fog colour; the sum clamped). withLibraryFinalCombiner() makes
// that substitution.

#include "render/Types.h"
#include "xgfx/XboxD3D.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace ma::xgfx::combiners {

struct Program {
    std::array<std::uint32_t, 8> rgbInputs{};
    std::array<std::uint32_t, 8> alphaInputs{};
    std::array<std::uint32_t, 8> rgbOutputs{};
    std::array<std::uint32_t, 8> alphaOutputs{};
    std::uint32_t finalABCD = 0;
    std::uint32_t finalEFG = 0;
    std::uint32_t combinerCount =
        0; // stages in bits 0-7; flags: 0x100 mux on the MSB, 0x1000 unique C0, 0x10000 unique C1
    std::uint32_t textureModes = 0; // 5 bits per stage
    std::uint32_t compareMode = 0;  // 4 bits per stage (CLIPPLANE mode)
    std::uint32_t dotMapping = 0;
    std::uint32_t inputTexture = 0;
    std::uint32_t finalConstants = 0; // final C0 (bits 0-3), C1 (4-7) mappings; 0x100 adjust texture modes

    bool operator==(const Program&) const = default;

    std::uint32_t stageCount() const { return combinerCount & 0xFF; }
    std::uint32_t textureMode(std::uint32_t stage) const { return (textureModes >> (stage * 5)) & 0x1F; }
};

// PS_TEXTUREMODES.
inline constexpr std::uint32_t kTexModeNone = 0;
inline constexpr std::uint32_t kTexModeProject2D = 1;
inline constexpr std::uint32_t kTexModeProject3D = 2;
inline constexpr std::uint32_t kTexModeCubeMap = 3;
inline constexpr std::uint32_t kTexModePassThru = 4;
inline constexpr std::uint32_t kTexModeClipPlane = 5;

Program fromDefinition(const D3DPIXELSHADERDEF& def);
// The program in render states 0..56 and D3DRS_PSTEXTUREMODES (where
// SetPixelShader puts it, so SetRenderState can change it), plus the final
// constant flags kept with the shader.
Program fromRenderStates(std::span<const std::uint32_t> renderStates, std::uint32_t finalConstants);

// The D3D library's final combiner for a program whose own is empty (see
// above); other programs are returned unchanged.
Program withLibraryFinalCombiner(Program program, bool fog, bool specular);

// The texture each stage samples, after the D3D runtime's texture mode
// adjustment to the bound texture's type (2D modes on a cube texture sample
// the cube, the cube mode on a 2D texture samples it projected).
std::array<render::TextureKind, 4> stageTextures(const Program& program,
                                                 const std::array<render::TextureKind, 4>& bound);

// The fragment statements of a program: they read the varyings xD0, xD1,
// xT0..xT3, xFog, the constants xU.xPs[] (ShaderGen.h) and maTex0..3, and
// leave the final colour in `vec4 xOut`. Fails for texture modes other than
// none, 2D/3D projection, cube map, pass-through and clip plane, and for
// registers a combiner cannot read or write.
std::optional<std::string> generateGlsl(const Program& program,
                                        const std::array<render::TextureKind, 4>& textures,
                                        std::string* error = nullptr);

// --- CPU reference ----------------------------------------------------------------------

using Float4 = std::array<float, 4>;

struct EvalInputs {
    std::array<Float4, 4> textures{}; // T0..T3 as sampled
    Float4 v0{};                      // diffuse
    Float4 v1{};                      // specular
    Float4 fog{};                     // colour, factor
    std::array<Float4, 8> c0{};       // per stage (C0 of stage 0 without unique C0)
    std::array<Float4, 8> c1{};
    Float4 finalC0{};
    Float4 finalC1{};
};

// The final colour, clamped to 0..1 (texture modes are not evaluated: the
// inputs are what the stages sampled).
Float4 evaluate(const Program& program, const EvalInputs& inputs);

// A D3DCOLOR as the combiners' constant (r, g, b, a) in 0..1.
Float4 colorToFloat4(D3DCOLOR c);

} // namespace ma::xgfx::combiners
