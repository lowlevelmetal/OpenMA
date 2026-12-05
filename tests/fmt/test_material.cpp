// Materials (.mat): the loader's reads, the render state they build and the
// type-specific keys.
#include "fmt/Material.h"

#include <gtest/gtest.h>

#include <span>
#include <string>
#include <string_view>

using namespace ma::fmt;

namespace {

std::optional<MaterialDesc> load(std::string_view text, std::string* error = nullptr) {
    return readMaterial(std::as_bytes(std::span(text.data(), text.size())), error);
}

// A retail-shaped BASE material (file_version 2).
std::string baseMaterial(std::string_view extra = "", std::string_view type = "BASE") {
    return std::string(
               "[fileinfo]\r\nfile_version    = 2\r\nunique\t\t= yes\r\n;MAXPort version 1.16.0.110\r\n\r\n"
               "[material]\r\ntype       = ") +
           std::string(type) +
           "\r\nname           = \"expl_test\"\r\namb_color      = 88, 16, 16\r\n"
           "diff_color     = 170, 145, 112\r\nselfillum_color= 0, 0, 200\r\nshininess     = 20\r\n"
           "shin_strength = 0.5\r\nspec_color    = 229, 229, 229\r\nopacity       = 1\r\n"
           "two_sided     = true\r\nshading       = none\r\nblending      = additive\r\n"
           "base             = \"textures/lightray_LG.tif\"\r\nbase_tiling        = U_WRAP | V_MIRROR\r\n"
           "base_mipmapping  = yes\r\nbase_mipmap_bias = -0.5\r\n" +
           std::string(extra);
}

} // namespace

// MA 0x3cf40 mgMaterial::Load with the common parsers and BASE's MA 0x40070.
TEST(Material, BaseMaterialReadsEveryKey) {
    std::string error;
    const auto m = load(baseMaterial(), &error);
    ASSERT_TRUE(m) << error;
    EXPECT_EQ(m->type, MaterialType::Base);
    EXPECT_EQ(m->fileVersion, 2.0f);
    EXPECT_TRUE(m->unique);
    EXPECT_EQ(m->diffuseColor, (Rgb8{170, 145, 112}));
    // MA 0x3c5c0: * 1/255; MA 0x3c610: * 1/510; MA 0x3c660: * strength * 1/255.
    EXPECT_FLOAT_EQ(m->baseDiffuse[0], 170.0f / 255.0f);
    EXPECT_FLOAT_EQ(m->d3dEmissive[2], 200.0f / 510.0f);
    EXPECT_EQ(m->d3dEmissive[0], 0.0f);
    EXPECT_FLOAT_EQ(m->d3dSpecular[1], 229.0f * 0.5f / 255.0f);
    EXPECT_EQ(m->d3dPower, 20.0f);
    // The D3D diffuse and ambient keep the constructor's values.
    EXPECT_EQ(m->d3dDiffuse[3], 0.5f);
    EXPECT_EQ(m->d3dAmbient[0], 1.0f);
    // shading none: bits 0-1 = 1; additive: bits 2-4 = 3, no Z write; two-sided bit 9.
    EXPECT_EQ(m->state.shading(), 1u);
    EXPECT_EQ(m->state.blend(), 3u);
    EXPECT_FALSE(m->state.zWrite());
    EXPECT_TRUE(m->state.twoSided());
    EXPECT_EQ(m->state.bits, 0x22du);
    EXPECT_EQ(m->state.mask, 0x177u);
    EXPECT_EQ(m->state.opacity, 1.0f);
    EXPECT_EQ(m->base, "textures/lightray_LG.tif");
    EXPECT_EQ(m->tilingU, Tiling::Wrap);
    EXPECT_EQ(m->tilingV, Tiling::Mirror);
    EXPECT_TRUE(m->mipmapping);
    EXPECT_EQ(m->mipmapBias, -0.5f);
}

// MA 0x3a7f0 MaterialFactory::CreateFromIni compares the type exactly.
TEST(Material, TheTypeIsComparedExactly) {
    std::string error;
    EXPECT_FALSE(load(baseMaterial("", "base"), &error));
    EXPECT_NE(error.find("unknown type"), std::string::npos);
    EXPECT_FALSE(load(baseMaterial("", "Base")));
    EXPECT_FALSE(load(baseMaterial("", "DETAILS")));
    EXPECT_TRUE(load(baseMaterial("", "BASE\t\t")));
}

