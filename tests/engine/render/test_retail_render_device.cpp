// Unit E03, retail: the renderer made on an RHI device (headless, both
// backends), the device cleared through mgD3DRenderer::Clear, the default
// states set by Init, and a quad drawn with the overlay quad shader (the
// game's own vertex program 0x345bf0, read from the user's executable) through
// the renderer's shader cache, constants and state cache; the frame is read
// back and probed. Skips without game data or without a usable backend.
#include "TestData.h"
#include "engine/render/EmbeddedPrograms.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/VertexShaderRef.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgVertexShader.h"
#include "platform/Platform.h"
#include "render/Renderer.h"
#include "xgfx/Device.h"
#include "xgfx/EmbeddedShaders.h"
#include "xgfx/VertexProgram.h"
#include "xgfx/Xbe.h"
#include "xgfx/XboxD3D.h"

#include <SDL3/SDL_hints.h>
#include <gtest/gtest.h>

#include <array>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>

using namespace ma;
using namespace ma::engine;
namespace x = ma::xgfx;

namespace {

std::shared_ptr<const x::XbeImage> gameXbe() {
    const auto* disc = test::gameData();
    const auto* source = test::gameSource();
    if (!disc || !source || source->identityFile.empty())
        return nullptr;
    auto bytes = disc->readAll(source->identityFile);
    if (!bytes)
        return nullptr;
    auto xbe = x::XbeImage::parse(std::move(*bytes));
    return xbe ? std::make_shared<const x::XbeImage>(std::move(*xbe)) : nullptr;
}

struct Rgb {
    int r = 0, g = 0, b = 0;
};

Rgb pixel(const render::Image& image, int px, int py) {
    const std::uint8_t* p =
        &image.pixels[(static_cast<std::size_t>(py) * image.width + static_cast<std::size_t>(px)) * 4];
    return {p[0], p[1], p[2]};
}

// The quad's vertices as CreateFullscreenQuad (MA 0x00035370) lays them out:
// x, y, z, u, v; the indices 0 1 2 3 2 1.
constexpr std::array<float, 20> kQuad = {-1, 1, 0, 0, 0, 1, 1, 0, 1, 0, -1, -1, 0, 0, 1, 1, -1, 0, 1, 1};
constexpr std::array<std::uint16_t, 6> kIndices = {0, 1, 2, 3, 2, 1};

// What FVFToVertexDeclaration (MA 0x0003e370, unit E05, pending) makes of
// the FVF flags 0x1001: the position in v0, one UV set in v9.
constexpr std::array<std::uint32_t, 4> kDeclaration = {x::D3DVSD_STREAM(0),
                                                       x::D3DVSD_REG(0, x::D3DVSDT_FLOAT3),
                                                       x::D3DVSD_REG(9, x::D3DVSDT_FLOAT2), x::D3DVSD_END};

// One frame on `backend`; nullopt when the backend cannot be made.
std::optional<render::Image> drawFrame(render::Backend backend, std::string* failure) {
    render::RendererConfig config;
    config.settings.backend = backend;
    config.settings.windowMode = platform::WindowMode::Windowed;
    config.settings.windowWidth = 320;
    config.settings.windowHeight = 240;
    config.settings.msaa = 1;
    config.settings.renderScale = 1.0f;
    config.settings.vsync = render::VsyncMode::Off;
    config.hiddenWindow = true;
    std::string error;
    auto rhi = render::createRenderer(config, &error);
    if (!rhi || rhi->device->backend() != backend)
        return std::nullopt;
    render::Device& dev = *rhi->device;
    render::Image image;
    {
        mgD3DRenderer* renderer = mgD3DRenderer::instance();
        DisplaySettings settings; // 640x480, as the game asks
        if (!renderer->init({0, &dev}, settings)) {
            *failure = "Init failed";
            delete renderer;
            return std::nullopt;
        }
        // The overlay quad shader with the program through the renderer's
        // cache (slot 58), its constants through slot 60.
        auto* overlay = new OverlayQuadShader();
        overlay->addRef();
        mgVertexShader* shader = renderer->createVertexShaderFromDecl(
            kDeclaration.data(), embeddedVertexProgram(OverlayQuadShader::kProgram));
        overlay->setShader(shader);
        if (shader != nullptr)
            shader->release();
        overlay->setColor(0xff30c050);
        overlay->setOffset(0.0f, 0.0f, 0.0f);
        overlay->setScale(0.5f, 0.5f);
        bool drew = false;
        for (int attempt = 0; attempt < 10 && !drew; ++attempt) {
            if (!dev.beginFrame())
                continue;
            renderer->clear(0x1 | 0x2 | 0x4 | 0x10, 0xff204060, 1.0f, 0);
            renderer->beginScene();
            RenderStateCache& cache = RenderStateCache::instance();
            cache.setRenderState(x::D3DRS_CULLMODE, x::D3DCULL_NONE);
            cache.setTextureStageState(0, x::D3DTSS_COLOROP, x::D3DTOP_SELECTARG1);
            cache.setTextureStageState(0, x::D3DTSS_COLORARG1, x::D3DTA_DIFFUSE);
            cache.setTextureStageState(0, x::D3DTSS_ALPHAOP, x::D3DTOP_SELECTARG1);
            cache.setTextureStageState(0, x::D3DTSS_ALPHAARG1, x::D3DTA_DIFFUSE);
            overlay->apply();
            if (auto* d3dShader = static_cast<mgD3DVertexShader*>(overlay->shader()))
                d3dShader->set(0);
            renderer->device()->DrawIndexedVerticesUP(x::D3DPT_TRIANGLELIST, 6, kIndices.data(), kQuad.data(),
                                                      5 * sizeof(float));
            renderer->endScene();
            renderer->present();
            dev.beginOverlay({0, 0, 0, 1});
            dev.endOverlay();
            dev.requestCapture();
            dev.endFrame();
            if (!dev.readCapture(image))
                *failure = "no capture";
            dev.waitIdle();
            drew = true;
        }
        if (!drew)
            *failure = "no frame";
        overlay->release();
        delete renderer; // Shutdown: the managers, the device, the state cache
    }
    return image;
}

} // namespace

