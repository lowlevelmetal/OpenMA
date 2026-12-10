// Unit E05 on the retail data: every distinct .mat file made by
// MaterialFactory::CreateFromIni (MA 0x0003a7f0) and loaded by
// mgMaterial::Load (MA 0x0003cf40) with the classes' ParseParams, compared
// with the fmt module's reader of the same loader (docs/parity/E05-materials.md).
// The textures are found by a test renderer (unit E04's manager is pending).
#include "TestData.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/materials/AnimatedMaterial.h"
#include "engine/render/materials/BaseMaterial.h"
#include "engine/render/materials/DetailMaterial.h"
#include "engine/render/materials/EnvMaterial.h"
#include "engine/render/materials/MaterialManager.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgTexture.h"
#include "fmt/IniFile.h"
#include "fmt/Material.h"
#include "fmt/RetailFiles.h"

#include <gtest/gtest.h>

#include <bit>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

class NamedTexture final : public mgTexture {
public:
    explicit NamedTexture(std::string name) : m_name(std::move(name)) {}
    bool lockRect(void**, std::int32_t*, std::uint32_t) override { return false; }
    bool unlockRect(std::uint32_t) override { return false; }
    bool getSize(std::int32_t* w, std::int32_t* h) override {
        *w = 0;
        *h = 0;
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

class FindingRenderer final : public mgD3DRenderer {
public:
    bool findTexture(const char* name, mgTexture** out) override {
        textures.push_back(std::make_unique<NamedTexture>(name));
        textures.back()->addRef();
        *out = textures.back().get();
        return true;
    }
    std::vector<std::unique_ptr<NamedTexture>> textures;
};

std::uint32_t bitsOf(float f) {
    return std::bit_cast<std::uint32_t>(f);
}

} // namespace

TEST(RetailE05Materials, EveryDistinctMaterialLoadsThroughTheFactory) {
    MA_REQUIRE_GAME_DATA();
    delete mgD3DRenderer::current();
    auto* renderer = new FindingRenderer();
    RenderStateCache::destroyInstance();
    RenderStateCache::instance().reset(nullptr);
    {
        MaterialManager manager(nullptr);
        const auto files = test::distinctRetailFiles({".mat"});
        EXPECT_EQ(files.size(), 5252u);
        std::map<MaterialType, int> types;
        for (const auto& f : files) {
            SCOPED_TRACE(f.archive + ":" + f.path);
            const std::vector<std::byte> bytes = test::readRetailFile(f);
            const auto desc = fmt::readMaterial(bytes);
            ASSERT_TRUE(desc);
            fmt::IniFile ini;
            ini.parse(bytes);
            mgMaterial* m = manager.createFromIni(ini);
            ASSERT_NE(m, nullptr);
            ASSERT_TRUE(m->load(ini));
            ++types[m->materialType()];
            EXPECT_EQ(static_cast<std::int32_t>(m->materialType()), static_cast<std::int32_t>(desc->type));
            EXPECT_EQ(m->isUnique(), desc->unique);
            const auto& d3d = m->d3dMaterial();
            EXPECT_EQ(bitsOf(d3d.Specular.r), bitsOf(desc->d3dSpecular[0]));
            EXPECT_EQ(bitsOf(d3d.Specular.g), bitsOf(desc->d3dSpecular[1]));
            EXPECT_EQ(bitsOf(d3d.Specular.b), bitsOf(desc->d3dSpecular[2]));
            EXPECT_EQ(bitsOf(d3d.Emissive.r), bitsOf(desc->d3dEmissive[0]));
            EXPECT_EQ(bitsOf(d3d.Emissive.b), bitsOf(desc->d3dEmissive[2]));
            EXPECT_EQ(bitsOf(d3d.Power), bitsOf(desc->d3dPower));
            EXPECT_EQ(bitsOf(m->baseDiffuse().r), bitsOf(desc->baseDiffuse[0]));
            EXPECT_EQ(bitsOf(m->baseDiffuse().g), bitsOf(desc->baseDiffuse[1]));
            EXPECT_EQ(bitsOf(m->baseDiffuse().b), bitsOf(desc->baseDiffuse[2]));
            const MaterialRenderState* s = m->renderState();
            EXPECT_EQ(s->mask, desc->state.mask);
            EXPECT_EQ(s->bits, desc->state.bits);
            EXPECT_EQ(bitsOf(s->alpha), bitsOf(desc->state.opacity));
            EXPECT_EQ(bitsOf(s->scale), bitsOf(desc->state.brightness));
            EXPECT_EQ(m->storedPassCount(), static_cast<std::int32_t>(desc->passCount));
            EXPECT_EQ(m->correctShading(), desc->correctShading.value_or(false));
            switch (m->materialType()) {
            case MaterialType::Base: {
                const auto* b = static_cast<const BaseMaterial*>(m);
                EXPECT_STREQ(b->baseTexture()->name(), desc->base.c_str());
                EXPECT_EQ(b->addressU(), static_cast<std::uint32_t>(desc->tilingU));
                EXPECT_EQ(b->addressV(), static_cast<std::uint32_t>(desc->tilingV));
                EXPECT_EQ(b->mipmapping(), desc->mipmapping);
                EXPECT_EQ(bitsOf(b->mipmapBias()), bitsOf(desc->mipmapBias));
                break;
            }
            case MaterialType::Detail: {
                const auto* d = static_cast<const DetailMaterial*>(m);
                EXPECT_STREQ(d->detailTexture()->name(), desc->detail.c_str());
                EXPECT_EQ(d->blendMode(), static_cast<std::int32_t>(desc->detailBlend));
                EXPECT_EQ(bitsOf(d->level()), bitsOf(desc->detailBlendLevel));
                EXPECT_EQ(d->levelFactor(), desc->detailFactor);
                break;
            }
            case MaterialType::Env: {
                const auto* e = static_cast<const EnvMaterial*>(m);
                EXPECT_STREQ(e->baseTexture()->name(), desc->base.c_str());
                EXPECT_EQ(bitsOf(e->reflectivity()), bitsOf(desc->reflectivity));
                EXPECT_EQ(e->envMapType(), static_cast<std::int32_t>(desc->envMapType));
                EXPECT_EQ(e->addressU(), static_cast<std::uint32_t>(desc->tilingU));
                break;
            }
            case MaterialType::Animated: {
                const auto* a = static_cast<const AnimatedMaterial*>(m);
                EXPECT_EQ(a->textureCount(), std::max(0, desc->animMaxFrameNum));
                if (a->textureCount() > 0) {
                    EXPECT_STREQ(a->frames()[0]->name(), desc->animFrame(1).c_str());
                }
                EXPECT_EQ(a->loops(), desc->animLoops);
                EXPECT_EQ(a->blendFrames(), desc->animBlendFrames);
                EXPECT_EQ(a->playing(), desc->animPlaying);
                EXPECT_EQ(bitsOf(a->rateMin()), bitsOf(desc->animRateMin));
                EXPECT_EQ(bitsOf(a->rateMax()), bitsOf(desc->animRateMax));
                if (desc->animRateScanned) {
                    EXPECT_GE(a->period(), std::min(desc->animRateMin, desc->animRateMax));
                    EXPECT_LE(a->period(), std::max(desc->animRateMin, desc->animRateMax));
                }
                EXPECT_EQ(a->mipmapping(), desc->mipmapping);
                break;
            }
            default:
                break;
            }
            delete m;
        }
        // census.md 4.10
        EXPECT_EQ(types[MaterialType::Base], 4200);
        EXPECT_EQ(types[MaterialType::Env], 476);
        EXPECT_EQ(types[MaterialType::Detail], 467);
        EXPECT_EQ(types[MaterialType::Solid], 75);
        EXPECT_EQ(types[MaterialType::Animated], 34);
        EXPECT_EQ(manager.materialCount(), 0u);
    }
    delete renderer;
    RenderStateCache::destroyInstance();
}
