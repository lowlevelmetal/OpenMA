#include "engine/render/mgD3DRenderer.h"

#include "core/StringUtil.h"
#include "engine/bootstrap/StaticObjects.h"
#include "engine/core/Memory.h"
#include "engine/render/D3D.h"
#include "engine/render/D3DLightMgr.h"
#include "engine/render/E03Pending.h"
#include "engine/render/FixedFunctionShader.h"
#include "engine/render/IndexData.h"
#include "engine/render/MeshManager.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/RenderTargetStack.h"
#include "engine/render/TextureManager.h"
#include "engine/render/VertexData.h"
#include "engine/render/VertexShaderRef.h"
#include "engine/render/materials/InternalMaterial.h"
#include "engine/render/materials/MaterialManager.h"
#include "engine/render/materials/mgMaterial.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DTexture.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/render/mgMesh.h"
#include "engine/render/mgTexture.h"
#include "engine/render/mgVertexShader.h"
#include "xgfx/Device.h"
#include "xgfx/XboxD3D.h"

#include <algorithm>
#include <bit>
#include <cstring>

namespace ma::engine {

namespace {

mgD3DRenderer* g_renderer = nullptr; // 0x367618
bool g_rendererShutDown = false;     // 0x367610 (nothing in the executable sets it)
bool g_rendererUsed = false;         // 0x367614
mem::Heap* g_rendererHeap = nullptr; // 0x367620
float g_lastStatsSeconds = 0.0f;     // 0x367624
// The mesh and material of the draw in progress (0x367630, 0x36762c): kept
// in globals by DrawMeshPasses, read by nothing else.
mgMesh* g_currentMesh = nullptr;
mgMaterialBase* g_currentMaterial = nullptr;

// Every material the renderer holds is an mgMaterial (unit E05), whose slots
// 16-25 the draw path calls.
mgMaterial* asMaterial(mgMaterialBase* material) {
    return static_cast<mgMaterial*>(material);
}

} // namespace

mem::Heap* rendererHeap() {
    if (g_rendererHeap == nullptr)
        mem::createHeap(0x7fffffff, "GraphRend\\Renderer", &g_rendererHeap);
    return g_rendererHeap;
}

X87 bootStopwatchSeconds() {
    const Stopwatch::TickSource ticks = statics::stopwatchTicks();
    if (ticks.now == nullptr)
        return 0.0;
    return static_cast<X87>(ticks.now() - statics::profileStartTicks()) * ticks.secondsPerTick;
}

// --- The singleton ----------------------------------------------------------------------------

// MA 0x000335b0 Renderer::Instance
mgD3DRenderer* mgD3DRenderer::instance() {
    if (g_renderer == nullptr)
        new mgD3DRenderer(); // the constructor sets g_renderer
    return g_renderer;
}

// MA 0x00033620 Renderer::Get
mgD3DRenderer* mgD3DRenderer::get() {
    if (g_rendererShutDown)
        return nullptr;
    mgD3DRenderer* renderer = instance();
    if (renderer != nullptr)
        g_rendererUsed = true;
    return renderer;
}

// MA 0x00033670 Renderer::GetChecked
bool mgD3DRenderer::getChecked(mgD3DRenderer** out) {
    if (g_rendererShutDown) {
        *out = nullptr;
        return false;
    }
    mgD3DRenderer* renderer = instance();
    if (renderer != nullptr)
        g_rendererUsed = true;
    *out = renderer;
    return renderer != nullptr;
}

// MA 0x00033640 mgRenderer::Destroy
bool mgD3DRenderer::destroy() {
    if (!g_rendererUsed || g_rendererShutDown)
        return false;
    delete g_renderer; // slot 67, the deleting destructor
    return true;
}

// MA 0x00034120
void mgD3DRenderer::forgetInstance() {
    g_renderer = nullptr;
}

mgD3DRenderer* mgD3DRenderer::current() {
    return g_renderer;
}

// --- Construction ----------------------------------------------------------------------------

// MA 0x000350d0 mgD3DRenderer::mgD3DRenderer (the abstract base's
// constructor, MA 0x00033790, only sets its vtable; RenderStats' is MA
// 0x00037940; the MipLevelDebug at +0x94 is MA 0x00039450)
mgD3DRenderer::mgD3DRenderer() {
    g_renderer = this;
    m_cachedState.construct(); // MA 0x0003d530
    rendererHeap();
}

// MA 0x000351e0 mgD3DRenderer::~mgD3DRenderer, MA 0x00035270 (deleting)
// (MA 0x00052960 frees the camera list, MA 0x0006c450 the statistics text)
mgD3DRenderer::~mgD3DRenderer() {
    if (m_initialised)
        shutdown();
    g_renderer = nullptr;
}

// slot 0 MA 0x000354f0 mgD3DRenderer::Init
bool mgD3DRenderer::init(const RenderWindow& window, const DisplaySettings& settings) {
    if (m_initialised)
        return false;
    m_window = window.rhi;
    m_direct3d = 1; // Direct3DCreate8: the Xbox's is a constant
    if (m_direct3d == 0)
        return false;
    rendererHeap();
    m_deviceWrapper = std::make_unique<mgD3DDevice>(m_direct3d);
    if (!m_deviceWrapper->create(m_window, settings))
        return false;
    m_device = m_deviceWrapper->device();
    m_textures = new TextureManager(m_device); // MA 0x0003b8b0 (operator new 0xc)
    m_textures->setFileManager(m_files);
    m_materials = new MaterialManager(m_device); // MA 0x0003ac30 (operator new 0xc)
    m_materials->setFileManager(m_files);
    m_meshes = new MeshManager(m_device, m_materials); // MA 0x00039e30 (operator new 0x18)
    m_meshes->setFileManager(m_files);
    m_lights = std::make_unique<D3DLightMgr>(m_device);
    m_shaderCache = std::make_unique<VertexShaderCache>();
    RenderStateCache::instance().reset(m_device);
    m_renderTargets = std::make_unique<RenderTargetStack>(m_device, m_textures);
    m_renderTargets->captureBackBuffer();
    setCullMode(m_cullMode); // slot 52
    setDefaultRenderStates();
    mgMaterialBase* material = nullptr;
    m_materials->createByType(0, &material); // MA 0x0003a5f0
    m_defaultMaterial = material;
    if (m_cachedMaterial != nullptr)
        asMaterial(m_cachedMaterial)->endPass(0, m_device); // slot 17
    if (m_cachedMaterial != nullptr)
        m_cachedMaterial->release();
    m_cachedMaterial = nullptr;
    m_fullscreenQuad = createFullscreenQuad();
    VertexShaderRef* shader = new OverlayQuadShader(); // VertexShaderHeap::Alloc(0x28)
    if (m_fullscreenQuad != nullptr)                   // OpenMA: null while unit E05 is pending
        m_fullscreenQuad->setVertexShader(shader);     // slot 7
    m_initialised = true;
    return true;
}

// slot 1 MA 0x00034f20 mgD3DRenderer::Shutdown
bool mgD3DRenderer::shutdown() {
    if (!m_initialised)
        return false;
    if (m_fullscreenQuad != nullptr) {
        m_fullscreenQuad->setVertexShader(nullptr); // slot 7
        m_fullscreenQuad->release();                // slot 29
        m_fullscreenQuad = nullptr;
    }
    if (m_defaultMaterial != nullptr) // OpenMA: the original releases it unchecked
        m_defaultMaterial->release();
    m_environmentMap.reset();
    if (m_overlayMaterial != nullptr) {
        m_overlayMaterial->release();
        m_overlayMaterial = nullptr;
    }
    if (!m_cameras.empty())
        destroyAllCameras();
    m_mipLevelDebug.setEnabled(false, m_materials);
    m_lights.reset(); // MA 0x00035c80, then operator delete
    delete m_meshes;  // slot 0
    m_meshes = nullptr;
    delete m_materials; // slot 0, MA 0x0003ad30
    m_materials = nullptr;
    delete m_textures; // slot 0
    m_textures = nullptr;
    m_shaderCache.reset();   // MA 0x00036520
    m_renderTargets.reset(); // MA 0x00036cc0
    if (m_deviceWrapper != nullptr)
        m_deviceWrapper->release();
    m_deviceWrapper.reset();
    m_device = nullptr;
    RenderStateCache::instance();
    RenderStateCache::destroyInstance();
    m_initialised = false;
    return true;
}

// slot 2 MA 0x00034af0 mgD3DRenderer::ResetDevice: the textures are told
// first (MA 0x0003b210); after the reset, the state cache, the default
// states, the active camera's viewport ({0, 0, width - 1, height - 1}, one
// pixel smaller than CreateCamera's) and the fog.
bool mgD3DRenderer::resetDevice(const DisplaySettings& settings) {
    if (m_textures != nullptr)      // OpenMA: before Init
        m_textures->beforeReset();  // MA 0x0003b210
    if (m_deviceWrapper == nullptr) // OpenMA: before Init
        return false;
    const bool reset = m_deviceWrapper->reset(settings);
    if (reset) {
        RenderStateCache::instance().reset(m_device);
        setDefaultRenderStates();
        if (m_activeCamera != nullptr)
            m_activeCamera->setViewport({0, 0, settings.width - 1, settings.height - 1});
        applyFog();
    }
    return reset;
}

// slot 3 MA 0x000337d0
bool mgD3DRenderer::getDisplaySettings(DisplaySettings* out) {
    if (m_deviceWrapper == nullptr) { // OpenMA: before Init
        *out = DisplaySettings{};
        return true;
    }
    *out = m_deviceWrapper->settings();
    return true;
}

// slot 6 MA 0x000340c0
void mgD3DRenderer::getWindow(RenderWindow* out) const {
    out->reserved = 0;
    out->rhi = m_window;
}

// OpenMA: the file manager, given to the texture, material and mesh managers
// too.
void mgD3DRenderer::setFileManager(vfs::FileManager* files) {
    m_files = files;
    if (m_textures != nullptr)
        m_textures->setFileManager(files);
    if (m_materials != nullptr)
        m_materials->setFileManager(files);
    if (m_meshes != nullptr)
        m_meshes->setFileManager(files);
}

// slot 7 MA 0x000340e0
bool mgD3DRenderer::setWindow(const RenderWindow& window) {
    m_window = window.rhi;
    return true;
}

// --- Forwarders to the managers -----------------------------------------------------------------

// slot 8 MA 0x00033980
bool mgD3DRenderer::createMesh(std::int32_t type, VertexGroup* vertices, IndexList* indices,
                               mgMaterialBase* material, mgMesh** out) {
    if (m_meshes == nullptr) { // OpenMA: before Init
        *out = nullptr;
        return false;
    }
    return m_meshes->createMesh(type, vertices, indices, material, out);
}

// slot 9 MA 0x00033970
bool mgD3DRenderer::findMesh(const char* name, mgMesh** out) {
    return m_meshes != nullptr && m_meshes->find(name, out);
}

// slot 10 MA 0x00033990 (a body without a Ghidra function)
bool mgD3DRenderer::cloneMesh(mgMesh* mesh, mgMesh** out) {
    return m_meshes == nullptr || m_meshes->clone(mesh, out);
}

// slot 11 MA 0x00033950
bool mgD3DRenderer::createVertexGroup(std::uint32_t fvf, std::int32_t count, const void* data,
                                      VertexGroup** out) {
    if (m_meshes == nullptr) { // OpenMA: before Init
        *out = nullptr;
        return false;
    }
    return m_meshes->createVertexGroup(fvf, count, data, out);
}

// slot 12 MA 0x00033960
bool mgD3DRenderer::createIndexList(std::int32_t count, const std::uint16_t* indices, IndexList** out) {
    if (m_meshes == nullptr) { // OpenMA: before Init
        *out = nullptr;
        return false;
    }
    return m_meshes->createIndexList(count, indices, out);
}

// slot 13 MA 0x00033ad0
bool mgD3DRenderer::createMaterial(std::int32_t type, mgMaterialBase** out) {
    // OpenMA: no manager before Init.
    if (m_materials == nullptr) {
        *out = nullptr;
        return false;
    }
    return m_materials->createByType(type, out); // MA 0x0003a5f0
}

// slot 14 MA 0x00033ac0
bool mgD3DRenderer::findMaterial(const char* name, mgMaterialBase** out) {
    return m_materials != nullptr &&
           m_materials->find(name, out); // MA 0x0003a5b0 (OpenMA: no manager before Init)
}

// slot 15 MA 0x00033af0
bool mgD3DRenderer::createTexture(std::int32_t width, std::int32_t height, std::int32_t levels,
                                  std::int32_t format, mgTexture** out) {
    return m_textures != nullptr &&                                          // OpenMA: before Init
           m_textures->createTexture(width, height, levels, format, 0, out); // MA 0x0003b300
}

// slot 16 MA 0x00033ae0
bool mgD3DRenderer::findTexture(const char* name, mgTexture** out) {
    return m_textures != nullptr && m_textures->find(name, out); // MA 0x0003b0e0 (OpenMA: before Init)
}

// slot 17 MA 0x000344c0 mgD3DRenderer::LoadEnvironmentMap
bool mgD3DRenderer::loadEnvironmentMap(const char* path) {
    const std::uint32_t os = mem::bytesInUse(mem::osHeap());
    const std::uint32_t slack = mem::bytesInUse(mem::osSlackHeap());
    std::unique_ptr<xgfx::Texture> cube;
    const bool loaded = loadCubeTextureFromFile(m_device, m_files, path, &cube);
    if (loaded) {
        releaseEnvironmentMap(); // slot 18
        m_environmentMap = std::move(cube);
    }
    const std::uint32_t osAfter = mem::bytesInUse(mem::osHeap());
    const std::uint32_t slackAfter = mem::bytesInUse(mem::osSlackHeap());
    mem::removeUsage(mem::osHeap(), osAfter - os);
    mem::removeUsage(mem::osSlackHeap(), slackAfter - slack);
    mem::addUsage(rendererHeap(), (slackAfter - slack) + (osAfter - os));
    return loaded;
}

// slot 18 MA 0x00034570
bool mgD3DRenderer::releaseEnvironmentMap() {
    if (m_environmentMap != nullptr) {
        if (m_device != nullptr) {
            // OpenMA: xgfx counts no references; unbind before freeing.
            for (std::uint32_t stage = 0; stage < xgfx::kStageCount; ++stage) {
                if (m_device->GetTexture(stage) == m_environmentMap.get())
                    m_device->SetTexture(stage, nullptr);
            }
        }
        m_environmentMap.reset();
    }
    return true;
}

// --- Scenes and the device wrapper ------------------------------------------------------------

// slot 19 MA 0x000343c0
bool mgD3DRenderer::beginScene() {
    m_inScene = true;
    if (m_device != nullptr)
        m_device->BeginScene();
    return true;
}

// slot 20 MA 0x00034d90 mgD3DRenderer::EndScene (the statistics' MA
// 0x000117e0 is the /OPT:ICF `ret`)
bool mgD3DRenderer::endScene() {
    RenderStateCache::instance().reset(m_device);
    if (m_cachedMaterial != nullptr)
        asMaterial(m_cachedMaterial)->endPass(0, m_device); // slot 17
    if (m_cachedMaterial != nullptr)
        m_cachedMaterial->release();
    m_cachedMaterial = nullptr;
    m_inScene = false;
    if (m_device != nullptr)
        m_device->EndScene();
    return true;
}

// slot 21 MA 0x00033890
bool mgD3DRenderer::clear(std::uint32_t flags, std::uint32_t color, float z, std::uint32_t stencil) {
    if (m_deviceWrapper == nullptr) // OpenMA: before Init
        return false;
    return m_deviceWrapper->clear(flags, color, z, stencil);
}

// slot 22 MA 0x000338a0 mgD3DRenderer::Present
bool mgD3DRenderer::present() {
    if (static_cast<X87>(bootStopwatchSeconds()) - g_lastStatsSeconds > 5.0f) {
        m_stats.sampleFrameRate();
        g_lastStatsSeconds = static_cast<float>(bootStopwatchSeconds());
    }
    m_stats.endFrame();
    if (m_deviceWrapper == nullptr) // OpenMA: before Init
        return false;
    return m_deviceWrapper->present();
}

// slot 23 MA 0x000338f0
bool mgD3DRenderer::persistDisplay() {
    return m_deviceWrapper != nullptr && m_deviceWrapper->persistDisplay();
}

// slot 24 MA 0x00033900
bool mgD3DRenderer::setRenderMode(std::int32_t mode, bool on) {
    return m_deviceWrapper != nullptr && m_deviceWrapper->setRenderMode(mode, on);
}

// slot 25 MA 0x00033910
bool mgD3DRenderer::enableTest(std::int32_t kind, bool on) {
    return m_deviceWrapper != nullptr && m_deviceWrapper->enableTest(kind, on);
}

// slot 26 MA 0x00033920
bool mgD3DRenderer::setCompareFunc(std::int32_t kind, std::int32_t func) {
    return m_deviceWrapper != nullptr && m_deviceWrapper->setCompareFunc(kind, func);
}

// slot 27 MA 0x00033930
bool mgD3DRenderer::setStencilOps(std::int32_t pass, std::int32_t fail, std::uint32_t ref) {
    return m_deviceWrapper != nullptr && m_deviceWrapper->setStencilOps(pass, fail, ref);
}

// slot 28 MA 0x00033940
bool mgD3DRenderer::setAlphaTest(bool on, float ref) {
    return m_deviceWrapper != nullptr && m_deviceWrapper->setAlphaTest(on, ref);
}

// slot 29 MA 0x00034280 mgD3DRenderer::SetWorldMatrix
bool mgD3DRenderer::setWorldMatrix(const Mat44& world) {
    if (xgfx::Device* d3d = d3dDevice())
        d3d->SetTransform(xgfx::D3DTS_WORLD, world);
    return true;
}

// slot 30 MA 0x000342a0 mgD3DRenderer::GetWorldMatrix
bool mgD3DRenderer::getWorldMatrix(Mat44* out) {
    if (xgfx::Device* d3d = d3dDevice())
        d3d->GetTransform(xgfx::D3DTS_WORLD, *out);
    return true;
}

// MA 0x00034200 mgD3DRenderer::SetDefaultRenderStates
bool mgD3DRenderer::setDefaultRenderStates() {
    RenderStateCache& cache = RenderStateCache::instance();
    cache.setRenderState(xgfx::D3DRS_LIGHTING, 1);
    cache.setRenderState(xgfx::D3DRS_NORMALIZENORMALS, 1);
    cache.setRenderState(xgfx::D3DRS_ALPHATESTENABLE, 1);
    cache.setRenderState(xgfx::D3DRS_ALPHAFUNC, xgfx::D3DCMP_GREATER);
    cache.setRenderState(xgfx::D3DRS_ALPHAREF, 0xe0);
    cache.setRenderState(xgfx::D3DRS_SPECULARMATERIALSOURCE, xgfx::D3DMCS_MATERIAL);
    cache.setRenderState(xgfx::D3DRS_ZFUNC, xgfx::D3DCMP_LESSEQUAL);
    cache.setRenderState(xgfx::D3DRS_ZENABLE, 1);
    cache.setRenderState(xgfx::D3DRS_DITHERENABLE, 1);
    return true;
}

// --- Fog, culling, z bias --------------------------------------------------------------------------

// MA 0x000342f0 mgD3DRenderer::ApplyFog: FOGCOLOR is the dword of the four
// colour bytes at +0x59 (byte 0 the lowest).
bool mgD3DRenderer::applyFog() {
    RenderStateCache& cache = RenderStateCache::instance();
    if (m_fogEnabled) {
        std::uint32_t color = 0;
        std::memcpy(&color, m_fogColor, sizeof(color));
        cache.setRenderState(xgfx::D3DRS_FOGCOLOR, color);
        cache.setRenderState(xgfx::D3DRS_FOGTABLEMODE, xgfx::D3DFOG_LINEAR);
        cache.setRenderState(xgfx::D3DRS_FOGSTART, std::bit_cast<std::uint32_t>(m_fogStart));
        cache.setRenderState(xgfx::D3DRS_FOGEND, std::bit_cast<std::uint32_t>(m_fogEnd));
    }
    cache.setRenderState(xgfx::D3DRS_FOGENABLE, m_fogEnabled ? 1u : 0u);
    return true;
}

// slot 48 MA 0x00034d30 mgD3DRenderer::SetFogEnable
bool mgD3DRenderer::setFogEnable(bool on) {
    m_fogEnabled = on;
    applyFog();
    return true;
}

// slot 49 MA 0x00034d50 mgD3DRenderer::SetFog
bool mgD3DRenderer::setFog(const std::uint8_t* color, float start, float end) {
    m_fogColor[2] = color[2];
    m_fogColor[1] = color[1];
    m_fogColor[0] = color[0];
    m_fogColor[3] = color[3];
    m_fogStart = start;
    m_fogEnd = end;
    applyFog();
    return true;
}

// slot 51 MA 0x000342c0 mgD3DRenderer::GetFog
void mgD3DRenderer::getFog(std::uint8_t* color, float* start, float* end) const {
    color[2] = m_fogColor[2];
    color[1] = m_fogColor[1];
    color[0] = m_fogColor[0];
    color[3] = m_fogColor[3];
    *start = m_fogStart;
    *end = m_fogEnd;
}

// slot 52 MA 0x00034350 mgD3DRenderer::SetCullMode
bool mgD3DRenderer::setCullMode(std::int32_t mode) {
    m_cullMode = mode;
    std::uint32_t value = xgfx::D3DCULL_NONE;
    if (mode == 1)
        value = xgfx::D3DCULL_CW;
    else if (mode == 2)
        value = xgfx::D3DCULL_CCW;
    return RenderStateCache::instance().setRenderState(xgfx::D3DRS_CULLMODE, value) != 0;
}

// slot 54 MA 0x00034390 mgD3DRenderer::SetZBias
bool mgD3DRenderer::setZBias(float bias) {
    RenderStateCache& cache = RenderStateCache::instance();
    const std::uint32_t value = ftolU32(static_cast<X87>(bias) * 0.16f); // MA 0x2e9e60
    return cache.setRenderState(xgfx::D3DRS_ZBIAS, value) != 0;
}

// slot 55 MA 0x00033870
void mgD3DRenderer::setMipLevelDebug(bool on) {
    m_mipLevelDebug.setEnabled(on, m_materials);
}

// --- Drawing ------------------------------------------------------------------------------------

// MA 0x000337f0
bool mgD3DRenderer::drawMeshSimple(mgMesh* mesh) {
    if (!mesh->draw(m_device)) // slot 32
        return false;
    m_stats.countMesh(mesh);
    return true;
}

// MA 0x000347b0
void mgD3DRenderer::cacheMaterial(mgMaterialBase* material) {
    if (material != nullptr && m_cachedMaterial != nullptr && material == m_cachedMaterial) {
        const MaterialRenderState* state = asMaterial(material)->instanceState(); // slot 19
        if (equals(m_cachedState, *state))
            return;
    }
    if (m_cachedMaterial != nullptr)
        m_cachedMaterial->release();
    m_cachedMaterial = material;
    if (material != nullptr) {
        m_cachedState = *asMaterial(material)->instanceState(); // slot 19
        material->addRef();
    }
}

// MA 0x00034ac0 mgD3DRenderer::FlushCachedMaterial
void mgD3DRenderer::flushCachedMaterial(mgMaterialBase* unused) {
    (void)unused;
    if (m_cachedMaterial != nullptr)
        asMaterial(m_cachedMaterial)->endPass(0, m_device); // slot 17
    if (m_cachedMaterial != nullptr)
        m_cachedMaterial->release();
    m_cachedMaterial = nullptr;
}

// MA 0x00034b70 mgD3DRenderer::DrawMeshPasses
bool mgD3DRenderer::drawMeshPasses(mgMesh* mesh) {
    bool drawn = true;
    g_currentMesh = mesh;
    mesh->bind(m_device); // slot 31
    mgMaterialBase* material = nullptr;
    if (!m_mipLevelDebug.enabled()) {
        g_currentMesh->material(&material); // slot 10
    } else {
        material = m_mipLevelDebug.materialFor(g_currentMesh);
        if (m_cachedMaterial != nullptr)
            m_cachedMaterial->release();
        m_cachedMaterial = nullptr;
    }
    g_currentMaterial = material;
    const std::int32_t params = g_currentMesh->passParams(); // slot 33
    // MA 0x0003c6c0. OpenMA: a mesh without a material draws no pass.
    const std::int32_t passes = g_currentMaterial != nullptr ? asMaterial(g_currentMaterial)->passCount() : 0;
    if (material != nullptr && m_cachedMaterial != nullptr && material == m_cachedMaterial) {
        const MaterialRenderState* state = asMaterial(material)->instanceState(); // slot 19
        if (equals(m_cachedState, *state) && passes == 1 && params == 0) {
            const bool result = drawMeshSimple(g_currentMesh);
            if (g_currentMaterial != nullptr)
                g_currentMaterial->release();
            return result;
        }
    }
    if (m_cachedMaterial != nullptr)
        asMaterial(m_cachedMaterial)->endPass(0, m_device); // slot 17
    for (std::int32_t pass = 0; pass < passes; ++pass) {
        if (asMaterial(g_currentMaterial)->setupPass(pass, params, m_device)) { // slot 16
            mgMesh* current = g_currentMesh;
            if (!current->draw(m_device)) { // slot 32
                drawn = false;
                break;
            }
            m_stats.countMesh(current);
        }
    }
    if (passes == 1 && params == 0) {
        cacheMaterial(material);
        if (g_currentMaterial != nullptr) // OpenMA: null while unit E05 is pending
            g_currentMaterial->release();
        return drawn;
    }
    if (m_cachedMaterial != nullptr)
        m_cachedMaterial->release();
    m_cachedMaterial = nullptr;
    if (g_currentMaterial != nullptr)                             // OpenMA: see the pass count
        asMaterial(g_currentMaterial)->endPass(params, m_device); // slot 17
    if (g_currentMaterial != nullptr)
        g_currentMaterial->release();
    return drawn;
}

// slot 32 MA 0x00034de0 mgD3DRenderer::DrawMesh
bool mgD3DRenderer::drawMesh(mgMesh* mesh) {
    mgMaterialBase* material = nullptr;
    mesh->material(&material);                      // slot 10
    if (material != nullptr)                        // OpenMA: a mesh may have no material
        asMaterial(material)->resetInstanceState(); // slot 20
    if (material != nullptr)
        material->release();
    return drawMeshPasses(mesh);
}

// slot 31 MA 0x00034e20 mgD3DRenderer::DrawMeshWithParams
bool mgD3DRenderer::drawMeshWithParams(mgMesh* mesh, const MaterialRenderState& params) {
    if (params.mask == 0)
        return drawMesh(mesh); // slot 32
    mgMaterialBase* material = nullptr;
    mesh->material(&material); // slot 10
    MaterialRenderState merged = params;
    if (material != nullptr)                          // OpenMA: null while unit E05 is pending
        merged.merge(*material->renderState());       // MA 0x0003d570
    const MaterialRenderState copy = merged;          // MA 0x0003d100 (E05's copy)
    if (material != nullptr)                          // OpenMA: null while unit E04 is pending
        asMaterial(material)->setInstanceState(copy); // slot 18
    if (material != nullptr)
        material->release();
    return drawMeshPasses(mesh);
}

// slot 33 MA 0x00034820
bool mgD3DRenderer::drawMeshNoMaterial(mgMesh* mesh) {
    const bool drawn = mesh->draw(m_device); // slot 32
    if (drawn)
        m_stats.countMesh(mesh);
    if (m_cachedMaterial != nullptr)
        m_cachedMaterial->release();
    m_cachedMaterial = nullptr;
    return drawn;
}

// --- Cameras ------------------------------------------------------------------------------------

// slot 34 MA 0x00035290 mgD3DRenderer::CreateCamera
bool mgD3DRenderer::createCamera(mgD3DCamera** out) {
    auto* camera = new mgD3DCamera(m_device);
    m_cameras.push_back(camera);
    // The device wrapper's first two words (OpenMA: the default settings
    // before Init).
    const DisplaySettings settings =
        m_deviceWrapper != nullptr ? m_deviceWrapper->settings() : DisplaySettings{};
    camera->setViewport({0, 0, settings.width, settings.height}); // slot 5
    if (m_activeCamera == nullptr) {
        m_activeCamera = camera;
        camera->setActive(true);
    }
    *out = camera;
    return true;
}

// slot 35 MA 0x00035070 mgD3DRenderer::DestroyCamera
bool mgD3DRenderer::destroyCamera(mgD3DCamera* camera) {
    const auto found = std::find(m_cameras.begin(), m_cameras.end(), camera);
    if (found == m_cameras.end())
        return false;
    m_cameras.erase(found);
    if (m_activeCamera == camera)
        m_activeCamera = nullptr;
    delete camera; // slot 0
    return true;
}

// slot 36 MA 0x00033820 mgD3DRenderer::SetActiveCamera
bool mgD3DRenderer::setActiveCamera(mgD3DCamera* camera) {
    if (m_activeCamera != nullptr)
        m_activeCamera->setActive(false);
    m_activeCamera = camera;
    if (camera != nullptr) // OpenMA: the original calls it unchecked
        camera->setActive(true);
    return true;
}

// MA 0x00034ec0
bool mgD3DRenderer::destroyAllCameras() {
    for (mgD3DCamera* camera : m_cameras)
        delete camera;
    m_cameras.clear();
    m_activeCamera = nullptr;
    return true;
}

// slots 68-70 MA 0x000340f0, 0x00034100, 0x00034110
const Mat44* mgD3DRenderer::viewMatrix() const {
    return m_activeCamera != nullptr ? m_activeCamera->viewMatrix() : nullptr;
}

const Mat44* mgD3DRenderer::projectionMatrix() const {
    return m_activeCamera != nullptr ? m_activeCamera->projectionMatrix() : nullptr;
}

const Mat44* mgD3DRenderer::activeViewProjectionMatrix() const {
    return m_activeCamera != nullptr ? m_activeCamera->viewProjectionMatrix() : nullptr;
}

// --- Lights ---------------------------------------------------------------------------------------

// slot 38 MA 0x000339a0
bool mgD3DRenderer::createAmbientLight(D3DLight** out) {
    return m_lights != nullptr && m_lights->createAmbientLight(out);
}

// slot 39 MA 0x000339b0
bool mgD3DRenderer::createDirectionalLight(D3DLight** out) {
    return m_lights != nullptr && m_lights->createDirectionalLight(out);
}

// slot 40 MA 0x000339c0
bool mgD3DRenderer::createPointLight(D3DLight** out) {
    return m_lights != nullptr && m_lights->createPointLight(out);
}

// slot 41 MA 0x000339d0
bool mgD3DRenderer::createSpotLight(D3DLight** out) {
    return m_lights != nullptr && m_lights->createSpotLight(out);
}

// slot 42 MA 0x000339f0
bool mgD3DRenderer::addLight(D3DLight* light) {
    return m_lights != nullptr && m_lights->addLight(light);
}

// slot 43 MA 0x000339e0
bool mgD3DRenderer::destroyLight(D3DLight* light) {
    return m_lights != nullptr && m_lights->freeLight(light);
}

// --- The overlay material and the screen overlays ---------------------------------------------

// slot 44 MA 0x00033a00
bool mgD3DRenderer::setOverlayTexture(const char* name) {
    if (m_overlayMaterial != nullptr)
        releaseOverlayMaterial(); // slot 45
    mgMaterialBase* material = nullptr;
    createMaterial(7, &material); // slot 13
    mgTexture* texture = nullptr;
    if (findTexture(name, &texture)) {                                       // slot 16
        static_cast<InternalMaterial*>(material)->setSourceTexture(texture); // MA 0x0003a4e0
        m_overlayMaterial = material;
        return true;
    }
    if (material != nullptr) // OpenMA: null while unit E05 is pending
        material->release();
    m_overlayMaterial = nullptr;
    return false;
}

// slot 45 MA 0x00033a80
bool mgD3DRenderer::releaseOverlayMaterial() {
    if (m_overlayMaterial != nullptr) {
        m_overlayMaterial->release();
        m_overlayMaterial = nullptr;
    }
    return true;
}

// slot 46 MA 0x00033aa0
mgMaterialBase* mgD3DRenderer::overlayMaterial() {
    if (m_overlayMaterial != nullptr)
        m_overlayMaterial->addRef();
    return m_overlayMaterial;
}

// slot 47 MA 0x00034860 mgD3DRenderer::DrawScreenOverlays(items, count,
// source): the overlay material draws its texture into its render target
// (texture 2), which is pushed; with items, `source` goes on the full-screen
// quad's material and each enabled item is drawn as the quad placed at
// (2 (x - 0.5), 2 ((1 - y) - 0.5)) with its scale and colour; the target is
// popped.
bool mgD3DRenderer::drawScreenOverlays(const ScreenOverlay* items, std::int32_t count, mgTexture* source) {
    mgMaterialBase* overlay = overlayMaterial(); // slot 46
    if (overlay == nullptr)
        return false;
    static_cast<InternalMaterial*>(overlay)->renderSourceToTarget(); // MA 0x0003a240
    if (count == 0) {
        overlay->release();
        return true;
    }
    mgTexture* target = nullptr;
    overlay->texture(2, &target);
    pushRenderTarget(target, false, false); // slot 62
    std::int32_t sourceWidth = 0;
    std::int32_t sourceHeight = 0;
    if (source != nullptr) // OpenMA: the original calls it unchecked
        source->getSize(&sourceWidth, &sourceHeight);
    mgMesh* quad = m_fullscreenQuad;
    VertexShaderRef* shaderRef = nullptr;
    if (quad != nullptr)                // OpenMA: the original calls it unchecked
        quad->vertexShader(&shaderRef); // slot 11
    if (shaderRef != nullptr)
        shaderRef->release(); // the mesh keeps its reference
    auto* shader = static_cast<OverlayQuadShader*>(shaderRef);
    std::int32_t targetWidth = 0;
    std::int32_t targetHeight = 0;
    if (target != nullptr)
        target->getSize(&targetWidth, &targetHeight);
    mgMaterialBase* quadMaterial = nullptr;
    if (quad != nullptr)
        quad->material(&quadMaterial); // slot 10
    if (quadMaterial != nullptr) {
        quadMaterial->setTexture({source, true});
        asMaterial(quadMaterial)->resetInstanceState(); // slot 20
    }
    if (quadMaterial != nullptr)                             // OpenMA: a quad may have no material
        asMaterial(quadMaterial)->setupPass(0, 0, m_device); // slot 16
    if (quad != nullptr)
        quad->bind(m_device); // slot 31
    for (std::int32_t i = 0; i < count; ++i) {
        const ScreenOverlay& item = items[i];
        if (!item.enabled)
            continue;
        const float y = static_cast<float>(1.0 - static_cast<X87>(item.y));
        if (shader != nullptr) {
            shader->setColor(item.color);
            const float ox =
                static_cast<float>((static_cast<X87>(item.x) - 0.5f) + (static_cast<X87>(item.x) - 0.5f));
            const float oy = static_cast<float>((static_cast<X87>(y) - 0.5f) + (static_cast<X87>(y) - 0.5f));
            shader->setOffset(ox, oy, 0.0f);
            shader->setScale(item.scaleX, item.scaleY);
        }
        if (quad == nullptr) // OpenMA: no quad without the mesh manager
            continue;
        if (m_deviceWrapper != nullptr && m_deviceWrapper->supportsPixelShaders())
            quad->draw(m_device); // the mesh's slot 32
        else
            drawMesh(quad); // slot 32
    }
    if (quadMaterial != nullptr)
        asMaterial(quadMaterial)->endPass(0, m_device); // slot 17
    if (quadMaterial != nullptr) {
        quadMaterial->setTexture({nullptr, true});
        quadMaterial->release();
    }
    if (target != nullptr)
        target->release();
    overlay->release();
    popRenderTarget(); // slot 63
    return true;
}

// --- Vertex shaders ------------------------------------------------------------------------------

// slot 56 MA 0x00033e20 mgD3DRenderer::CreateVertexShader
VertexShaderRef* mgD3DRenderer::createVertexShaderRef(std::uint32_t fvf, const std::uint32_t* program) {
    auto* ref = new VertexShaderRef();
    mgVertexShader* shader = createVertexShaderFromFvf(fvf, program); // slot 59
    ref->setShader(shader);
    if (shader != nullptr) // OpenMA: null without the program or the device
        shader->release();
    ref->addRef();
    return ref;
}

// slot 71 MA 0x00033ef0
VertexShaderRef* mgD3DRenderer::createVertexShaderRefFromDecl(const std::uint32_t* declaration,
                                                              const std::uint32_t* program) {
    auto* ref = new VertexShaderRef();
    mgVertexShader* shader = createVertexShaderFromDecl(declaration, program); // slot 58
    ref->setShader(shader);
    if (shader != nullptr)
        shader->release();
    ref->addRef();
    return ref;
}

// slot 57 MA 0x00033c70 mgD3DRenderer::GetFixedFunctionShader
VertexShaderRef* mgD3DRenderer::fixedFunctionShader(std::int32_t kind) {
    VertexShaderRef* ref = nullptr;
    if (kind == 0)
        ref = new FixedFunctionShader(); // MA 0x0003b9f0, operator new 0x10 from the shader heap
    if (ref != nullptr)                  // OpenMA: the original takes the reference unchecked
        ref->addRef();
    return ref;
}

// slot 72 MA 0x00033d20 mgD3DRenderer::LoadVertexShader
VertexShaderRef* mgD3DRenderer::loadVertexShader(const char* name) {
    if (str::iequals(name, "SIMPLE"))
        return fixedFunctionShader(0); // slot 57
    auto* ref = new VertexShaderRef();
    mgVertexShader* shader = parseShaderFile(name); // slot 73
    ref->setShader(shader);
    if (shader != nullptr)
        shader->release();
    ref->addRef();
    return ref;
}

// slot 58 MA 0x00033fd0
mgVertexShader* mgD3DRenderer::createVertexShaderFromDecl(const std::uint32_t* declaration,
                                                          const std::uint32_t* program) {
    // OpenMA: no shader without the cache (before Init) or the program (no
    // executable to read it from).
    if (m_shaderCache == nullptr || declaration == nullptr || program == nullptr)
        return nullptr;
    return m_shaderCache->createFromDecl(declaration, program);
}

// slot 59 MA 0x00033fe0
mgVertexShader* mgD3DRenderer::createVertexShaderFromFvf(std::uint32_t fvf, const std::uint32_t* program) {
    if (m_shaderCache == nullptr || program == nullptr) // OpenMA: as slot 58
        return nullptr;
    return m_shaderCache->createFromFvf(fvf, program);
}

// slot 73 MA 0x00033fc0
mgVertexShader* mgD3DRenderer::parseShaderFile(const char* path) {
    if (m_shaderCache == nullptr) // OpenMA: before Init
        return nullptr;
    return m_shaderCache->parseShaderFile(m_files, path);
}

// slot 60 MA 0x00033ff0 mgD3DRenderer::SetVertexShaderConstant
bool mgD3DRenderer::setVertexShaderConstant(std::int32_t reg, const void* data, std::int32_t count) {
    if (xgfx::Device* d3d = d3dDevice())
        d3d->SetVertexShaderConstant(reg, data, static_cast<std::uint32_t>(count));
    return true;
}

// --- Render targets and textures --------------------------------------------------------------

// slot 61 MA 0x00034030
mgTexture* mgD3DRenderer::createRenderTargetTexture(std::int32_t width, std::int32_t height, bool linear) {
    mgTexture* texture = nullptr;
    const bool made = m_textures != nullptr &&                                         // OpenMA: before Init
                      m_textures->createRenderTarget(width, height, linear, &texture); // MA 0x0003b3b0
    return made ? texture : nullptr;
}

// slot 62 MA 0x00034070
bool mgD3DRenderer::pushRenderTarget(mgTexture* texture, bool useDepth, bool scaleViewport) {
    return m_renderTargets != nullptr && m_renderTargets->push(texture, useDepth, scaleViewport);
}

// slot 63 MA 0x00034090
bool mgD3DRenderer::popRenderTarget() {
    return m_renderTargets != nullptr && m_renderTargets->pop();
}

// slot 64 MA 0x00034080
bool mgD3DRenderer::resetRenderTargets() {
    return m_renderTargets != nullptr && m_renderTargets->reset();
}

// slot 66 MA 0x000340a0 mgD3DRenderer::DumpTextureStats
bool mgD3DRenderer::dumpTextureStats(void (*printer)(const char* format, ...)) {
    if (m_textures == nullptr) // OpenMA: before Init
        return false;
    return m_textures->dumpStats(printer); // MA 0x0003b420
}

// slot 65 MA 0x00034590 mgD3DRenderer::SaveTextureToBMP
bool mgD3DRenderer::saveTextureToBmp(mgTexture* texture, const char* path) {
    std::int32_t width = 0;
    std::int32_t height = 0;
    texture->getSize(&width, &height);
    const std::int32_t format = texture->format();
    // The 32-bit formats (A8R8G8B8, X8R8G8B8 and their linear forms) as they
    // are.
    if (format == 0 || format == 6 || format == 1 || format == 7) {
        void* bits = nullptr;
        std::int32_t pitch = 0;
        texture->lockRect(&bits, &pitch, 0);
        e03pending::saveBitmapBmp(path, width, height, bits, pitch); // mgBitmap 0x54 bytes, Allocate, SaveBMP
        texture->unlockRect(0);
        return true;
    }
    // Any other through a copy into an X8R8G8B8 texture (CopyRects).
    xgfx::Texture* d3dSource = static_cast<mgD3DTexture*>(texture)->d3dTexture(); // +0x20
    xgfx::Surface* source = d3dSource != nullptr ? d3dSource->GetSurfaceLevel(0) : nullptr;
    mgTexture* copy = nullptr;
    createTexture(width, height, 0, 1, &copy); // slot 15
    if (copy == nullptr)                       // OpenMA: the original goes on unchecked
        return true;
    xgfx::Texture* d3dCopy = static_cast<mgD3DTexture*>(copy)->d3dTexture(); // +0x20
    xgfx::Surface* destination = d3dCopy != nullptr ? d3dCopy->GetSurfaceLevel(0) : nullptr;
    xgfx::D3DRECT rect;
    rect.x1 = 0;
    rect.y1 = 0;
    rect.x2 = width;
    rect.y2 = height;
    if (m_device != nullptr && source != nullptr && destination != nullptr)
        m_device->CopyRects(source, &rect, destination);
    void* bits = nullptr;
    std::int32_t pitch = 0;
    copy->lockRect(&bits, &pitch, 0);
    e03pending::saveBitmapBmp(path, width, height, bits, pitch);
    copy->unlockRect(0);
    // D3DResource_Release of both surfaces: xgfx counts no references.
    copy->release();
    return true;
}

} // namespace ma::engine

