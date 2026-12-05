#pragma once

// Materials (.mat, GraphRend\Materials mgMaterial): an engine INI file with
// [fileinfo] (file_version, unique) and [material] (type, colours, shading,
// blending and the keys of the material's type). The reader runs the
// original loader's IniFile calls in the original's order, so key lookups and
// the cursor behave as they did, and keeps what each parser computes: the
// D3DMATERIAL8 values, the material render state (mgMaterial+0x6c) and the
// per-type parameters. Textures are named, not loaded: the original fails a
// material whose texture does not load, which is the renderer's check.
// Format notes: docs/formats/mesh-material.md.

#include "fmt/IniFile.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ma::fmt {

// MA 0x3a5f0 MaterialFactory::CreateByType: the material classes by number.
enum class MaterialType : std::int32_t {
    Solid = 0,         // 0x458d0, untextured
    Base = 1,          // 0x3fa60, one texture
    Detail = 2,        // 0x44e00, base and detail texture
    DetailBlended = 3, // 0x448a0, base and two detail textures (pixel shader)
    Bump = 4,          // 0x43ba0, DOT3 bump map
    Env = 5,           // 0x432b0, cube environment map
    Animated = 6,      // 0x42e60, texture sequence
    Internal = 7,      // 0x3a090, made by the engine, never from a file
};
// "SOLID", "BASE", "DETAIL", "DETAIL_BLENDED", "BUMP", "ENV", "ANIMATED" (the
// strings MaterialFactory::CreateFromIni compares with), "internal".
std::string_view materialTypeName(MaterialType type);

// MaterialRenderState (mgMaterial+0x6c and the copy at +0x7c; MA 0x3d160
// Apply, 0x3d570 Merge): `mask` says which fields of `bits` the material
// sets, `bits` holds them.
namespace matstate {
// mask bits
inline constexpr std::uint32_t kHasShading = 0x1;
inline constexpr std::uint32_t kHasBlend = 0x2;
inline constexpr std::uint32_t kHasBits5 = 0x4;   // bits 5-6 (no file sets them)
inline constexpr std::uint32_t kHasBit7 = 0x8;    // bit 7 (no file sets it)
inline constexpr std::uint32_t kHasFilter = 0x10; // bit 8
inline constexpr std::uint32_t kHasTwoSided = 0x20;
inline constexpr std::uint32_t kHasOpacity = 0x40;
inline constexpr std::uint32_t kHasBrightness = 0x80;
inline constexpr std::uint32_t kHasZWrite = 0x100;
inline constexpr std::uint32_t kHasBits11 = 0x100000; // bits 11-12
// bits fields
inline constexpr std::uint32_t kShadingMask = 0x3; // 1 none (unlit), 2 flat, 3 gouraud
inline constexpr std::uint32_t kBlendShift = 2;    // bits 2-4: 1 normal, 2 alpha, 3 additive, 4 subtractive
inline constexpr std::uint32_t kBlendMask = 0x1c;
inline constexpr std::uint32_t kPointFilter = 0x100; // MAG/MIN filter POINT instead of LINEAR
inline constexpr std::uint32_t kTwoSided = 0x200;    // CULLMODE NONE
inline constexpr std::uint32_t kZWrite = 0x400;
} // namespace matstate

enum class Shading : std::uint32_t { None = 1, Flat = 2, Gouraud = 3 };
enum class Blending : std::uint32_t { Normal = 1, Alpha = 2, Additive = 3, Subtractive = 4 };

struct MaterialRenderState {
    // MA 0x3d550: the defaults every material starts from (gouraud, normal
    // blending, Z write, and bit 5).
    std::uint32_t mask = 0x117;
    std::uint32_t bits = 0x427;
    float opacity = 0.5f;    // +8
    float brightness = 1.0f; // +0xc

    std::uint32_t shading() const { return bits & matstate::kShadingMask; }
    std::uint32_t blend() const { return (bits & matstate::kBlendMask) >> matstate::kBlendShift; }
    bool twoSided() const { return (bits & matstate::kTwoSided) != 0; }
    bool zWrite() const { return (bits & matstate::kZWrite) != 0; }
    bool pointFilter() const { return (bits & matstate::kPointFilter) != 0; }

    // MA 0x3c330 RenderState::SetAlpha: only 0 <= alpha <= 1 is taken.
    bool setAlpha(float alpha);
};

// D3DTADDRESS values of base_tiling (MA 0x3fbe0 BaseMaterial::ParseTiling).
enum class Tiling : std::uint32_t { Wrap = 1, Mirror = 2, Clamp = 3 };
// DetailMaterial+0xa8 (MA 0x44e80): detail_blend.
enum class DetailBlend : std::uint32_t { Modulate = 0, AlphaBlend = 1, ColorBlend = 2 };
// EnvMaterial+0xac (MA 0x43510): EnvMapType.
enum class EnvMapType : std::uint32_t { Uniform = 0, Masked = 1, Modulated = 2 };

struct Rgb8 {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    friend bool operator==(const Rgb8&, const Rgb8&) = default;
};

