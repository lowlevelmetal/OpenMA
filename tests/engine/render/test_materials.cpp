// Unit E05: the materials, their manager and render state, the lights, the
// resource cache and the declaration helpers (docs/parity/E05-materials.md).
// Each test names the original function whose rule it checks.
#include "TestData.h"
#include "core/Crc32.h"
#include "core/File.h"
#include "engine/core/ResourceCache.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/materials/AnimatedMaterial.h"
#include "engine/render/materials/BaseMaterial.h"
#include "engine/render/materials/BumpMaterial.h"
#include "engine/render/materials/D3DLight.h"
#include "engine/render/materials/DetailBlendedMaterial.h"
#include "engine/render/materials/DetailMaterial.h"
#include "engine/render/materials/EnvMaterial.h"
#include "engine/render/materials/InternalMaterial.h"
#include "engine/render/materials/MaterialManager.h"
#include "engine/render/materials/SolidMaterial.h"
#include "engine/render/materials/VertexDeclaration.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgTexture.h"
#include "fmt/IniFile.h"
#include "vfs/FileManager.h"
#include "vfs/XdvdfsImage.h"
#include "xgfx/XboxD3D.h"

#include <gtest/gtest.h>

#include <bit>
#include <memory>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;
namespace x = ma::xgfx;

namespace {

// A texture the test renderer hands out by name.
class FakeTexture final : public mgTexture {
public:
    explicit FakeTexture(std::string name) : m_name(std::move(name)) {}
    bool lockRect(void**, std::int32_t*, std::uint32_t) override { return false; }
    bool unlockRect(std::uint32_t) override { return false; }
    bool getSize(std::int32_t* w, std::int32_t* h) override {
        *w = 64;
        *h = 32;
        return true;
    }
    bool isLinear() const override { return false; }
    std::int32_t format() const override { return 0; }
    const char* name() const override { return m_name.c_str(); }
    std::int32_t dataSize() const override { return 0; }
    int refCount() const override { return m_refs; }
    void addRef() override { ++m_refs; }
    int release() override { return --m_refs; }

private:
    std::string m_name;
    int m_refs = 0;
};

// The renderer with a texture lookup that finds every name (unit E04's
// texture manager is pending): the materials' parsers load through it.
class TestRenderer final : public mgD3DRenderer {
public:
    bool findTexture(const char* name, mgTexture** out) override {
        textures.push_back(std::make_unique<FakeTexture>(name));
        textures.back()->addRef();
        *out = textures.back().get();
        return true;
    }
    std::vector<std::unique_ptr<FakeTexture>> textures;
};

struct MaterialFixture : ::testing::Test {
    void SetUp() override {
        delete mgD3DRenderer::current();
        renderer = new TestRenderer();
        RenderStateCache::destroyInstance();
        RenderStateCache::instance().reset(nullptr);
    }
    void TearDown() override {
        manager.reset();
        delete mgD3DRenderer::current();
        RenderStateCache::destroyInstance();
    }
    static const RenderStateCache::Slot& rs(std::uint32_t state) {
        return RenderStateCache::instance().renderState(state);
    }
    static std::uint32_t tss(std::uint32_t stage, std::uint32_t type) {
        return RenderStateCache::instance().stageState(stage, type).value;
    }
    mgMaterial* loadText(std::string_view text) {
        fmt::IniFile ini;
        ini.parse(crlf(text));
        mgMaterial* material = manager->createFromIni(ini);
        if (material != nullptr && !material->load(ini)) {
            delete material;
            return nullptr;
        }
        return material;
    }
    static std::string crlf(std::string_view lines) {
        std::string text;
        for (char c : lines) {
            if (c == '\n')
                text += '\r';
            text += c;
        }
        return text;
    }

    TestRenderer* renderer = nullptr;
    std::unique_ptr<MaterialManager> manager = std::make_unique<MaterialManager>(nullptr);
};

const char* const kSolid = R"([fileinfo]
file_version = 2
[material]
name = "solid"
type = SOLID
amb_color = 0, 0, 0
diff_color = 255, 128, 0
shininess = 0
two_sided = yes
shading = flat
blending = additive
opacity = 0.25
)";