// Without [fileinfo] the version is 1.0: no specular, no two_sided.
TEST(Material, VersionOneReadsNeitherSpecularNorTwoSided) {
    const std::string text = "[material]\r\ntype = SOLID\r\ndiff_color = 1, 2, 3\r\nshininess = 5\r\n"
                             "shading = flat\r\nblending = alpha\r\nopacity = 0.25\r\n";
    std::string error;
    const auto m = load(text, &error);
    ASSERT_TRUE(m) << error;
    EXPECT_EQ(m->fileVersion, 1.0f);
    EXPECT_FALSE(m->shininess);
    EXPECT_FALSE(m->twoSided);
    EXPECT_EQ(m->d3dPower, 0.0f);
    EXPECT_EQ(m->state.shading(), 2u);
    EXPECT_EQ(m->state.blend(), 2u);
    EXPECT_FALSE(m->state.zWrite());
    EXPECT_EQ(m->state.opacity, 0.25f);
}

TEST(Material, VersionTwoNeedsTwoSided) {
    std::string text = baseMaterial();
    text.replace(text.find("two_sided"), 9, "one_sided");
    std::string error;
    EXPECT_FALSE(load(text, &error));
    EXPECT_NE(error.find("two_sided"), std::string::npos);
}

// MA 0x50a20 IniFile::GetFileVersion gives 0 for [fileinfo] without a
// file_version, which mgMaterial::Load refuses.
TEST(Material, FileInfoWithoutAVersionFails) {
    std::string text = baseMaterial();
    text.replace(text.find("file_version"), 12, "file_versio_");
    EXPECT_FALSE(load(text));
}

// MA 0x3cc40: opacity is read with the blending; without it the material
// fails, and a value outside 0..1 is ignored (MA 0x3c330).
TEST(Material, OpacityIsRequiredAndRangeChecked) {
    std::string text = baseMaterial();
    text.replace(text.find("opacity"), 7, "opaqity");
    EXPECT_FALSE(load(text));

    text = baseMaterial();
    text.replace(text.find("opacity       = 1"), 17, "opacity       = 1.5");
    const auto m = load(text);
    ASSERT_TRUE(m);
    EXPECT_EQ(m->opacityKey, 1.5f);
    EXPECT_EQ(m->state.opacity, 0.5f);
    EXPECT_EQ(m->state.mask & matstate::kHasOpacity, 0u);
}

// The engine INI drops a last line without a CR: here it is the opacity, so
// the material does not load (census.md 5.1 counts 12 retail files losing a
// key this way; none loses a required one).
TEST(Material, ADroppedLastLineCanFailAMaterial) {
    const std::string ok = "[material]\r\ntype = SOLID\r\ndiff_color = 1, 2, 3\r\nshading = flat\r\n"
                           "blending = alpha\r\nopacity = 0.25\r\n";
    EXPECT_TRUE(load(ok));
    EXPECT_FALSE(load(ok.substr(0, ok.size() - 2)));
}

TEST(Material, NoShininessNoSpecular) {
    std::string text = baseMaterial();
    text.replace(text.find("shininess     = 20"), 18, "shininess     = 0 ");
    text.replace(text.find("shin_strength"), 13, "shin_strengtx");
    const auto m = load(text);
    ASSERT_TRUE(m);
    EXPECT_EQ(m->shininess, 0.0f);
    EXPECT_FALSE(m->specularColor);
    EXPECT_EQ(m->d3dSpecular[0], 0.0f);
    EXPECT_EQ(m->d3dSpecular[3], 1.0f);
}

// Unknown shading or blending words are logged and change nothing.
TEST(Material, UnknownWordsKeepTheDefaults) {
    std::string text = baseMaterial();
    text.replace(text.find("shading       = none"), 20, "shading       = phong");
    text.replace(text.find("blending      = additive"), 24, "blending      = Alpha");
    const auto m = load(text);
    ASSERT_TRUE(m);
    EXPECT_EQ(m->state.shading(), 3u); // the default, gouraud
    EXPECT_EQ(m->state.blend(), 2u);   // "Alpha" matches without case
}

// MA 0x3fbe0: strstr for each name in turn, the later wins; the older key
// `tiling` is not read.
TEST(Material, TilingLaterNamesWin) {
    std::string text = baseMaterial();
    text.replace(text.find("U_WRAP | V_MIRROR"), 17, "U_CLAMP | U_WRAP | V_CLAMP");
    auto m = load(text);
    ASSERT_TRUE(m);
    EXPECT_EQ(m->tilingU, Tiling::Clamp);
    EXPECT_EQ(m->tilingV, Tiling::Clamp);

    text = baseMaterial();
    text.replace(text.find("base_tiling"), 11, "tiling     ");
    m = load(text);
    ASSERT_TRUE(m);
    EXPECT_FALSE(m->hasTiling);
    EXPECT_EQ(m->tilingV, Tiling::Wrap);
}

TEST(Material, MipmappingIsOffForAnyWordStartingWithNo) {
    for (const auto& [word, expected] :
         {std::pair{"no", false}, {"nope", false}, {"yes", true}, {"No", true}}) {
        std::string text = baseMaterial();
        text.replace(text.find("base_mipmapping  = yes"), 22, std::string("base_mipmapping  = ") + word);
        const auto m = load(text);
        ASSERT_TRUE(m);
        EXPECT_EQ(m->mipmapping, expected) << word;
    }
}

