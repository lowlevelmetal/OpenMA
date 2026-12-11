#pragma once

// Direct3D 8's fixed function, generated as GLSL per state: the vertex part
// (transform, D3DMATERIAL8 and up to 8 D3DLIGHT8 directional, point and
// spot lights with attenuation, ranges, cones and specular, colour and
// material sources, NORMALIZENORMALS, texture coordinate generation and
// texture transforms, point sizes, the fog distance) and the pixel part (the
// texture stage states: every D3DTOP colour and alpha operation but the bump
// mapping ones, D3DTA arguments with their modifiers, the TEMP result,
// specular addition).
//
// The formulas are Direct3D 8's, from the D3D documentation (the library they
// replace is not ported; inferred): the D3D library implements them on the
// NV2A's transform-and-lighting unit and register combiners, so results can
// differ from the original by rounding. Places where the documentation
// leaves a choice open are marked "(inferred)" in FixedFunction.cpp and in
// docs/parity/xgfx.md.
//
// The keys hold only what changes the generated code; the values (matrices,
// colours, light parameters) are constants (ShaderGen.h FfConst/PsConst).

#include "render/Types.h"
#include "xgfx/ShaderGen.h"

#include <array>
#include <cstdint>
#include <string>

namespace ma::xgfx {

struct FixedVertexKey {
    std::uint32_t fvf = 0;
    bool lighting = false;
    bool specular = false;
    bool localViewer = true;
    bool normalizeNormals = false;
    bool colorVertex = true;
    std::uint8_t diffuseSource = 1; // D3DMCS_*
    std::uint8_t ambientSource = 0;
    std::uint8_t specularSource = 2;
    std::uint8_t emissiveSource = 0;
    std::array<std::uint8_t, kMaxActiveLights> lights{};    // D3DLIGHTTYPE of each active light, 0 = none
    std::array<std::uint32_t, 4> texCoordIndex{0, 1, 2, 3}; // D3DTSS_TEXCOORDINDEX
    std::array<std::uint32_t, 4> transformFlags{};          // D3DTSS_TEXTURETRANSFORMFLAGS
    std::uint8_t stagesUsed = 0;                            // bit n: the pixel part reads xT<n>
    std::uint8_t fogSource = 0;                             // FogSource

    bool operator==(const FixedVertexKey&) const = default;
};

// Where the fog distance comes from (the D3D library's fog generation mode,
// 0x0026dcb0): table fog uses the eye-space depth (planar) or the distance
// (RANGEFOGENABLE); without a table mode the vertex's specular alpha is the
// fog factor itself.
namespace FogSource {
inline constexpr std::uint8_t Planar = 0;
inline constexpr std::uint8_t Radial = 1;
inline constexpr std::uint8_t SpecularAlpha = 2;
} // namespace FogSource

struct StageKey {
    std::uint8_t colorOp = 1; // D3DTOP_DISABLE
    std::uint8_t colorArg0 = 1, colorArg1 = 2, colorArg2 = 1;
    std::uint8_t alphaOp = 1;
    std::uint8_t alphaArg0 = 1, alphaArg1 = 2, alphaArg2 = 1;
    std::uint8_t resultArg = 1; // D3DTA_CURRENT or D3DTA_TEMP
    // The bound texture's kind. 2D textures are sampled at xT.xy / xT.w (the
    // NV2A projects 2D coordinates; the fixed-function vertex part makes w 1
    // unless D3DTTFF_PROJECTED).
    render::TextureKind texture = render::TextureKind::None;

    bool operator==(const StageKey&) const = default;
};

struct FixedPixelKey {
    std::array<StageKey, 4> stages{};
    bool specular = false; // D3DRS_SPECULARENABLE: the specular colour is added
    // The stage the texture stages start at: 0, or 3 with
    // D3DRS_POINTSPRITEENABLE (kPointSpriteFirstStage).
    std::uint8_t firstStage = 0;

    bool operator==(const FixedPixelKey&) const = default;
    // One past the last stage that runs: the stages run from firstStage up
    // to the first COLOROP DISABLE.
    std::uint32_t stageEnd() const;
    // bit n: stage n reads its texture or texture coordinates (an operation
    // of the stage reads the texture: operationReadsTexture).
    std::uint8_t stagesUsingTextures() const;
};

// The stage the D3D library's texture-stage combiner setup starts at with
// point sprites on (MA 0x00270ed0, the 0x800 update that
// D3DRS_POINTSPRITEENABLE marks): stage 3. Stages 0-2 do not run and their
// textures are not read; stage 3's TEXTURE is its own texture (T3) and its
// CURRENT the diffuse colour, as for a first stage. The game binds its
// sprites' texture and operations to stage 3 (MA 0x0003a170
// PointSpriteMesh's pass parameter) and leaves stages 0-2 as the previous
// draw set them.
inline constexpr std::uint8_t kPointSpriteFirstStage = 3;

// Whether a texture stage operation (colour or alpha) reads the stage's
// texture, as the D3D library maps its arguments to combiner inputs (MA
// 0x00270ed0): through an argument it uses (SELECTARG1 arg1, SELECTARG2
// arg2, MULTIPLYADD and LERP all three, DISABLE and BUMPENVMAP* none, the
// others arg1 and arg2) that is D3DTA_TEXTURE, or as its blend factor
// (BLENDTEXTUREALPHA, BLENDTEXTUREALPHAPM; PREMODULATE on the first stage).
// When the stage has no texture set, such an operation passes CURRENT on (MA
// 0x00270e30; FixedFunction.cpp passOnExpr) instead of reading one.
bool operationReadsTexture(std::uint8_t op, std::uint8_t arg0, std::uint8_t arg1, std::uint8_t arg2,
                           bool firstStage);

VertexPart fixedVertexPart(const FixedVertexKey& key);
PixelPart fixedPixelPart(const FixedPixelKey& key);

} // namespace ma::xgfx