const char* const kBase = R"([fileinfo]
file_version = 2
unique = yes
[material]
type = BASE
diff_color = 10, 20, 30
selfillum_color = 255, 0, 51
shininess = 2.5
shin_strength = 0.5
spec_color = 255, 255, 0
two_sided = no
shading = gouraud
correct_shading = true
blending = normal
opacity = 1
base = "rock.tif"
base_tiling = U_MIRROR V_CLAMP
base_mipmapping = no
base_mipmap_bias = -0.5
)";

} // namespace

// MA 0x0003d530, 0x0003d550: the constructor and the defaults.
TEST(MaterialRenderStateRules, ConstructAndDefaults) {
    MaterialRenderState s;
    s.mask = 7;
    s.construct();
    EXPECT_EQ(s.mask, 0u);
    EXPECT_EQ(s.bits, 0u);
    EXPECT_EQ(s.alpha, 0.5f);
    EXPECT_EQ(s.scale, 1.0f);
    s.mask = 0x8;
    EXPECT_TRUE(s.setDefaults());
    EXPECT_EQ(s.mask, 0x11fu) << "ORed into the mask";
    EXPECT_EQ(s.bits, 0x427u);
    EXPECT_FALSE(s.setScale(-0.5f));
    EXPECT_TRUE(s.setScale(2.0f));
    EXPECT_EQ(s.mask & 0x80u, 0x80u);
    EXPECT_EQ(s.scale, 2.0f);
}

// MA 0x0003d570 MaterialRenderState::Merge.
TEST(MaterialRenderStateRules, Merge) {
    MaterialRenderState own;
    own.construct();
    own.setDefaults(); // gouraud, normal, z write, filter field
    own.alpha = 0.5f;
    MaterialRenderState empty;
    empty.construct();
    EXPECT_TRUE(empty.merge(own));
    EXPECT_TRUE(equals(empty, own)) << "an empty state becomes a copy";

    MaterialRenderState over;
    over.construct();
    over.setBlend(3); // additive: claims the z write (off)
    over.setAlpha(0.5f);
    over.setScale(2.0f);
    MaterialRenderState material = own;
    material.mask |= MaterialRenderState::kScaleSet;
    material.scale = 3.0f;
    material.mask |= MaterialRenderState::kTwoSidedSet | MaterialRenderState::kAlphaSet;
    material.bits |= MaterialRenderState::kTwoSided;
    EXPECT_TRUE(over.merge(material));
    EXPECT_EQ(over.blend(), 3u) << "the instance's blend stays";
    EXPECT_EQ(over.bits & MaterialRenderState::kZWrite, 0u) << "setBlend claimed the z write";
    EXPECT_EQ(over.shading(), 3u) << "taken from the material";
    EXPECT_NE(over.bits & MaterialRenderState::kTwoSided, 0u);
    EXPECT_EQ(over.alpha, 0.25f) << "alphas multiply";
    EXPECT_EQ(over.scale, 6.0f) << "scales multiply";
}

// MA 0x0003d160 MaterialRenderState::Apply: normal blending, gouraud.
TEST_F(MaterialFixture, ApplyNormalGouraud) {
    MaterialRenderState s;
    s.construct();
    s.setDefaults();
    ASSERT_TRUE(s.apply());
    EXPECT_EQ(rs(x::D3DRS_CULLMODE).value, x::D3DCULL_CCW) << "the renderer's cull mode (2)";
    EXPECT_EQ(rs(x::D3DRS_SRCBLEND).value, x::D3DBLEND_ONE);
    EXPECT_EQ(rs(x::D3DRS_DESTBLEND).value, x::D3DBLEND_ZERO);
    EXPECT_EQ(rs(x::D3DRS_BLENDOP).value, x::D3DBLENDOP_ADD);
    EXPECT_EQ(rs(x::D3DRS_ALPHABLENDENABLE).value, 0u);
    EXPECT_EQ(rs(x::D3DRS_ALPHAREF).value, 0xe0u);
    EXPECT_EQ(rs(x::D3DRS_ZWRITEENABLE).value, 1u);
    EXPECT_EQ(rs(x::D3DRS_SHADEMODE).value, x::D3DSHADE_GOURAUD);
    EXPECT_EQ(rs(x::D3DRS_LIGHTING).value, 1u);
    EXPECT_EQ(tss(2, x::D3DTSS_MINFILTER), x::D3DTEXF_LINEAR);
    EXPECT_EQ(rs(x::D3DRS_FILLMODE).value, x::D3DFILL_SOLID);
}

