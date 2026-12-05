#include "fmt/Material.h"

#include "core/StringUtil.h"
#include "fmt/EnginePath.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <format>
#include <utility>

namespace ma::fmt {
namespace {

constexpr std::string_view kQuoted = " \"%[^\"]";
constexpr std::string_view kColor = " %i, %i, %i";

// The float constants the colour setters multiply by: 1/255 (0x2e97f4) and
// 1/510 for the self-illumination colour.
const float kInv255 = std::bit_cast<float>(0x3b808081u);
const float kInv510 = std::bit_cast<float>(0x3b008081u);

std::optional<MaterialDesc> fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
    return std::nullopt;
}

Rgb8 rgbOf(int r, int g, int b) {
    // The parsers keep the low byte of each %i.
    return Rgb8{static_cast<std::uint8_t>(r), static_cast<std::uint8_t>(g), static_cast<std::uint8_t>(b)};
}

// The C runtime's _ftol (MA 0x1d0a50, replaced): truncation to a 64-bit
// integer, of which the callers keep the low 32 bits; NaN and values out of
// range give the integer indefinite 0x8000000000000000.
std::uint32_t ftolLow32(double x) {
    if (!(x > -9223372036854775808.0 && x < 9223372036854775808.0))
        return 0;
    return static_cast<std::uint32_t>(static_cast<std::uint64_t>(static_cast<std::int64_t>(x)));
}

// MA 0x44db0 / 0x444b0: the blend level as a TFACTOR, ftol(level * 255.0)
// in every byte.
std::uint32_t levelFactor(float level) {
    const std::uint32_t v = ftolLow32(static_cast<double>(level) * 255.0);
    const std::uint32_t b = v & 0xff;
    return ((v << 8 | b) << 8 | b) << 8 | b;
}

// MA 0x3fbe0 BaseMaterial::ParseTiling (also 0x433d0 for ENV and 0x42370 for
// ANIMATED, the same code at other offsets): strstr for each name in turn, so
// a later match overrides an earlier one (CLAMP over MIRROR over WRAP).
bool parseTiling(IniFile& ini, MaterialDesc& m) {
    const auto value = ini.findKey("base_tiling");
    if (!value)
        return false;
    const auto has = [&](std::string_view s) { return value->find(s) != std::string_view::npos; };
    if (has("U_WRAP"))
        m.tilingU = Tiling::Wrap;
    if (has("U_MIRROR"))
        m.tilingU = Tiling::Mirror;
    if (has("U_CLAMP"))
        m.tilingU = Tiling::Clamp;
    if (has("V_WRAP"))
        m.tilingV = Tiling::Wrap;
    if (has("V_MIRROR"))
        m.tilingV = Tiling::Mirror;
    if (has("V_CLAMP"))
        m.tilingV = Tiling::Clamp;
    m.hasTiling = true;
    return true;
}

// base_mipmapping (" %s", off when the word starts with "no") and
// base_mipmap_bias (" %f"), as BASE (MA 0x40070) and ANIMATED (MA 0x43050)
// read them.
void parseMipmapping(IniFile& ini, MaterialDesc& m) {
    std::string word;
    if (ini.scan("base_mipmapping", " %s", &word) != 0 && word.starts_with("no"))
        m.mipmapping = false;
    ini.scan("base_mipmap_bias", " %f", &m.mipmapBias);
}

// MA 0x3c970 mgMaterial::ParseDiffuse, with the setters MA 0x3c5c0
// (diffuse, * 1/255) and MA 0x3c610 (self-illumination into the emissive
// colour, * 1/510).
bool parseDiffuse(IniFile& ini, MaterialDesc& m) {
    int r = 0, g = 0, b = 0;
    if (ini.scan("diff_color", kColor, &r, &g, &b) != 3)
        return false;
    m.diffuseColor = rgbOf(r, g, b);
    m.baseDiffuse = {static_cast<float>(static_cast<double>(m.diffuseColor.r) * kInv255),
                     static_cast<float>(static_cast<double>(m.diffuseColor.g) * kInv255),
                     static_cast<float>(static_cast<double>(m.diffuseColor.b) * kInv255)};
    if (ini.scan("selfillum_color", kColor, &r, &g, &b) == 3) {
        const Rgb8 c = rgbOf(r, g, b);
        m.selfIllumColor = c;
        m.d3dEmissive[0] = static_cast<float>(static_cast<double>(c.r) * kInv510);
        m.d3dEmissive[1] = static_cast<float>(static_cast<double>(c.g) * kInv510);
        m.d3dEmissive[2] = static_cast<float>(static_cast<double>(c.b) * kInv510);
    }
    return true;
}

// MA 0x3ca30 mgMaterial::ParseSpecular, with the setter MA 0x3c660:
// specular = colour * strength * 1/255 (in that order), power = shininess.
bool parseSpecular(IniFile& ini, MaterialDesc& m) {
    float shininess = 0.0f;
    if (ini.scan("shininess", " %f", &shininess) == 0)
        return false;
    m.shininess = shininess;
    if (shininess <= 0.0f)
        return true;
    float strength = 0.0f;
    int r = 0, g = 0, b = 0;
    if (ini.scan("shin_strength", " %f", &strength) == 0)
        return false;
    m.shinStrength = strength;
    if (ini.scan("spec_color", kColor, &r, &g, &b) != 3)
        return false;
    const Rgb8 c = rgbOf(r, g, b);
    m.specularColor = c;
    const double s = strength;
    m.d3dSpecular[0] = static_cast<float>(static_cast<double>(c.r) * s * kInv255);
    m.d3dSpecular[1] = static_cast<float>(static_cast<double>(c.g) * s * kInv255);
    m.d3dPower = shininess;
    m.d3dSpecular[2] = static_cast<float>(static_cast<double>(c.b) * s * kInv255);
    return true;
}

// MA 0x3cb00 mgMaterial::ParseTwoSided
bool parseTwoSided(IniFile& ini, MaterialDesc& m) {
    bool twoSided = false;
    if (!ini.getBool("two_sided", twoSided))
        return false;
    m.twoSided = twoSided;
    m.state.bits = (m.state.bits & ~matstate::kTwoSided) | (twoSided ? matstate::kTwoSided : 0);
    m.state.mask |= matstate::kHasTwoSided;
    return true;
}

// MA 0x3cb60 mgMaterial::ParseShading
bool parseShading(IniFile& ini, MaterialDesc& m) {
    bool found = false;
    if (ini.scan("shading", " %s", &m.shading) != 0) {
        found = true;
        if (str::iequals(m.shading, "gouraud")) {
            m.state.bits |= 3;
            m.state.mask |= matstate::kHasShading;
        } else if (str::iequals(m.shading, "flat")) {
            m.state.bits = (m.state.bits & ~1u) | 2;
            m.state.mask |= matstate::kHasShading;
        } else if (str::iequals(m.shading, "none")) {
            m.state.bits = (m.state.bits & ~2u) | 1;
            m.state.mask |= matstate::kHasShading;
        }
        // (anything else is logged and leaves the shading as it was)
    }
    bool correct = false;
    if (ini.getBool("correct_shading", correct))
        m.correctShading = correct;
    return found;
}

// MA 0x3cc40 mgMaterial::ParseBlending, opacity included: a material
// without an opacity key fails.
bool parseBlending(IniFile& ini, MaterialDesc& m) {
    if (ini.scan("blending", " %s", &m.blending) == 0)
        return false;
    std::uint32_t& bits = m.state.bits;
    if (str::iequals(m.blending, "normal")) {
        bits = (bits & 0xffffffe7u) | 0x404; // normal, Z write
        m.state.mask |= 0x102;
    } else if (str::iequals(m.blending, "alpha")) {
        bits = (bits & 0xfffffbebu) | 0x8; // alpha, no Z write
        m.state.mask |= 0x102;
    } else if (str::iequals(m.blending, "additive")) {
        bits = (bits & 0xfffffbefu) | 0xc;
        m.state.mask |= 0x102;
    } else if (str::iequals(m.blending, "subtractive")) {
        bits = (bits & 0xfffffbf3u) | 0x10;
        m.state.mask |= 0x102;
    }
    // (anything else is logged and leaves the blending as it was)
    float opacity = 0.0f;
    if (ini.scan("opacity", " %f", &opacity) == 0)
        return false;
    m.opacityKey = opacity;
    m.state.setAlpha(opacity);
    return true;
}

// The texture keys, ` "%[^"]`; the original loads each texture right after
// reading its name and fails the material when it does not load.
bool scanTexture(IniFile& ini, std::string_view key, std::string& out) {
    return ini.scan(key, kQuoted, &out) != 0;
}

// The per-type ParseParams (mgMaterial vtable +0x54).
bool parseParams(IniFile& ini, MaterialDesc& m, std::string* error) {
    const auto missing = [&](std::string_view key) {
        if (error)
            *error = std::format("material: {} without a {} key", materialTypeName(m.type), key);
        return false;
    };
    switch (m.type) {
    case MaterialType::Solid:
    case MaterialType::Internal:
        return true;         // MA 0x71750: nothing to read
    case MaterialType::Base: // MA 0x40070
        if (!scanTexture(ini, "base", m.base))
            return missing("base");
        parseTiling(ini, m);
        parseMipmapping(ini, m);
        return true;
    case MaterialType::Detail: { // MA 0x44e80
        if (!scanTexture(ini, "base", m.base))
            return missing("base");
        if (!scanTexture(ini, "detail", m.detail))
            return missing("detail");
        std::string blend;
        if (ini.scan("detail_blend", " %s", &blend) != 0) {
            // Compared exactly (repe cmpsb), not with _stricmp.
            if (blend == "modulate")
                m.detailBlend = DetailBlend::Modulate;
            else if (blend == "alphablend")
                m.detailBlend = DetailBlend::AlphaBlend;
            else if (blend == "colorblend")
                m.detailBlend = DetailBlend::ColorBlend;
        }
        ini.scan("detail_blend_level", " %f", &m.detailBlendLevel);
        m.detailFactor = levelFactor(m.detailBlendLevel); // MA 0x44db0
        return true;
    }
    case MaterialType::DetailBlended: // MA 0x445a0
        if (!scanTexture(ini, "base", m.base))
            return missing("base");
        if (!scanTexture(ini, "detail_1", m.detail1))
            return missing("detail_1");
        if (!scanTexture(ini, "detail_2", m.detail2))
            return missing("detail_2");
        ini.scan("detail_blend_level", " %f", &m.detailBlendLevel);
        m.detailFactor = levelFactor(m.detailBlendLevel); // MA 0x444b0
        return true;
    case MaterialType::Bump: // MA 0x43d80
        if (!scanTexture(ini, "base", m.base))
            return missing("base");
        if (!scanTexture(ini, "bump", m.bump))
            return missing("bump");
        return true;
    case MaterialType::Env: { // MA 0x43510
        if (!scanTexture(ini, "base", m.base))
            return missing("base");
        parseTiling(ini, m);
        ini.scan("reflectivity", "%f", &m.reflectivity);
        std::string type;
        m.envMapType = EnvMapType::Uniform;
        m.passCount = 1;
        if (ini.scan("EnvMapType", " %s", &type) != 0) {
            if (str::iequals(type, "masked")) {
                m.envMapType = EnvMapType::Masked;
                m.passCount = 2;
            } else if (str::iequals(type, "modulated")) {
                m.envMapType = EnvMapType::Modulated;
            }
        }
        return true;
    }
    case MaterialType::Animated: { // MA 0x43050
        if (!scanTexture(ini, "base", m.base))
            return missing("base");
        ini.scan("animMaxFrameNum", "%d", &m.animMaxFrameNum);
        ini.scan("animLoops", "%d", &m.animLoops);
        ini.getBool("animBlendFrames", m.animBlendFrames);
        ini.getBool("animPlaying", m.animPlaying);
        m.animRateScanned = ini.scan("animRate", " %f - %f", &m.animRateMin, &m.animRateMax) != 0;
        m.animRandomStartScanned = ini.scan("animRandomStart", " %f", &m.animRandomStart) != 0;
        parseTiling(ini, m);
        parseMipmapping(ini, m);
        return true;
    }
    }
    return false;
}

} // namespace

