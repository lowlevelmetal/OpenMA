#pragma once

// Assembly of the runtime shaders xgfx draws with: a vertex part (the fixed
// function's transform and lighting, or a translated NV2A vertex program)
// and a pixel part (the texture stage states, or a register combiner
// program), joined by one interface and one constant block, compiled through
// render::Device::createShader.
//
// Interface (vertex to fragment): xD0 (diffuse, clamped 0..1), xD1
// (specular), xT0..xT3 (texture coordinates; 2D samples use xy / w), xFog
// (the fog distance ma_fogFactor() takes). Flat shading (D3DSHADE_FLAT)
// makes xD0/xD1 flat; both APIs take the first vertex's value, as Direct3D.
//
// Constants (USER_BLOCK, std140, `xU`): `vec4 xPs[23]` for the pixel part
// (PsConst), then `vec4 xVs[n]`: the fixed function's matrices, material
// and lights (FfConst) or the 192 vertex program constants (hardware order:
// xVs[0] is c[-96], xVs[96] is c[0]).

#include "render/Types.h"

#include <array>
#include <cstdint>
#include <string>

namespace ma::xgfx {

namespace PsConst {
inline constexpr int TFactor = 0;
inline constexpr int C0 = 1; // per combiner stage
inline constexpr int C1 = 9;
inline constexpr int FinalC0 = 17;
inline constexpr int FinalC1 = 18;
// Per texture stage: xy the scale of the 2D texture coordinates. A linear
// texture (LIN_ formats, YUY2) is addressed in texels, as the NV2A samples
// it (the engine passes texels for them: MA 0x00048d00, MA 0x00206cd0), so
// its scale is (1 / width, 1 / height); 1 otherwise.
inline constexpr int TexScale = 19;
inline constexpr int Count = 23;
} // namespace PsConst

namespace FfConst {
inline constexpr int WorldView = 0;    // 4 rows (row-major, row vectors)
inline constexpr int Projection = 4;   // 4 rows
inline constexpr int NormalMatrix = 8; // 3 rows: the inverse transpose of world*view's 3x3
inline constexpr int MaterialDiffuse = 11;
inline constexpr int MaterialAmbient = 12;
inline constexpr int MaterialSpecular = 13;
inline constexpr int MaterialEmissive = 14;
inline constexpr int MaterialPower = 15; // x
inline constexpr int Ambient = 16;       // D3DRS_AMBIENT
inline constexpr int Lights = 17;        // kMaxActiveLights x LightStride
inline constexpr int LightStride = 7;    // diffuse, specular, ambient, position (eye), direction (eye),
                                         // (range, falloff, att0, att1), (att2, cos(theta/2), cos(phi/2), 0)
inline constexpr int TextureMatrices = 73; // 4 x 4 rows
inline constexpr int Count = 89;
} // namespace FfConst

inline constexpr int kProgramConstantCount = 192;
// The viewport constants the D3D runtime keeps for programs: c[-38] (scale)
// and c[-37] (offset), hardware indices 58 and 59.
inline constexpr int kViewportScaleConstant = 58;
inline constexpr int kViewportOffsetConstant = 59;

inline constexpr std::uint32_t kMaxActiveLights = 8; // the NV2A's light count

// A vertex part: statements of main() that set `vec4 xClip` (clip space),
// the interface outputs and gl_PointSize, plus declarations and functions
// placed before main().
struct VertexPart {
    std::string declarations;
    std::string statements;
    int constantCount = FfConst::Count; // xVs size
};

// A pixel part: statements that leave the colour in `vec4 xOut` before the
// alpha test and (for the texture stages) fog.
struct PixelPart {
    std::string statements;
    bool applyFog = true; // false when the program's final combiner did (register combiners)
};

namespace nv2a {
struct GlslProgram;
}
struct InputBinding;

// The vertex part of a translated vertex program: its inputs read from the
// RHI inputs `binding` says, the program, then the Xbox screen-space oPos
// mapped back to clip space through the same viewport constants the program
// used (c[-38], c[-37]), the colours clamped, oFog.x as the fog distance and
// oPts (back-buffer pixels) as the point size.
VertexPart vertexProgramPart(const nv2a::GlslProgram& program, const InputBinding& binding);

// The complete stage sources (render::ShaderDesc) of a vertex and a pixel part.
render::ShaderDesc buildShader(const VertexPart& vertex, const PixelPart& pixel,
                               const std::array<render::TextureKind, 4>& textures, bool flat,
                               std::string debugName);

} // namespace ma::xgfx