// MA 0x0003d160: additive blending with fog (black fog, twice as far), two
// sided, unlit, point filtered; an unknown blend mode fails.
TEST_F(MaterialFixture, ApplyAdditiveFogged) {
    const std::uint8_t fog[4] = {1, 2, 3, 4};
    renderer->setFog(fog, 10.0f, 40.0f);
    renderer->setFogEnable(true);
    MaterialRenderState s;
    s.construct();
    s.bits = 1 | 3 << 2 | MaterialRenderState::kTwoSided | MaterialRenderState::kPointFilter;
    ASSERT_TRUE(s.apply());
    EXPECT_EQ(rs(x::D3DRS_CULLMODE).value, 0u);
    EXPECT_EQ(rs(x::D3DRS_SRCBLEND).value, x::D3DBLEND_SRCALPHA);
    EXPECT_EQ(rs(x::D3DRS_DESTBLEND).value, x::D3DBLEND_ONE);
    EXPECT_EQ(rs(x::D3DRS_FOGCOLOR).value, 0u);
    EXPECT_EQ(rs(x::D3DRS_FOGEND).value, std::bit_cast<std::uint32_t>(80.0f));
    EXPECT_EQ(rs(x::D3DRS_ALPHAREF).value, 0u);
    EXPECT_EQ(rs(x::D3DRS_ZWRITEENABLE).value, 0u);
    EXPECT_EQ(rs(x::D3DRS_LIGHTING).value, 0u);
    EXPECT_EQ(tss(0, x::D3DTSS_MAGFILTER), x::D3DTEXF_POINT);
    // Normal blending restores the fog.
    s.bits = 3 | 1 << 2;
    ASSERT_TRUE(s.apply());
    EXPECT_EQ(rs(x::D3DRS_FOGCOLOR).value & 0xffffffu, 0x030201u);
    EXPECT_EQ(rs(x::D3DRS_FOGEND).value, std::bit_cast<std::uint32_t>(40.0f));
    s.bits = 3 | 6 << 2;
    EXPECT_FALSE(s.apply());
}

// MA 0x0003d990, 0x0003dc50, 0x0003df90: the D3DLIGHT8 each light writes;
// MA 0x0003d780: the ambient light's render state.
TEST_F(MaterialFixture, Lights) {
    mgD3DDirectionalLight directional(nullptr, 5);
    EXPECT_EQ(directional.type(), 2);
    const std::uint8_t color[4] = {0, 0x80, 0xff, 0};
    directional.setColor(color);
    const x::D3DLIGHT8 d = directional.d3dLight();
    EXPECT_EQ(d.Type, x::D3DLIGHT_DIRECTIONAL);
    EXPECT_EQ(d.Diffuse.r, 1.0f);
    EXPECT_EQ(d.Diffuse.b, 0.0f);
    EXPECT_EQ(d.Diffuse.g,
              static_cast<float>(128.0 * static_cast<double>(std::bit_cast<float>(0x3b808081u))));
    EXPECT_EQ(d.Direction.z, 1.0f) << "the identity rotation looks down +z";

    mgD3DPointLight point(nullptr, 3);
    point.setRange(4.0f);
    EXPECT_EQ(point.d3dLight().Attenuation2, 0.125f);
    EXPECT_EQ(point.d3dLight().Attenuation0, 1.0f);
    EXPECT_EQ(point.d3dLight().Position.x, 1.0f);

    mgD3DSpotLight spot(nullptr, 2);
    EXPECT_EQ(spot.type(), 4);
    const x::D3DLIGHT8 s = spot.d3dLight();
    EXPECT_EQ(s.Range, 5.0f);
    EXPECT_EQ(s.Theta, 0.4f);
    EXPECT_EQ(s.Phi, 0.7f);
    EXPECT_EQ(s.Falloff, 1.0f);
    EXPECT_EQ(s.Attenuation2, static_cast<float>(2.0 / 25.0));

    mgD3DAmbientLight ambient(nullptr);
    EXPECT_TRUE(ambient.isEnabled()) << "slot 3 of the ambient light is the shared `return true`";
    EXPECT_FALSE(ambient.enable(true)) << "the state cache's 0 as a truth value";
    EXPECT_EQ(rs(x::D3DRS_AMBIENT).value, 0x323232u);
    std::uint8_t got[4] = {};
    ambient.getColor(got);
    EXPECT_EQ(got[0], 0x32);
}

