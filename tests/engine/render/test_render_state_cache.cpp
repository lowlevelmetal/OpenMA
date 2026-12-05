// Unit E03: the render-state cache (MA 0x0003bb70-0x0003c0c0) and the device
// wrapper's state switches (MA 0x00037550-0x000377c0), without a device: the
// cache counts the writes it lets through.
#include "engine/render/RenderStateCache.h"
#include "engine/render/mgD3DDevice.h"
#include "xgfx/XboxD3D.h"

#include <gtest/gtest.h>

using namespace ma::engine;
namespace x = ma::xgfx;

namespace {

struct CacheFixture : ::testing::Test {
    void SetUp() override {
        RenderStateCache::destroyInstance();
        RenderStateCache::instance().reset(nullptr);
    }
    void TearDown() override { RenderStateCache::destroyInstance(); }
    RenderStateCache& cache() { return RenderStateCache::instance(); }
};

} // namespace

// MA 0x0003bbf0 SetRenderState: a value equal to the slot's is filtered
// unless the slot is dirty; Reset (MA 0x0003bdd0) makes every slot dirty.
TEST_F(CacheFixture, RedundantRenderStatesAreFiltered) {
    const auto writes = cache().deviceWrites();
    cache().setRenderState(x::D3DRS_ZENABLE, 0); // dirty after Reset: written although 0 == 0
    EXPECT_EQ(cache().deviceWrites(), writes + 1);
    cache().setRenderState(x::D3DRS_ZENABLE, 0);
    EXPECT_EQ(cache().deviceWrites(), writes + 1);
    cache().setRenderState(x::D3DRS_ZENABLE, 1);
    EXPECT_EQ(cache().deviceWrites(), writes + 2);
    EXPECT_EQ(cache().renderState(x::D3DRS_ZENABLE).value, 1u);
    EXPECT_EQ(cache().renderState(x::D3DRS_ZENABLE).flags, 0u);
    cache().reset(nullptr);
    EXPECT_EQ(cache().renderState(x::D3DRS_ZENABLE).flags, RenderStateCache::kDirty);
    cache().setRenderState(x::D3DRS_ZENABLE, 1); // same value, but dirty
    EXPECT_EQ(cache().deviceWrites(), writes + 3);
}

// MA 0x0003bc30 LockRenderState: a locked state ignores writes; Reset
// unlocks it.
TEST_F(CacheFixture, LockedStatesIgnoreWrites) {
    cache().setRenderState(x::D3DRS_ALPHAREF, 0x10);
    cache().lockRenderState(x::D3DRS_ALPHAREF, true);
    const auto writes = cache().deviceWrites();
    cache().setRenderState(x::D3DRS_ALPHAREF, 0x20);
    EXPECT_EQ(cache().deviceWrites(), writes);
    EXPECT_EQ(cache().renderState(x::D3DRS_ALPHAREF).value, 0x10u);
    cache().lockRenderState(x::D3DRS_ALPHAREF, false);
    cache().setRenderState(x::D3DRS_ALPHAREF, 0x20);
    EXPECT_EQ(cache().renderState(x::D3DRS_ALPHAREF).value, 0x20u);
    cache().lockRenderState(x::D3DRS_ALPHAREF, true);
    cache().reset(nullptr);
    EXPECT_EQ(cache().renderState(x::D3DRS_ALPHAREF).flags & RenderStateCache::kLocked, 0u);
}

// MA 0x0003bba0 SetTextureStageState filters like render states, per stage;
// MA 0x0003bb70 SetTexture always writes, and only stages 0-3.
TEST_F(CacheFixture, StageStatesFilterTexturesDoNot) {
    const auto writes = cache().deviceWrites();
    cache().setTextureStageState(1, x::D3DTSS_COLOROP, x::D3DTOP_MODULATE);
    cache().setTextureStageState(1, x::D3DTSS_COLOROP, x::D3DTOP_MODULATE);
    cache().setTextureStageState(2, x::D3DTSS_COLOROP, x::D3DTOP_MODULATE);
    EXPECT_EQ(cache().deviceWrites(), writes + 2);
    cache().setTexture(0, nullptr);
    cache().setTexture(0, nullptr);
    cache().setTexture(4, nullptr);
    EXPECT_EQ(cache().deviceWrites(), writes + 4);
    EXPECT_EQ(cache().texture(0).flags, 0u);
    EXPECT_EQ(cache().texture(4).flags, RenderStateCache::kDirty);
}

// MA 0x000371e0 CompareFuncToD3DCMP: no "equal", 0 for anything else.
TEST(DeviceWrapper, CompareFunctions) {
    EXPECT_EQ(compareFuncToD3DCMP(0), x::D3DCMP_ALWAYS);
    EXPECT_EQ(compareFuncToD3DCMP(1), x::D3DCMP_NEVER);
    EXPECT_EQ(compareFuncToD3DCMP(2), x::D3DCMP_LESS);
    EXPECT_EQ(compareFuncToD3DCMP(3), x::D3DCMP_LESSEQUAL);
    EXPECT_EQ(compareFuncToD3DCMP(4), x::D3DCMP_GREATER);
    EXPECT_EQ(compareFuncToD3DCMP(5), x::D3DCMP_GREATEREQUAL);
    EXPECT_EQ(compareFuncToD3DCMP(6), x::D3DCMP_NOTEQUAL);
    EXPECT_EQ(compareFuncToD3DCMP(7), 0u);
}

