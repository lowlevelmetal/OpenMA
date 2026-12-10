// Unit E03: the renderer without a device (the singleton, its state and
// settings, cameras, lights, vertex shaders and their references, the
// render statistics, the helpers of the material render state and the
// mip-level view).
#include "core/Crc32.h"
#include "engine/render/D3DLightMgr.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/render/MipLevelDebug.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/RenderStats.h"
#include "engine/render/VertexShaderRef.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/render/mgTexture.h"
#include "engine/render/mgVertexShader.h"
#include "xgfx/XboxD3D.h"

#include <gtest/gtest.h>

#include <array>
#include <bit>
#include <limits>
#include <span>

using namespace ma;
using namespace ma::engine;
namespace x = ma::xgfx;

namespace {

struct RendererFixture : ::testing::Test {
    void SetUp() override {
        delete mgD3DRenderer::current();
        RenderStateCache::destroyInstance();
        RenderStateCache::instance().reset(nullptr);
    }
    void TearDown() override {
        delete mgD3DRenderer::current();
        RenderStateCache::destroyInstance();
    }
    static const RenderStateCache::Slot& rs(std::uint32_t state) {
        return RenderStateCache::instance().renderState(state);
    }
};

} // namespace

// MA 0x000335b0 Renderer::Instance, 0x00033620 Get, 0x00033640 Destroy.
TEST_F(RendererFixture, Singleton) {
    EXPECT_EQ(mgD3DRenderer::current(), nullptr);
    EXPECT_FALSE(mgD3DRenderer::destroy()) << "never used";
    mgD3DRenderer* renderer = mgD3DRenderer::instance();
    ASSERT_NE(renderer, nullptr);
    EXPECT_EQ(mgD3DRenderer::instance(), renderer);
    mgD3DRenderer* checked = nullptr;
    EXPECT_TRUE(mgD3DRenderer::getChecked(&checked));
    EXPECT_EQ(checked, renderer);
    EXPECT_TRUE(mgD3DRenderer::destroy());
    EXPECT_EQ(mgD3DRenderer::current(), nullptr);
}

// MA 0x000350d0: the constructor's defaults; MA 0x00034d50, 0x000342c0,
// 0x000342f0: the fog.
TEST_F(RendererFixture, FogDefaultsAndApplication) {
    mgD3DRenderer* renderer = mgD3DRenderer::instance();
    EXPECT_FALSE(renderer->initialised());
    EXPECT_FALSE(renderer->isFogEnabled());
    EXPECT_EQ(renderer->fogStart(), 20.0f);
    EXPECT_EQ(renderer->fogEnd(), 150.0f);
    EXPECT_EQ(renderer->cullMode(), 2);
    std::uint8_t color[4] = {};
    float start = 0, end = 0;
    renderer->getFog(color, &start, &end);
    EXPECT_EQ(color[0], 0x80);
    EXPECT_EQ(color[2], 0x80);
    const std::uint8_t fog[4] = {0x10, 0x20, 0x30, 0x40};
    renderer->setFog(fog, 5.0f, 50.0f);
    EXPECT_EQ(rs(x::D3DRS_FOGENABLE).value, 0u);
    renderer->setFogEnable(true);
    EXPECT_EQ(rs(x::D3DRS_FOGENABLE).value, 1u);
    EXPECT_EQ(rs(x::D3DRS_FOGCOLOR).value, 0x40302010u);
    EXPECT_EQ(rs(x::D3DRS_FOGTABLEMODE).value, x::D3DFOG_LINEAR);
    EXPECT_EQ(rs(x::D3DRS_FOGSTART).value, std::bit_cast<std::uint32_t>(5.0f));
    EXPECT_EQ(rs(x::D3DRS_FOGEND).value, std::bit_cast<std::uint32_t>(50.0f));
}