// MA 0x44e80 DetailMaterial: detail_blend compared exactly; the level as a
// TFACTOR byte (MA 0x44db0: ftol(level * 255.0) in every byte).
TEST(Material, DetailBlendAndFactor) {
    const std::string head = "[material]\r\ntype = DETAIL\r\ndiff_color = 1, 2, 3\r\nshading = flat\r\n"
                             "blending = normal\r\nopacity = 1\r\nbase = \"a.tif\"\r\ndetail = \"b.tif\"\r\n";
    auto m = load(head + "detail_blend = modulate\r\ndetail_blend_level = 0.25\r\n");
    ASSERT_TRUE(m);
    EXPECT_EQ(m->detail, "b.tif");
    EXPECT_EQ(m->detailBlend, DetailBlend::Modulate);
    EXPECT_EQ(m->detailFactor, 0x3f3f3f3fu);
    m = load(head + "detail_blend = Modulate\r\n");
    ASSERT_TRUE(m);
    EXPECT_EQ(m->detailBlend, DetailBlend::AlphaBlend); // the default stays
    EXPECT_EQ(m->detailFactor, 0x7f7f7f7fu);            // level 0.5
    m = load(head + "detail_blend = colorblend\r\ndetail_blend_level = 2\r\n");
    ASSERT_TRUE(m);
    EXPECT_EQ(m->detailBlend, DetailBlend::ColorBlend);
    EXPECT_EQ(m->detailFactor, 0xfefefefeu); // 510 & 0xff
    std::string error;
    EXPECT_FALSE(load("[material]\r\ntype = DETAIL\r\ndiff_color = 1, 2, 3\r\nshading = flat\r\n"
                      "blending = normal\r\nopacity = 1\r\nbase = \"a.tif\"\r\n",
                      &error));
    EXPECT_NE(error.find("detail"), std::string::npos);
}

TEST(Material, DetailBlendedNeedsBothDetails) {
    const std::string head =
        "[material]\r\ntype = DETAIL_BLENDED\r\ndiff_color = 1, 2, 3\r\nshading = flat\r\n"
        "blending = normal\r\nopacity = 1\r\nbase = \"a.tif\"\r\ndetail_1 = \"b.tif\"\r\n";
    EXPECT_FALSE(load(head));
    const auto m = load(head + "detail_2 = \"c.tif\"\r\ndetail_blend_level = 1\r\n");
    ASSERT_TRUE(m);
    EXPECT_EQ(m->detail2, "c.tif");
    EXPECT_EQ(m->detailFactor, 0xffffffffu);
}

// MA 0x43510 EnvMaterial: EnvMapType sets the pass count.
TEST(Material, EnvironmentMapTypes) {
    const std::string head = "[material]\r\ntype = ENV\r\ndiff_color = 1, 2, 3\r\nshading = flat\r\n"
                             "blending = normal\r\nopacity = 1\r\nbase = \"a.tif\"\r\n";
    auto m = load(head);
    ASSERT_TRUE(m);
    EXPECT_EQ(m->envMapType, EnvMapType::Uniform);
    EXPECT_EQ(m->reflectivity, 0.125f);
    m = load(head + "EnvMapType = Masked\r\nReflectivity = 0.4\r\n");
    ASSERT_TRUE(m);
    EXPECT_EQ(m->envMapType, EnvMapType::Masked);
    EXPECT_EQ(m->passCount, 2u);
    EXPECT_EQ(m->reflectivity, 0.4f);
    m = load(head + "envMapType = modulated\r\n");
    ASSERT_TRUE(m);
    EXPECT_EQ(m->envMapType, EnvMapType::Modulated);
    EXPECT_EQ(m->passCount, 1u);
    m = load(head + "EnvMapType = shiny\r\n");
    ASSERT_TRUE(m);
    EXPECT_EQ(m->envMapType, EnvMapType::Uniform);
}

TEST(Material, BumpNeedsABumpMapAndTwoPasses) {
    const std::string head = "[material]\r\ntype = BUMP\r\ndiff_color = 1, 2, 3\r\nshading = flat\r\n"
                             "blending = normal\r\nopacity = 1\r\nbase = \"a.tif\"\r\n";
    EXPECT_FALSE(load(head));
    const auto m = load(head + "bump = \"n.tif\"\r\n");
    ASSERT_TRUE(m);
    EXPECT_EQ(m->bump, "n.tif");
    EXPECT_EQ(m->passCount, 2u);
}