std::string_view materialTypeName(MaterialType type) {
    switch (type) {
    case MaterialType::Solid:
        return "SOLID";
    case MaterialType::Base:
        return "BASE";
    case MaterialType::Detail:
        return "DETAIL";
    case MaterialType::DetailBlended:
        return "DETAIL_BLENDED";
    case MaterialType::Bump:
        return "BUMP";
    case MaterialType::Env:
        return "ENV";
    case MaterialType::Animated:
        return "ANIMATED";
    case MaterialType::Internal:
        return "internal";
    }
    return "?";
}

// MA 0x3c330 RenderState::SetAlpha
bool MaterialRenderState::setAlpha(float alpha) {
    if (0.0f <= alpha && alpha <= 1.0f) {
        opacity = alpha;
        mask |= matstate::kHasOpacity;
        return true;
    }
    return false;
}

std::string MaterialDesc::animFrame(std::int32_t i) const {
    // MA 0x43050: Path::Split(base, no folder, name, no drive, extension).
    const SplitPath parts = splitPath(base);
    return std::format("{} {:02}{}", parts.name, i, parts.ext);
}

std::vector<std::string> MaterialDesc::animFrames() const {
    std::vector<std::string> out;
    if (type != MaterialType::Animated)
        return out;
    const std::int32_t last = std::min(animMaxFrameNum, kMaxListedAnimFrames);
    for (std::int32_t i = 1; i <= last; ++i)
        out.push_back(animFrame(i));
    return out;
}