// MA 0x00034350 SetCullMode, 0x00034390 SetZBias (both return the cache's
// 0), 0x00034200 SetDefaultRenderStates.
TEST_F(RendererFixture, CullZBiasAndDefaultStates) {
    mgD3DRenderer* renderer = mgD3DRenderer::instance();
    EXPECT_FALSE(renderer->setCullMode(1));
    EXPECT_EQ(rs(x::D3DRS_CULLMODE).value, x::D3DCULL_CW);
    renderer->setCullMode(2);
    EXPECT_EQ(rs(x::D3DRS_CULLMODE).value, x::D3DCULL_CCW);
    renderer->setCullMode(7);
    EXPECT_EQ(rs(x::D3DRS_CULLMODE).value, x::D3DCULL_NONE);
    EXPECT_EQ(renderer->cullMode(), 7);
    EXPECT_FALSE(renderer->setZBias(100.0f));
    EXPECT_EQ(rs(x::D3DRS_ZBIAS).value, 15u); // ftol(100 * 0.16f) = ftol(15.99999964)
    renderer->setZBias(-12.5f);
    EXPECT_EQ(rs(x::D3DRS_ZBIAS).value, static_cast<std::uint32_t>(-1)); // ftol(-1.99999997) = -1
    ASSERT_TRUE(renderer->setDefaultRenderStates());
    EXPECT_EQ(rs(x::D3DRS_LIGHTING).value, 1u);
    EXPECT_EQ(rs(x::D3DRS_NORMALIZENORMALS).value, 1u);
    EXPECT_EQ(rs(x::D3DRS_ALPHATESTENABLE).value, 1u);
    EXPECT_EQ(rs(x::D3DRS_ALPHAFUNC).value, x::D3DCMP_GREATER);
    EXPECT_EQ(rs(x::D3DRS_ALPHAREF).value, 0xe0u);
    EXPECT_EQ(rs(x::D3DRS_SPECULARMATERIALSOURCE).value, x::D3DMCS_MATERIAL);
    EXPECT_EQ(rs(x::D3DRS_ZFUNC).value, x::D3DCMP_LESSEQUAL);
    EXPECT_EQ(rs(x::D3DRS_ZENABLE).value, 1u);
    EXPECT_EQ(rs(x::D3DRS_DITHERENABLE).value, 1u);
}

// MA 0x00035290 CreateCamera, 0x00033820 SetActiveCamera, 0x00035070
// DestroyCamera, 0x00034ec0, slots 68-70.
TEST_F(RendererFixture, Cameras) {
    mgD3DRenderer* renderer = mgD3DRenderer::instance();
    EXPECT_EQ(renderer->viewMatrix(), nullptr);
    mgD3DCamera* first = nullptr;
    mgD3DCamera* second = nullptr;
    ASSERT_TRUE(renderer->createCamera(&first));
    ASSERT_TRUE(renderer->createCamera(&second));
    EXPECT_EQ(renderer->activeCamera(), first); // the first made becomes active
    EXPECT_TRUE(first->active());
    EXPECT_FALSE(second->active());
    ViewportRect viewport;
    second->viewport(&viewport);
    EXPECT_EQ(viewport.width, 640); // the display settings' size (the defaults before Init)
    EXPECT_EQ(viewport.height, 480);
    renderer->setActiveCamera(second);
    EXPECT_FALSE(first->active());
    EXPECT_TRUE(second->active());
    EXPECT_EQ(renderer->activeViewProjectionMatrix(), second->viewProjectionMatrix());
    EXPECT_TRUE(renderer->destroyCamera(second));
    EXPECT_EQ(renderer->activeCamera(), nullptr);
    EXPECT_FALSE(renderer->destroyCamera(second));
    EXPECT_EQ(renderer->cameras().size(), 1u);
    renderer->destroyAllCameras();
    EXPECT_TRUE(renderer->cameras().empty());
}

// MA 0x00036130, 0x00035dc0, 0x00036060: the light indices, last freed
// first. (The lights themselves are unit E05's, null while pending.)
TEST(LightManager, IndicesAreHandedOutLastFirst) {
    D3DLightMgr lights(nullptr);
    std::int32_t index = -1;
    ASSERT_TRUE(lights.allocIndex(&index));
    EXPECT_EQ(index, 63);
    ASSERT_TRUE(lights.allocIndex(&index));
    EXPECT_EQ(index, 62);
    D3DLight* light = nullptr;
    D3DLight* first = nullptr;
    for (int i = 0; i < 62; ++i) {
        ASSERT_TRUE(lights.createDirectionalLight(&light));
        if (first == nullptr)
            first = light;
    }
    EXPECT_FALSE(lights.createPointLight(&light));
    EXPECT_TRUE(lights.createAmbientLight(&light)) << "the ambient light takes no index";
    EXPECT_EQ(lights.lights().size(), 63u);
    EXPECT_EQ(lights.freeIndices(), 0u);
    // The ambient light gives no index back; a directional light its own
    // (unit E05's lights).
    EXPECT_TRUE(lights.freeLight(light));
    EXPECT_EQ(lights.freeIndices(), 0u);
    EXPECT_TRUE(lights.freeLight(first));
    EXPECT_EQ(lights.freeIndices(), 1u);
    ASSERT_TRUE(lights.allocIndex(&index));
    EXPECT_EQ(index, 61);
    EXPECT_EQ(lights.lights().size(), 61u);
    EXPECT_FALSE(lights.freeLight(nullptr));
    EXPECT_TRUE(lights.deleteAll());
    EXPECT_TRUE(lights.lights().empty());
}