// MA 0x43050 AnimatedMaterial: defaults from MA 0x42e60, frames "%s %02d%s"
// without the base's folder.
TEST(Material, AnimatedDefaultsAndFrames) {
    const std::string head = "[material]\r\ntype = ANIMATED\r\ndiff_color = 1, 2, 3\r\nshading = flat\r\n"
                             "blending = normal\r\nopacity = 1\r\nbase = \"fx/leaves.tif\"\r\n";
    auto m = load(head);
    ASSERT_TRUE(m);
    EXPECT_EQ(m->animMaxFrameNum, 64);
    EXPECT_EQ(m->animLoops, -1);
    EXPECT_TRUE(m->animBlendFrames);
    EXPECT_TRUE(m->animPlaying);
    EXPECT_FALSE(m->animRateScanned);
    EXPECT_FALSE(m->animRandomStartScanned);
    m = load(head + "animMaxFrameNum = 3\r\nanimLoops = 2\r\nanimBlendFrames = 0\r\nanimRate = .4 - .7\r\n"
                    "animPlaying = false\r\nanimRandomStart = 500\r\n");
    ASSERT_TRUE(m);
    EXPECT_EQ(m->animLoops, 2);
    EXPECT_FALSE(m->animBlendFrames);
    EXPECT_FALSE(m->animPlaying);
    EXPECT_TRUE(m->animRateScanned);
    EXPECT_EQ(m->animRateMin, 0.4f);
    EXPECT_EQ(m->animRateMax, 0.7f);
    EXPECT_EQ(m->animRandomStart, 500.0f);
    EXPECT_EQ(m->animFrames(), (std::vector<std::string>{"leaves 01.tif", "leaves 02.tif", "leaves 03.tif"}));
    EXPECT_EQ(m->animFrame(123), "leaves 123.tif");
    // OpenMA: a corrupt frame count lists a bounded number of names.
    m = load(head + "animMaxFrameNum = 2000000000\r\n");
    ASSERT_TRUE(m);
    EXPECT_EQ(m->animMaxFrameNum, 2000000000);
    EXPECT_EQ(m->animFrames().size(), static_cast<std::size_t>(MaterialDesc::kMaxListedAnimFrames));
    // Only a minimum: the maximum stays 1.
    m = load(head + "animRate = .5\r\n");
    ASSERT_TRUE(m);
    EXPECT_EQ(m->animRateMin, 0.5f);
    EXPECT_EQ(m->animRateMax, 1.0f);
}

// MA 0x3efa0 and the PostLoads MA 0x3fd20, 0x43640, 0x444a0.
TEST(Material, PostLoadTurnsAlphaTexturesToAlphaBlending) {
    EXPECT_EQ(textureAlphaBits(0x0c), 1); // DXT1
    EXPECT_EQ(textureAlphaBits(0x0e), 4); // DXT3
    EXPECT_EQ(textureAlphaBits(0x0f), 8); // DXT5
    EXPECT_EQ(textureAlphaBits(0x06), 8); // A8R8G8B8
    EXPECT_EQ(textureAlphaBits(0x12), 0); // LIN_A8R8G8B8: not counted
    EXPECT_EQ(textureAlphaBits(0x05), 0); // R5G6B5

    const std::string head = "[material]\r\ntype = BASE\r\ndiff_color = 1, 2, 3\r\nshading = flat\r\n"
                             "opacity = 0.5\r\nbase = \"a.tif\"\r\n";
    auto m = load(head + "blending = normal\r\n");
    ASSERT_TRUE(m);
    applyPostLoad(*m, 1);
    EXPECT_EQ(m->state.blend(), 1u); // DXT1 alpha is one bit: unchanged
    applyPostLoad(*m, 8);
    EXPECT_EQ(m->state.blend(), 2u);
    EXPECT_TRUE(m->state.zWrite());
    EXPECT_EQ(m->state.opacity, 1.0f);

    m = load(head + "blending = additive\r\n");
    ASSERT_TRUE(m);
    applyPostLoad(*m, 8);
    EXPECT_EQ(m->state.blend(), 3u);

    m = load("[material]\r\ntype = ENV\r\ndiff_color = 1, 2, 3\r\nshading = flat\r\nblending = normal\r\n"
             "opacity = 1\r\nbase = \"a.tif\"\r\nEnvMapType = modulated\r\n");
    ASSERT_TRUE(m);
    applyPostLoad(*m, 8);
    EXPECT_EQ(m->state.blend(), 1u);

    m = load(
        "[material]\r\ntype = DETAIL_BLENDED\r\ndiff_color = 1, 2, 3\r\nshading = flat\r\n"
        "blending = alpha\r\nopacity = 1\r\nbase = \"a.tif\"\r\ndetail_1 = \"b\"\r\ndetail_2 = \"c\"\r\n");
    ASSERT_TRUE(m);
    EXPECT_FALSE(m->state.zWrite());
    applyPostLoad(*m, 0);
    EXPECT_TRUE(m->state.zWrite());
}