// MA 0x0003a5f0 MaterialFactory::CreateByType and the classes' slots 1, 10.
TEST_F(MaterialFixture, CreateByType) {
    for (std::int32_t type = 0; type <= 7; ++type) {
        mgMaterialBase* m = nullptr;
        ASSERT_TRUE(manager->createByType(type, &m)) << type;
        EXPECT_EQ(m->type(), type);
        EXPECT_EQ(m->refCount(), 1);
        m->release();
    }
    mgMaterialBase* none = reinterpret_cast<mgMaterialBase*>(1);
    EXPECT_FALSE(manager->createByType(8, &none));
    EXPECT_EQ(none, nullptr);
    EXPECT_EQ(manager->materialCount(), 0u) << "released materials leave the list";
}

// MA 0x0003a7f0, 0x0003cf40 and the common parsers on a SOLID material.
TEST_F(MaterialFixture, LoadSolid) {
    mgMaterial* m = loadText(kSolid);
    ASSERT_NE(m, nullptr);
    EXPECT_EQ(m->materialType(), MaterialType::Solid);
    EXPECT_EQ(m->baseDiffuse().r, 1.0f);
    EXPECT_EQ(m->baseDiffuse().b, 0.0f);
    const MaterialRenderState* s = m->renderState();
    EXPECT_EQ(s->shading(), 2u);
    EXPECT_EQ(s->blend(), 3u);
    EXPECT_NE(s->bits & MaterialRenderState::kTwoSided, 0u);
    EXPECT_EQ(s->bits & MaterialRenderState::kZWrite, 0u);
    EXPECT_EQ(s->alpha, 0.25f);
    EXPECT_EQ(m->d3dMaterial().Power, 0.0f) << "shininess 0 stops the specular keys";
    std::uint8_t bgra[4] = {};
    m->diffuse(bgra);
    EXPECT_EQ(bgra[2], 255);
    EXPECT_EQ(bgra[1], 128);
    EXPECT_EQ(bgra[3], 0xff);
    delete m;
}