struct MaterialDesc {
    MaterialType type = MaterialType::Solid;
    float fileVersion = 1.0f; // [fileinfo] file_version; 1.0 without [fileinfo]
    bool unique = false;      // [fileinfo] unique: the material is not shared

    // What the common parsers read (the low byte of each %i, as stored).
    Rgb8 diffuseColor;
    std::optional<Rgb8> selfIllumColor;
    std::optional<float> shininess; // version >= 2
    std::optional<float> shinStrength;
    std::optional<Rgb8> specularColor;
    std::optional<bool> twoSided; // version >= 2: required
    std::string shading;          // as written
    std::optional<bool> correctShading;
    std::string blending; // as written
    float opacityKey = 0.0f;

    // What the setters store: D3DMATERIAL8 (mgMaterial+0x18) and the base
    // diffuse colour (+0x5c) the lighting setup scales.
    std::array<float, 4> d3dDiffuse{1.0f, 1.0f, 1.0f, 0.5f};
    std::array<float, 4> d3dAmbient{1.0f, 1.0f, 1.0f, 0.5f};
    std::array<float, 4> d3dSpecular{0.0f, 0.0f, 0.0f, 1.0f};
    std::array<float, 4> d3dEmissive{0.0f, 0.0f, 0.0f, 0.0f};
    float d3dPower = 0.0f;
    std::array<float, 3> baseDiffuse{1.0f, 1.0f, 1.0f};
    MaterialRenderState state;   // +0x6c
    std::uint32_t passCount = 1; // +0x8c

    // Per type. Texture names are as written, relative to the .mat's folder.
    std::string base;              // every type but SOLID
    Tiling tilingU = Tiling::Wrap; // BASE, ENV, ANIMATED (base_tiling)
    Tiling tilingV = Tiling::Wrap;
    bool hasTiling = false;
    bool mipmapping = true; // BASE, ANIMATED (base_mipmapping "no...")
    float mipmapBias = 0.0f;
    std::string detail; // DETAIL
    DetailBlend detailBlend = DetailBlend::AlphaBlend;
    std::string detail1; // DETAIL_BLENDED
    std::string detail2;
    float detailBlendLevel = 0.5f;  // DETAIL, DETAIL_BLENDED
    std::uint32_t detailFactor = 0; // the level as a TFACTOR byte, replicated
    std::string bump;               // BUMP
    float reflectivity = 0.125f;    // ENV
    EnvMapType envMapType = EnvMapType::Uniform;
    // ANIMATED (AnimatedMaterial+0xb4..+0xcc)
    std::int32_t animMaxFrameNum = 64;
    std::int32_t animLoops = -1;
    bool animBlendFrames = true;
    bool animPlaying = true;
    float animRateMin = 1.0f;
    float animRateMax = 1.0f;
    float animRandomStart = 0.0f;
    // The loader draws from the game's random stream when these keys scan
    // (MTRandom::RandFloat): the starting rate min + rand(max - min), then the
    // start time clock + rand(animRandomStart). The runtime repeats the draws.
    bool animRateScanned = false;
    bool animRandomStartScanned = false;

    // ANIMATED: the frame textures the loader tries, "<base name> 01<ext>" ..
    // "<base name> NN<ext>" (sprintf "%s %02d%s", the base's folder dropped);
    // frames that do not load are skipped. animFrame(i) names frame i (1 to
    // animMaxFrameNum, the loop the runtime repeats); animFrames() lists them,
    // OpenMA: at most kMaxListedAnimFrames (retail files ask for 64 at most;
    // a corrupt count would otherwise allocate without bound).
    static constexpr std::int32_t kMaxListedAnimFrames = 4096;
    std::string animFrame(std::int32_t i) const;
    std::vector<std::string> animFrames() const;
};

// MA 0x3aa70 MaterialManager::LoadMaterialFile: MA 0x3a7f0
// MaterialFactory::CreateFromIni (FindSection("[material]"), type " %s"
// compared exactly, case and all) and MA 0x3cf40 mgMaterial::Load. On
// failure `error` says which read failed, as the original would have.
std::optional<MaterialDesc> readMaterial(IniFile& ini, std::string* error = nullptr);
std::optional<MaterialDesc> readMaterial(std::span<const std::byte> file, std::string* error = nullptr);

// MA 0x3efa0: the alpha depth the engine gives a texture by its D3DFORMAT
// (picD3DFormat): 1 for A1R5G5B5 and DXT1, 4 for A4R4G4B4 and DXT2/3, 8 for
// A8R8G8B8 and DXT4/5, 0 for everything else, the linear formats included.
int textureAlphaBits(std::uint32_t d3dFormat);

// The type's PostLoad (mgMaterial vtable +0x58), which needs the base
// texture: MA 0x3fd20 (BASE, BUMP, DETAIL) and 0x43640 (ENV, unless
// modulated) switch a material with normal blending to alpha blending, Z
// write kept and opacity 1, when the base texture has more than one alpha
// bit; MA 0x444a0 (DETAIL_BLENDED) turns Z write on; the others do nothing.
void applyPostLoad(MaterialDesc& material, int baseTextureAlphaBits);

} // namespace ma::fmt