// MA 0x00033b80 ParseFVFFlagsString, 0x00033b20 FVFFlagsToD3DFVF.
TEST(VertexShaders, FvfFlags) {
    EXPECT_EQ(parseFvfFlagsString("FVF_POINT | FVF_UV1"), 0x1001u);
    EXPECT_EQ(parseFvfFlagsString("FVF_POINTSIZE"), 0x5u) << "substrings: FVF_POINT matches too";
    EXPECT_EQ(parseFvfFlagsString("FVF_NORMAL FVF_DIFFUSE FVF_SPECULAR FVF_UV4"), 0x801au);
    EXPECT_EQ(fvfFlagsToD3DFvf(0x1001), 0x102u);
    EXPECT_EQ(fvfFlagsToD3DFvf(0x21), 0x4u);
    EXPECT_EQ(fvfFlagsToD3DFvf(0x801a), 0x4d0u);
    EXPECT_EQ(fvfFlagsToD3DFvf(fvf::kUv3), 0x300u);
}

// MA 0x0003e560 SetData: the copies and the chained CRC; MA 0x000365f0
// FindOrCreate's references (the cache's and the caller's).
TEST_F(RendererFixture, VertexShaderDataAndCache) {
    const std::uint32_t declaration[] = {x::D3DVSD_STREAM(0), x::D3DVSD_REG(0, x::D3DVSDT_FLOAT3),
                                         x::D3DVSD_END};
    std::array<std::uint32_t, 9> program{};
    program[0] = 0x00022078; // "x " and two instructions
    program[1] = 0;
    program[5] = 0;
    auto* shader = new mgD3DVertexShader(0x1001);
    shader->setData(declaration, program.data());
    EXPECT_EQ(shader->declaration().size(), 3u);
    EXPECT_EQ(shader->function().size(), 9u);
    std::uint32_t hash = crc32::update(std::as_bytes(std::span(declaration)), crc32::kSeed);
    hash = crc32::update(std::as_bytes(std::span(program)), hash);
    EXPECT_EQ(shader->hash(), hash);
    EXPECT_EQ(shader->fvf(), 0x1001u);
    shader->addRef();
    EXPECT_EQ(shader->release(), 0); // deletes itself

    VertexShaderCache cache;
    mgD3DVertexShader* made = cache.createFromDecl(declaration, program.data());
    ASSERT_NE(made, nullptr);
    EXPECT_EQ(made->refCount(), 2);
    EXPECT_EQ(cache.size(), 1u);
    VertexShaderRef* ref = new VertexShaderRef();
    ref->addRef();
    ref->setShader(made);
    EXPECT_EQ(made->refCount(), 3);
    made->release();
    VertexShaderRef* copy = nullptr;
    ASSERT_TRUE(ref->clone(&copy));
    ASSERT_NE(copy, nullptr);
    EXPECT_EQ(copy->shader(), made);
    EXPECT_EQ(made->refCount(), 3);
    copy->release(); // the copy had no reference of its own: deleted
    EXPECT_EQ(made->refCount(), 2);
    mgVertexShader* got = nullptr;
    ref->getShader(&got);
    EXPECT_EQ(got, made);
    got->release();
    ref->release();
    EXPECT_EQ(made->refCount(), 1); // the cache's, released by its destructor
}

// MA 0x00037940, 0x000378d0, 0x00037990, 0x00037ad0: counting is off by
// default; the text lists the last frame's figures.
TEST(RenderStatistics, TextAndReset) {
    RenderStats stats;
    stats.countMesh(nullptr);
    EXPECT_EQ(stats.meshes(), 0);
    stats.setEnabled(true);
    stats.endFrame();
    EXPECT_EQ(stats.text(),
              "Meshes rendered: 0\nVertices rendered: 0\nPolygons rendered: 0\nQuad meshes rendered: 0\n");
}