// MA 0x3aa70 MaterialManager::LoadMaterialFile
std::optional<MaterialDesc> readMaterial(IniFile& ini, std::string* error) {
    MaterialDesc m;
    // MA 0x3a7f0 MaterialFactory::CreateFromIni
    if (!ini.findSection("[material]"))
        return fail(error, "material: no [material] section");
    std::string type;
    if (ini.scan("type", " %s", &type) == 0)
        return fail(error, "material: no type key");
    if (type == "BASE")
        m.type = MaterialType::Base;
    else if (type == "SOLID")
        m.type = MaterialType::Solid;
    else if (type == "DETAIL")
        m.type = MaterialType::Detail;
    else if (type == "DETAIL_BLENDED")
        m.type = MaterialType::DetailBlended;
    else if (type == "BUMP")
        m.type = MaterialType::Bump;
    else if (type == "ENV")
        m.type = MaterialType::Env;
    else if (type == "ANIMATED")
        m.type = MaterialType::Animated;
    else
        return fail(error, std::format("material: unknown type \"{}\"", type));
    // The class constructors' differences from mgMaterial's defaults.
    if (m.type == MaterialType::Bump)
        m.passCount = 2; // MA 0x43ba0

    // MA 0x3cf40 mgMaterial::Load
    // MA 0x50a20 IniFile::GetFileVersion: 1.0 without [fileinfo], 0 when the
    // section has no file_version.
    float version = 1.0f;
    if (ini.findSection("[fileinfo]")) {
        version = 0.0f;
        ini.scan("file_version", " %f", &version);
    }
    m.fileVersion = version;
    if (version == 0.0f)
        return fail(error, "material: [fileinfo] without a file_version");
    if (ini.findSection("[fileinfo]")) {
        bool unique = false;
        ini.getBool("unique", unique);
        m.unique = unique;
    }
    if (!ini.findSection("[material]"))
        return fail(error, "material: no [material] section");
    if (!parseDiffuse(ini, m))
        return fail(error, "material: no diff_color with three values");
    if (2.0f <= version) {
        if (!parseSpecular(ini, m))
            return fail(error, "material: shininess, shin_strength or spec_color missing");
        if (!parseTwoSided(ini, m))
            return fail(error, "material: no two_sided key (file_version 2 needs one)");
    }
    if (!parseShading(ini, m))
        return fail(error, "material: no shading key");
    if (!parseBlending(ini, m))
        return fail(error, "material: no blending or opacity key");
    std::string message;
    if (!parseParams(ini, m, &message))
        return fail(error, message);
    return m;
}