// MA 0x00040070 and the common parsers on a BASE material; MA 0x0003c3f0
// Clone with MA 0x0003fb10.
TEST_F(MaterialFixture, LoadAndCloneBase) {
    mgMaterial* m = loadText(kBase);
    ASSERT_NE(m, nullptr);
    auto* base = static_cast<BaseMaterial*>(m);
    EXPECT_TRUE(m->isUnique());
    ASSERT_NE(base->baseTexture(), nullptr);
    EXPECT_STREQ(base->baseTexture()->name(), "rock.tif");
    EXPECT_EQ(base->addressU(), x::D3DTADDRESS_MIRROR);
    EXPECT_EQ(base->addressV(), x::D3DTADDRESS_CLAMP);
    EXPECT_FALSE(base->mipmapping());
    EXPECT_EQ(base->mipmapBias(), -0.5f);
    EXPECT_TRUE(m->correctShading());
    EXPECT_EQ(m->d3dMaterial().Power, 2.5f);
    EXPECT_EQ(m->d3dMaterial().Specular.r,
              static_cast<float>(255.0 * 0.5 * static_cast<double>(std::bit_cast<float>(0x3b808081u))));
    EXPECT_EQ(m->d3dMaterial().Specular.b, 0.0f);
    EXPECT_EQ(m->d3dMaterial().Emissive.r,
              static_cast<float>(255.0 * static_cast<double>(std::bit_cast<float>(0x3b008081u))));
    EXPECT_EQ(m->renderState()->alpha, 1.0f);

    mgMaterialBase* copy = nullptr;
    ASSERT_TRUE(m->clone(&copy));
    auto* clone = static_cast<BaseMaterial*>(copy);
    EXPECT_EQ(clone->baseTexture(), base->baseTexture());
    EXPECT_EQ(clone->addressU(), x::D3DTADDRESS_MIRROR);
    EXPECT_TRUE(static_cast<mgMaterial*>(copy)->isUnique()) << "CopyFrom passes the unique flag on";
    EXPECT_FALSE(static_cast<mgMaterial*>(copy)->correctShading()) << "+0x90 is not copied";
    copy->release();

    // ENV's and DETAIL_BLENDED's CopyFrom answer false: their clones fail.
    mgMaterialBase* env = nullptr;
    ASSERT_TRUE(manager->createByType(5, &env));
    mgMaterialBase* envCopy = reinterpret_cast<mgMaterialBase*>(1);
    EXPECT_FALSE(env->clone(&envCopy));
    EXPECT_EQ(envCopy, nullptr);
    env->release();
    delete m;
}

// MA 0x0003cea0 SetupPass, 0x0003c750 SetupLighting and 0x00045960 on a
// SOLID material: the pass count with the wireframe bits (MA 0x0003c6c0).
TEST_F(MaterialFixture, SolidPass) {
    mgMaterial* m = loadText(kSolid);
    ASSERT_NE(m, nullptr);
    m->resetInstanceState();
    EXPECT_EQ(m->passCount(), 1);
    ASSERT_TRUE(m->setupPass(0, 0, nullptr));
    EXPECT_EQ(rs(x::D3DRS_TEXTUREFACTOR).value, 0xffffffffu);
    EXPECT_EQ(tss(0, x::D3DTSS_COLOROP), x::D3DTOP_MODULATE2X);
    EXPECT_EQ(tss(0, x::D3DTSS_COLORARG1), x::D3DTA_TFACTOR);
    EXPECT_EQ(tss(1, x::D3DTSS_COLOROP), x::D3DTOP_DISABLE);
    EXPECT_EQ(rs(x::D3DRS_SPECULARENABLE).value, 0u);
    // Additive: the diffuse alpha is the instance's alpha times 0.5.
    EXPECT_EQ(m->d3dMaterial().Diffuse.a, 0.125f);
    EXPECT_EQ(m->d3dMaterial().Ambient.r, m->d3dMaterial().Diffuse.r);

    MaterialRenderState wire = *m->instanceState();
    wire.bits |= 3u << 5;
    m->setInstanceState(wire);
    EXPECT_EQ(m->passCount(), 2) << "a wireframe pass on top";
    ASSERT_TRUE(m->setupPass(1, 0, nullptr));
    EXPECT_EQ(rs(x::D3DRS_FILLMODE).value, x::D3DFILL_WIREFRAME);
    EXPECT_EQ(rs(x::D3DRS_ZBIAS).value, 2u);
    wire.bits = (wire.bits & ~(3u << 5)) | 2u << 5;
    m->setInstanceState(wire);
    EXPECT_EQ(m->passCount(), 1) << "wireframe only";
    delete m;
}