// MA 0x000336e0 MaterialRenderState::Equals, 0x0003c330 SetAlpha.
TEST(MaterialRenderStates, EqualsAndAlpha) {
    MaterialRenderState a;
    MaterialRenderState b;
    b.bits = 5;
    EXPECT_TRUE(equals(a, b)) << "both masks 0";
    a.mask = 1;
    EXPECT_FALSE(equals(a, b));
    b.mask = 1;
    a.bits = 5;
    EXPECT_TRUE(equals(a, b));
    b.alpha = -0.0f;
    EXPECT_FALSE(equals(a, b)) << "floats compare as bits";
    EXPECT_TRUE(a.setAlpha(0.5f));
    EXPECT_EQ(a.alpha, 0.5f);
    EXPECT_EQ(a.mask, 0x41u);
    EXPECT_FALSE(a.setAlpha(1.5f));
    EXPECT_FALSE(a.setAlpha(-0.25f));
    EXPECT_EQ(a.alpha, 0.5f);
    EXPECT_TRUE(a.setAlpha(std::numeric_limits<float>::quiet_NaN())) << "a NaN passes both tests";
}

// MA 0x000393f0 (the mip-level view's LOD bias), MA 0x00039450 (its
// colours), MA 0x0003e7e0.
TEST(MipLevels, BiasColoursAndLevels) {
    EXPECT_EQ(MipLevelDebug::lodBias(256, 64), -2.0);
    EXPECT_EQ(MipLevelDebug::lodBias(256, 1024), 2.0);
    EXPECT_EQ(MipLevelDebug::lodBias(256, 256), 0.0);
    EXPECT_EQ(MipLevelDebug::lodBias(256, 100), 1.0);
    MipLevelDebug mip;
    EXPECT_FALSE(mip.enabled());
    EXPECT_EQ(mip.colors()[0], 0xffff);
    EXPECT_EQ(mip.colors()[1], 0xf800);
    EXPECT_EQ(mip.colors()[5], 0x001f);
    EXPECT_EQ(levelsDownTo4x4(256, 64), 5);
    EXPECT_EQ(levelsDownTo4x4(64, 256), 5);
    EXPECT_EQ(levelsDownTo4x4(4, 4), 1);
    EXPECT_EQ(levelsDownTo4x4(8, 8), 2);
    EXPECT_EQ(levelsDownTo4x4(2, 8), 0);
    EXPECT_EQ(levelsDownTo4x4(100, 64), 1);
}

// MA 0x0003c310, 0x0003c150, 0x0003c130: the overlay quad shader's
// settings (its program needs the executable; without it the reference
// holds no shader).
TEST_F(RendererFixture, OverlayQuadShaderSettings) {
    auto* shader = new OverlayQuadShader();
    shader->addRef();
    EXPECT_EQ(shader->fvf(), 0x1001u);
    shader->setColor(0x80402010);
    EXPECT_EQ(shader->color(), 0x80402010u);
    shader->setOffset(0.5f, -0.5f, 3.0f);
    EXPECT_EQ(shader->offset(), (Vec3{0.5f, -0.5f, 3.0f}));
    shader->setScale(2.0f, 4.0f);
    EXPECT_EQ(shader->scaleX(), 2.0f);
    EXPECT_TRUE(shader->apply());
    // Slot 5 (vtable 0x2ea888) is the /OPT:ICF `return false` (MA
    // 0x0021cca0): copying into the overlay shader changes nothing...
    auto* plain = new VertexShaderRef();
    plain->addRef();
    EXPECT_FALSE(shader->copyFrom(*plain));
    EXPECT_EQ(shader->fvf(), 0x1001u);
    // ...while a clone (slot 4, MA 0x00035870) is a plain reference that
    // copies through its own slot 5 (MA 0x00035950).
    VertexShaderRef* copy = nullptr;
    EXPECT_TRUE(shader->clone(&copy));
    ASSERT_NE(copy, nullptr);
    EXPECT_EQ(copy->fvf(), 0x1001u);
    copy->release();
    plain->release();
    shader->release();
}

// MA 0x000341a0 MaterialRenderState::SetBlend, MA 0x00033720 (the texture
// binding's constructor).
TEST(MaterialRenderStates, BlendModes) {
    MaterialRenderState s;
    s.bits = 0x3;
    ASSERT_TRUE(s.setBlend(2));
    EXPECT_EQ(s.bits, 0x3u | (2u << 2));
    EXPECT_EQ(s.mask, 0x102u);
    ASSERT_TRUE(s.setBlend(1));
    EXPECT_EQ(s.bits, 0x3u | (1u << 2) | 0x400u);
    ASSERT_TRUE(s.setBlend(9)); // only bits 4:2 are kept
    EXPECT_EQ(s.bits & 0x1cu, (9u << 2) & 0x1cu);
    EXPECT_NE(s.bits & 0x400u, 0u);
    const MaterialTextureBinding binding;
    EXPECT_EQ(binding.texture, nullptr);
    EXPECT_TRUE(binding.flag);
}