std::optional<MaterialDesc> readMaterial(std::span<const std::byte> file, std::string* error) {
    IniFile ini;
    ini.parse(file);
    return readMaterial(ini, error);
}

// MA 0x3efa0
int textureAlphaBits(std::uint32_t d3dFormat) {
    switch (d3dFormat) {
    case 0x02: // A1R5G5B5
    case 0x0c: // DXT1
        return 1;
    case 0x04: // A4R4G4B4
    case 0x0e: // DXT2/3
        return 4;
    case 0x06: // A8R8G8B8
    case 0x0f: // DXT4/5
        return 8;
    default:
        return 0;
    }
}

// MA 0x3fd20 (BASE, BUMP, DETAIL), 0x43640 (ENV), 0x444a0 (DETAIL_BLENDED)
void applyPostLoad(MaterialDesc& m, int baseTextureAlphaBits) {
    MaterialRenderState& s = m.state;
    switch (m.type) {
    case MaterialType::Base:
    case MaterialType::Bump:
    case MaterialType::Detail:
    case MaterialType::Env: {
        if (m.type == MaterialType::Env && m.envMapType == EnvMapType::Modulated)
            return;
        const std::uint32_t blend = s.blend();
        if (baseTextureAlphaBits > 1 && (blend == 0 || blend == 1)) {
            s.bits = (s.bits & 0xfffffbebu) | 0x8;
            s.mask |= 0x102;
            s.setAlpha(1.0f);
            s.bits |= matstate::kZWrite;
            s.mask |= matstate::kHasZWrite;
        }
        return;
    }
    case MaterialType::DetailBlended:
        s.bits |= matstate::kZWrite;
        s.mask |= matstate::kHasZWrite;
        return;
    default:
        return;
    }
}

} // namespace ma::fmt