// MA 0x00043050 (ANIMATED: every frame the renderer finds) and MA 0x00042370.
TEST_F(MaterialFixture, AnimatedFrames) {
    mgMaterial* m = loadText(R"([material]
type = ANIMATED
diff_color = 255, 255, 255
shading = none
blending = alpha
opacity = 1
base = "fx\flame.tif"
animMaxFrameNum = 3
animLoops = 2
animBlendFrames = no
animRate = 2 - 2
base_tiling = U_CLAMP
)");
    ASSERT_NE(m, nullptr);
    auto* a = static_cast<AnimatedMaterial*>(m);
    ASSERT_EQ(a->textureCount(), 3);
    EXPECT_STREQ(a->frames()[0]->name(), "flame 01.tif");
    EXPECT_STREQ(a->frames()[2]->name(), "flame 03.tif");
    EXPECT_EQ(a->loops(), 2);
    EXPECT_FALSE(a->blendFrames());
    EXPECT_EQ(a->period(), 2.0f) << "rand(0) + 2";
    EXPECT_EQ(a->addressU(), x::D3DTADDRESS_CLAMP);

    // MA 0x00042860: the position from the clock (here the drawn time,
    // PLAN 4.11), nothing past the loops.
    AnimatedMaterial::setDrawnGameTime(1.0);
    EXPECT_TRUE(a->setupClassPass(0, 1, nullptr));
    EXPECT_EQ(a->position(), 0.5f);
    EXPECT_EQ(tss(1, x::D3DTSS_COLOROP), x::D3DTOP_MODULATE2X);
    EXPECT_EQ(tss(1, x::D3DTSS_ADDRESSU), x::D3DTADDRESS_CLAMP);
    AnimatedMaterial::setDrawnGameTime(13.0);
    EXPECT_FALSE(a->setupClassPass(0, 1, nullptr)) << "frame 19.5 is past two loops of three";
    AnimatedMaterial::setDrawnGameTime(std::nullopt);
    delete m;
}

// MA 0x000445a0, 0x000444b0 (DETAIL_BLENDED) and MA 0x00044e80, 0x00044db0
// (DETAIL): the textures, the level and its TFACTOR.
TEST_F(MaterialFixture, DetailMaterials) {
    mgMaterial* blended = loadText(R"([material]
type = DETAIL_BLENDED
diff_color = 255, 255, 255
shading = gouraud
blending = normal
opacity = 1
base = "a.tif"
detail_1 = "b.tif"
detail_2 = "c.tif"
detail_blend_level = 0.25
)");
    ASSERT_NE(blended, nullptr);
    auto* b = static_cast<DetailBlendedMaterial*>(blended);
    EXPECT_EQ(b->levelFactor(), 0x3f3f3f3fu);
    EXPECT_TRUE(b->hasPixelShader());
    EXPECT_NE(blended->renderState()->bits & MaterialRenderState::kZWrite, 0u);
    delete blended;

    mgMaterial* detail = loadText(R"([material]
type = DETAIL
diff_color = 255, 255, 255
shading = gouraud
blending = normal
opacity = 1
base = "a.tif"
detail = "d.tif"
detail_blend = colorblend
)");
    ASSERT_NE(detail, nullptr);
    auto* d = static_cast<DetailMaterial*>(detail);
    EXPECT_EQ(d->blendMode(), 2);
    EXPECT_EQ(d->levelFactor(), 0x7f7f7f7fu);
    EXPECT_STREQ(d->detailTexture()->name(), "d.tif");
    delete detail;
    EXPECT_EQ(loadText("[material]\ntype = DETAIL\ndiff_color = 1, 1, 1\nshading = flat\nblending = normal\n"
                       "opacity = 1\nbase = \"a.tif\"\n"),
              nullptr)
        << "a missing detail texture fails";
    EXPECT_EQ(loadText("[material]\ntype = base\n"), nullptr) << "type names compare exactly";
}

// MA 0x00043ee0: the second pass's light vector packed as TFACTOR.
TEST(BumpLightFactor, PacksTheLightVector) {
    const std::uint8_t none[4] = {};
    EXPECT_EQ(BumpMaterial::lightFactor(Vec3{}, none, none), 0xff808080u) << "no light: 128 in every channel";
    const std::uint8_t white[4] = {255, 255, 255, 0};
    EXPECT_EQ(BumpMaterial::lightFactor(Vec3{1.0f, 0.0f, 0.0f}, white, none), 0xffff8080u)
        << "a full light along x saturates red";
    // Along y the green channel drops below 0: ftol(128 - 1.33 * 127) = -40,
    // whose high bits the original ORs over red and alpha.
    EXPECT_EQ(BumpMaterial::lightFactor(Vec3{0.0f, 1.0f, 0.0f}, white, none), 0xffffd880u);
}