// MA 0x000370b0 BuildPresentParameters.
TEST(DeviceWrapper, PresentParameters) {
    DisplaySettings settings;
    x::D3DPRESENT_PARAMETERS pp;
    ASSERT_TRUE(mgD3DDevice::buildPresentParameters(settings, pp));
    EXPECT_EQ(pp.BackBufferWidth, 640u);
    EXPECT_EQ(pp.BackBufferHeight, 480u);
    EXPECT_EQ(pp.BackBufferFormat, x::D3DFMT_X8R8G8B8);
    EXPECT_EQ(pp.AutoDepthStencilFormat, x::D3DFMT_D24S8);
    EXPECT_EQ(pp.BackBufferCount, 1u);
    EXPECT_EQ(pp.SwapEffect, 1u);
    EXPECT_EQ(pp.MultiSampleType, x::D3DMULTISAMPLE_NONE);
    EXPECT_EQ(pp.FullScreen_PresentationInterval, x::D3DPRESENT_INTERVAL_IMMEDIATE);
    settings.vsync = true;
    settings.depthMode = 1;
    settings.multisample = 2;
    settings.refreshRate = 60;
    ASSERT_TRUE(mgD3DDevice::buildPresentParameters(settings, pp));
    EXPECT_EQ(pp.BackBufferFormat, x::D3DFMT_R5G6B5);
    EXPECT_EQ(pp.AutoDepthStencilFormat, x::D3DFMT_D16);
    EXPECT_EQ(pp.MultiSampleType, x::D3DMULTISAMPLE_2_SAMPLES_MULTISAMPLE_QUINCUNX);
    EXPECT_EQ(pp.FullScreen_PresentationInterval, x::D3DPRESENT_INTERVAL_TWO_OR_IMMEDIATE);
    EXPECT_EQ(pp.FullScreen_RefreshRateInHz, 60u);
    settings.windowed = true; // the 32-bit display refuses the 16-bit depth mode
    EXPECT_FALSE(mgD3DDevice::buildPresentParameters(settings, pp));
}

// MA 0x00037550 SetRenderMode, 0x00037640 EnableTest, 0x00037700
// SetStencilOps, 0x000377c0 SetAlphaTest.
TEST_F(CacheFixture, DeviceStateSwitches) {
    mgD3DDevice device(1);
    EXPECT_TRUE(device.renderMode(mgD3DDevice::kColor));
    EXPECT_TRUE(device.renderMode(mgD3DDevice::kZWrite));
    EXPECT_FALSE(device.renderMode(mgD3DDevice::kStencil));
    ASSERT_TRUE(device.setRenderMode(mgD3DDevice::kColor, false));
    EXPECT_EQ(cache().renderState(x::D3DRS_ALPHABLENDENABLE).value, 1u);
    EXPECT_EQ(cache().renderState(x::D3DRS_SRCBLEND).value, x::D3DBLEND_ZERO);
    EXPECT_EQ(cache().renderState(x::D3DRS_DESTBLEND).value, x::D3DBLEND_ONE);
    EXPECT_FALSE(device.renderMode(mgD3DDevice::kColor));
    ASSERT_TRUE(device.setRenderMode(mgD3DDevice::kColor, true));
    EXPECT_EQ(cache().renderState(x::D3DRS_ALPHABLENDENABLE).value, 0u);
    EXPECT_EQ(cache().renderState(x::D3DRS_SRCBLEND).value, x::D3DBLEND_ONE);
    EXPECT_EQ(cache().renderState(x::D3DRS_DESTBLEND).value, x::D3DBLEND_ZERO);
    EXPECT_FALSE(device.setRenderMode(5, true));
    ASSERT_TRUE(device.enableTest(3, true));
    EXPECT_EQ(cache().renderState(x::D3DRS_STENCILENABLE).value, 1u);
    EXPECT_FALSE(device.enableTest(4, true));
    ASSERT_TRUE(device.setStencilOps(2, 3, 7));
    EXPECT_EQ(cache().renderState(x::D3DRS_STENCILPASS).value, x::D3DSTENCILOP_INCR);
    EXPECT_EQ(cache().renderState(x::D3DRS_STENCILFAIL).value, x::D3DSTENCILOP_DECR);
    EXPECT_EQ(cache().renderState(x::D3DRS_STENCILREF).value, 7u);
    // ALPHAREF = ftol(ref * 255.0f), then both states locked.
    ASSERT_TRUE(device.setAlphaTest(true, 0.5f));
    EXPECT_EQ(cache().renderState(x::D3DRS_ALPHAREF).value, 127u);
    EXPECT_NE(cache().renderState(x::D3DRS_ALPHAREF).flags & RenderStateCache::kLocked, 0u);
    cache().setRenderState(x::D3DRS_ALPHATESTENABLE, 0);
    EXPECT_EQ(cache().renderState(x::D3DRS_ALPHATESTENABLE).value, 1u);
    ASSERT_TRUE(device.setAlphaTest(false, 0.9f)); // unlocks without writing
    EXPECT_EQ(cache().renderState(x::D3DRS_ALPHAREF).value, 127u);
    EXPECT_EQ(cache().renderState(x::D3DRS_ALPHAREF).flags & RenderStateCache::kLocked, 0u);
}