namespace ma::engine {

// MA 0x00035370 mgD3DRenderer::CreateFullscreenQuad
mgMesh* mgD3DRenderer::createFullscreenQuad() {
    const std::uint16_t indices[6] = {0, 1, 2, 3, 2, 1};
    mgD3DRenderer* renderer = instance();
    VertexGroup* vertices = nullptr;
    renderer->createVertexGroup(0x1001, 4, nullptr, &vertices); // slot 11
    // x, y, z, u, v per vertex: (-1, 1), (1, 1), (-1, -1), (1, -1) with the
    // UVs (0, 0), (1, 0), (0, 1), (1, 1).
    float* v = vertices != nullptr ? static_cast<float*>(vertices->lock(2)) : nullptr; // slot 2
    if (v != nullptr) { // OpenMA: no memory while the vertex buffer pool (unit E05) is pending
        std::fill(v, v + 20, 0.0f);
        v[2] = 0.0f;
        v[1] = 1.0f;
        v[0] = -1.0f;
        v[5] = 1.0f;
        v[6] = 1.0f;
        v[7] = 0.0f;
        v[10] = -1.0f;
        v[11] = -1.0f;
        v[12] = 0.0f;
        v[15] = 1.0f;
        v[16] = -1.0f;
        v[17] = 0.0f;
        v[3] = 0.0f;
        v[4] = 0.0f;
        v[8] = 1.0f;
        v[9] = 0.0f;
        v[13] = 0.0f;
        v[14] = 1.0f;
        v[18] = 1.0f;
        v[19] = 1.0f;
    }
    if (vertices != nullptr)
        vertices->unlock(); // slot 3
    mgMaterialBase* material = nullptr;
    renderer->createMaterial(1, &material); // slot 13
    if (material != nullptr) {              // OpenMA: null while unit E05 is pending
        MaterialRenderState state = *material->renderState();
        state.mask |= 0x1 | 0x2 | 0x100;
        state.bits = ((((state.bits | 0x3) & ~0x10u) | 0xc) & ~0x400u);
        material->setRenderState(state);
    }
    IndexList* list = nullptr;
    renderer->createIndexList(6, indices, &list); // slot 12
    mgMesh* mesh = nullptr;
    if (!renderer->createMesh(MeshManager::kIndexedTriangleList, vertices, list, material, &mesh)) // slot 8
        mesh = nullptr;
    if (vertices != nullptr) // OpenMA: the original releases them unchecked
        vertices->release(); // slot 9
    if (list != nullptr)
        list->release(); // slot 7
    if (material != nullptr)
        material->release();
    return mesh;
}

} // namespace ma::engine