// MA 0x001ff670 ResourceCache::FindOrLoadByCrc through MA 0x0003a5b0
// MaterialManager::Find: one material per content, a unique one cloned.
TEST_F(MaterialFixture, FindSharesByContent) {
    const std::string solid = crlf(kSolid);
    std::string unique = solid;
    unique.replace(unique.find("file_version = 2"), 16, "file_version = 2\r\nunique = yes");
    auto files = std::make_unique<vfs::FileManager>();
    auto image = vfs::XdvdfsImage::openImage(
        std::make_shared<MemoryFile>(test::makeXdvdfsImage(
            {{"test.mgf", test::makeMgfArchive({{"\\Mat\\a.mat", test::bytesOf(solid)},
                                                {"\\Mat\\b.mat", test::bytesOf(solid)},
                                                {"\\Mat\\u.mat", test::bytesOf(unique)}})}})),
        "test");
    ASSERT_TRUE(image);
    files->mapDrive('D', image);
    ASSERT_TRUE(files->addPackage("D:\\test.mgf"));
    manager->setFileManager(files.get());
    resource_registry::clear();

    mgMaterialBase* a = nullptr;
    mgMaterialBase* b = nullptr;
    ASSERT_TRUE(manager->find("Mat\\a.mat", &a));
    ASSERT_TRUE(manager->find("Mat\\b.mat", &b));
    EXPECT_EQ(a, b) << "the same content is the same material";
    EXPECT_EQ(a->refCount(), 2);
    mgMaterialBase* u1 = nullptr;
    mgMaterialBase* u2 = nullptr;
    ASSERT_TRUE(manager->find("Mat\\u.mat", &u1));
    ASSERT_TRUE(manager->find("Mat\\u.mat", &u2));
    EXPECT_NE(u1, u2) << "a unique material is cloned";
    mgMaterialBase* missing = nullptr;
    EXPECT_FALSE(manager->find("Mat\\none.mat", &missing));
    EXPECT_EQ(missing, nullptr);
    manager.reset(); // deletes every material it made, which leave the cache
    EXPECT_EQ(resource_registry::size(), 0u);
}

// MA 0x0003e370 FVFToVertexDeclaration, 0x0003e420 HashVertexShader, 0x0003ae00.
TEST(VertexDeclarationHelpers, DeclarationHashAndFormatNames) {
    std::uint32_t decl[11] = {};
    ASSERT_TRUE(fvfToVertexDeclaration(0x1 | 0x2 | 0x1000 | 0x8000, decl));
    EXPECT_EQ(decl[0], 0x20000000u);
    EXPECT_EQ(decl[1], 0x40320000u);
    EXPECT_EQ(decl[2], 0x40320002u);
    EXPECT_EQ(decl[3], 0x40220009u);
    EXPECT_EQ(decl[4], 0x4022000cu);
    EXPECT_EQ(decl[5], 0xffffffffu);
    ASSERT_TRUE(fvfToVertexDeclaration(0x21 | 0x4, decl));
    EXPECT_EQ(decl[1], 0x40420000u);
    EXPECT_EQ(decl[2], 0x40120001u);

    const std::uint32_t program[] = {0x00012078, 1, 2, 3, 4, 99};
    const std::uint32_t expected =
        crc32::update(std::as_bytes(std::span(program, 5)), crc32::update(std::as_bytes(std::span(decl, 4))));
    EXPECT_EQ(hashVertexShader(decl, program), expected);

    EXPECT_EQ(d3dFormatName(0x0c), "D3DFMT_DXT1");
    EXPECT_EQ(d3dFormatName(-1), "D3DFMT_UNKNOWN");
    EXPECT_EQ(d3dFormatName(0x7fffffff), "D3DFMT_FORCE_DWORD");
    EXPECT_EQ(d3dFormatName(0x0d), "?");
}