TEST(RetailRenderDevice, ClearsAndDrawsTheOverlayQuadOnBothBackends) {
    MA_REQUIRE_GAME_DATA();
    auto xbe = gameXbe();
    ASSERT_NE(xbe, nullptr) << "the game source's executable does not read";
    setGameExecutable(xbe);
    std::string error;
    ASSERT_NE(embeddedVertexProgram(OverlayQuadShader::kProgram), nullptr);
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "offscreen", SDL_HINT_OVERRIDE);
    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
    platform::InitOptions init;
    init.gamepad = false;
    if (!platform::init(init, &error))
        GTEST_SKIP() << "no platform: " << error;
    int drawn = 0;
    for (const render::Backend backend : {render::Backend::Vulkan, render::Backend::OpenGL}) {
        std::string failure;
        const auto image = drawFrame(backend, &failure);
        if (!image) {
            EXPECT_TRUE(failure.empty()) << failure;
            continue;
        }
        ++drawn;
        ASSERT_TRUE(failure.empty()) << failure;
        ASSERT_EQ(image->width, 320u);
        ASSERT_EQ(image->height, 240u);
        // The clear colour in a corner, the quad's colour in the middle.
        const Rgb corner = pixel(*image, 4, 4);
        EXPECT_NEAR(corner.r, 0x20, 2);
        EXPECT_NEAR(corner.g, 0x40, 2);
        EXPECT_NEAR(corner.b, 0x60, 2);
        const Rgb middle = pixel(*image, 160, 120);
        EXPECT_NEAR(middle.r, 0x30, 2);
        EXPECT_NEAR(middle.g, 0xc0, 2);
        EXPECT_NEAR(middle.b, 0x50, 2);
    }
    setGameExecutable(nullptr);
    platform::shutdown();
    if (drawn == 0)
        GTEST_SKIP() << "neither backend is available";
}
