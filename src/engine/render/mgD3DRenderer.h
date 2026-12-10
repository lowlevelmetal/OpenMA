#pragma once

// The renderer (render map 1-4; vtables map 7.2): the abstract renderer
// (vtable 0x2e9cd8, 68 slots: 67 pure and the destructor) and mgD3DRenderer
// (vtable 0x2e9e80, 74 slots, 0xb0 bytes), a process singleton
// (Renderer::Instance, 0x367618).
//
// mgD3DRenderer owns the device wrapper and the managers (textures,
// materials, meshes, lights, vertex shaders, render targets) and keeps the
// draw path: DrawMesh binds the mesh, and for each of its material's passes
// sets the pass up and draws, skipping the setup when the material and its
// state are the ones of the previous single-pass draw. It keeps the fog, the
// cull mode, the cameras and the draw statistics.
//
// The texture and mesh managers and their objects are unit E04's
// (TextureManager.h, MeshManager.h, mgMesh.h); the material manager and the
// materials, the texture manager's E05 functions and the lights (unit E05)
// are reached through engine/render/E03Pending.h until that unit lands;
// while pending they are null and the renderer works without them (OpenMA:
// the original never does).
//
// Frame rate (PLAN 4.11): the renderer draws in drawn frames only; nothing
// here feeds a game frame. Present closes the RHI pass; pacing (the
// original's TWO_OR_IMMEDIATE interval) is the application's GameClock's.

#include "core/Matrix.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/render/MipLevelDebug.h"
#include "engine/render/RenderStats.h"
#include "engine/render/mgD3DDevice.h"

#include <cstdint>
#include <list>
#include <memory>
#include <string>

namespace ma::vfs {
class FileManager;
}

namespace ma::xgfx {
class Device;
class Texture;
} // namespace ma::xgfx

namespace ma::engine {

class D3DLight;
class D3DLightMgr;
class IndexList;
class MaterialManager;
class MeshManager;
class RenderTargetStack;
class TextureManager;
class VertexGroup;
class VertexShaderCache;
class VertexShaderRef;
class mgD3DCamera;
class mgMaterialBase;
class mgMesh;
class mgTexture;
class mgVertexShader;

namespace mem {
struct Heap;
}

// One coloured quad of DrawScreenOverlays (0x1c bytes): a position in [0, 1]
// screen units (y downwards), a D3DCOLOR, the quad's scale and whether it is
// drawn.
struct ScreenOverlay {
    float x = 0.0f;             // +0x00
    std::uint32_t unknown4 = 0; // +0x04 (not read)
    float y = 0.0f;             // +0x08
    std::uint32_t color = 0;    // +0x0c
    float scaleX = 0.0f;        // +0x10
    float scaleY = 0.0f;        // +0x14
    bool enabled = false;       // +0x18
};

// The "GraphRend\Renderer" heap (0x367620).
mem::Heap* rendererHeap();

// The abstract renderer, vtable 0x2e9cd8 (constructor MA 0x00033790,
// destructor MA 0x000337a0).
class mgRenderer {
public:
    mgRenderer() = default;
    mgRenderer(const mgRenderer&) = delete;
    mgRenderer& operator=(const mgRenderer&) = delete;

    virtual bool init(const RenderWindow& window, const DisplaySettings& settings) = 0; // slot 0
    virtual bool shutdown() = 0;                                                        // slot 1
    virtual bool resetDevice(const DisplaySettings& settings) = 0;                      // slot 2
    virtual bool getDisplaySettings(DisplaySettings* out) = 0;                          // slot 3
    virtual void setStatsEnabled(bool on) = 0;                                          // slot 4
    virtual std::string statsText() const = 0;                                          // slot 5
    virtual void getWindow(RenderWindow* out) const = 0;                                // slot 6
    virtual bool setWindow(const RenderWindow& window) = 0;                             // slot 7
    virtual bool createMesh(std::int32_t type, VertexGroup* vertices, IndexList* indices,
                            mgMaterialBase* material, mgMesh** out) = 0; // slot 8
    virtual bool findMesh(const char* name, mgMesh** out) = 0;           // slot 9
    virtual bool cloneMesh(mgMesh* mesh, mgMesh** out) = 0;              // slot 10
    virtual bool createVertexGroup(std::uint32_t fvf, std::int32_t count, const void* data,
                                   VertexGroup** out) = 0; // slot 11
    virtual bool createIndexList(std::int32_t count, const std::uint16_t* indices,
                                 IndexList** out) = 0;                        // slot 12
    virtual bool createMaterial(std::int32_t type, mgMaterialBase** out) = 0; // slot 13
    virtual bool findMaterial(const char* name, mgMaterialBase** out) = 0;    // slot 14
    virtual bool createTexture(std::int32_t width, std::int32_t height, std::int32_t levels,
                               std::int32_t format,
                               mgTexture** out) = 0;                 // slot 15
    virtual bool findTexture(const char* name, mgTexture** out) = 0; // slot 16
    virtual bool loadEnvironmentMap(const char* path) = 0;           // slot 17
    virtual bool releaseEnvironmentMap() = 0;                        // slot 18
    virtual bool beginScene() = 0;                                   // slot 19
    virtual bool endScene() = 0;                                     // slot 20
    virtual bool clear(std::uint32_t flags, std::uint32_t color, float z,
                       std::uint32_t stencil) = 0;                                           // slot 21
    virtual bool present() = 0;                                                              // slot 22
    virtual bool persistDisplay() = 0;                                                       // slot 23
    virtual bool setRenderMode(std::int32_t mode, bool on) = 0;                              // slot 24
    virtual bool enableTest(std::int32_t kind, bool on) = 0;                                 // slot 25
    virtual bool setCompareFunc(std::int32_t kind, std::int32_t func) = 0;                   // slot 26
    virtual bool setStencilOps(std::int32_t pass, std::int32_t fail, std::uint32_t ref) = 0; // slot 27
    virtual bool setAlphaTest(bool on, float ref) = 0;                                       // slot 28
    virtual bool setWorldMatrix(const Mat44& world) = 0;                                     // slot 29
    virtual bool getWorldMatrix(Mat44* out) = 0;                                             // slot 30
    virtual bool drawMeshWithParams(mgMesh* mesh, const MaterialRenderState& params) = 0;    // slot 31
    virtual bool drawMesh(mgMesh* mesh) = 0;                                                 // slot 32
    virtual bool drawMeshNoMaterial(mgMesh* mesh) = 0;                                       // slot 33
    virtual bool createCamera(mgD3DCamera** out) = 0;                                        // slot 34
    virtual bool destroyCamera(mgD3DCamera* camera) = 0;                                     // slot 35
    virtual bool setActiveCamera(mgD3DCamera* camera) = 0;                                   // slot 36
    virtual mgD3DCamera* activeCamera() const = 0;                                           // slot 37
    virtual bool createAmbientLight(D3DLight** out) = 0;                                     // slot 38
    virtual bool createDirectionalLight(D3DLight** out) = 0;                                 // slot 39
    virtual bool createPointLight(D3DLight** out) = 0;                                       // slot 40
    virtual bool createSpotLight(D3DLight** out) = 0;                                        // slot 41
    virtual bool addLight(D3DLight* light) = 0;                                              // slot 42
    virtual bool destroyLight(D3DLight* light) = 0;                                          // slot 43
    virtual bool setOverlayTexture(const char* name) = 0;                                    // slot 44
    virtual bool releaseOverlayMaterial() = 0;                                               // slot 45
    virtual mgMaterialBase* overlayMaterial() = 0;                                           // slot 46
    virtual bool drawScreenOverlays(const ScreenOverlay* items, std::int32_t count,
                                    mgTexture* source) = 0;                       // slot 47
    virtual bool setFogEnable(bool on) = 0;                                       // slot 48
    virtual bool setFog(const std::uint8_t* color, float start, float end) = 0;   // slot 49
    virtual bool isFogEnabled() const = 0;                                        // slot 50
    virtual void getFog(std::uint8_t* color, float* start, float* end) const = 0; // slot 51
    virtual bool setCullMode(std::int32_t mode) = 0;                              // slot 52
    virtual std::int32_t cullMode() const = 0;                                    // slot 53
    virtual bool setZBias(float bias) = 0;                                        // slot 54
    virtual void setMipLevelDebug(bool on) = 0;                                   // slot 55
    virtual VertexShaderRef* createVertexShaderRef(std::uint32_t fvf,
                                                   const std::uint32_t* program) = 0; // slot 56
    virtual VertexShaderRef* fixedFunctionShader(std::int32_t kind) = 0;              // slot 57
    virtual mgVertexShader* createVertexShaderFromDecl(const std::uint32_t* declaration,
                                                       const std::uint32_t* program) = 0; // slot 58
    virtual mgVertexShader* createVertexShaderFromFvf(std::uint32_t fvf,
                                                      const std::uint32_t* program) = 0; // slot 59
    virtual bool setVertexShaderConstant(std::int32_t reg, const void* data,
                                         std::int32_t count) = 0; // slot 60
    virtual mgTexture* createRenderTargetTexture(std::int32_t width, std::int32_t height,
                                                 bool linear) = 0;                            // slot 61
    virtual bool pushRenderTarget(mgTexture* texture, bool useDepth, bool scaleViewport) = 0; // slot 62
    virtual bool popRenderTarget() = 0;                                                       // slot 63
    virtual bool resetRenderTargets() = 0;                                                    // slot 64
    virtual bool saveTextureToBmp(mgTexture* texture, const char* path) = 0;                  // slot 65
    virtual bool dumpTextureStats(void (*printer)(const char* format, ...)) = 0;              // slot 66
    // slot 67: MA 0x000337a0 (the deleting destructor; the base only restores
    // its vtable)
    virtual ~mgRenderer() = default;
};

class mgD3DRenderer : public mgRenderer {
public:
    // Cull modes (SetCullMode): 0 none, 1 CW, 2 CCW.
    static constexpr std::int32_t kDefaultCullMode = 2;
    static constexpr float kDefaultFogStart = 20.0f;
    static constexpr float kDefaultFogEnd = 150.0f;

    // MA 0x000350d0 mgD3DRenderer::mgD3DRenderer: becomes the singleton; not
    // initialised, fog off from 20 to 150 in grey (0x80, 0x80, 0x80),
    // counter-clockwise culling, no cameras, the "GraphRend\Renderer" heap.
    mgD3DRenderer();
    // slot 67 MA 0x00035270 (deleting), MA 0x000351e0
    // mgD3DRenderer::~mgD3DRenderer: Shutdown when initialised; the
    // singleton pointer cleared.
    ~mgD3DRenderer() override;

    // MA 0x000335b0 Renderer::Instance: the singleton, made on first use.
    static mgD3DRenderer* instance();
    // MA 0x00033620 Renderer::Get: the singleton (made on first use) unless
    // the renderer was shut down (0x367610, which nothing in the executable
    // sets); marks it used (0x367614).
    static mgD3DRenderer* get();
    // MA 0x00033670 Renderer::GetChecked: get() into `out`; false for null.
    static bool getChecked(mgD3DRenderer** out);
    // MA 0x00033640 mgRenderer::Destroy: deletes the singleton when it was
    // used; true then.
    static bool destroy();
    // MA 0x00034120: the singleton pointer cleared (a terminator the data
    // at 0x53c580 points at; never runs in retail).
    static void forgetInstance();
    // OpenMA: the singleton without making it.
    static mgD3DRenderer* current();

    // slot 0 MA 0x000354f0 mgD3DRenderer::Init(window, settings).
    bool init(const RenderWindow& window, const DisplaySettings& settings) override;
    // slot 1 MA 0x00034f20 mgD3DRenderer::Shutdown.
    bool shutdown() override;
    // slot 2 MA 0x00034af0 mgD3DRenderer::ResetDevice.
    bool resetDevice(const DisplaySettings& settings) override;
    // slot 3 MA 0x000337d0 mgD3DRenderer::GetDisplaySettings: the device
    // wrapper's six words.
    bool getDisplaySettings(DisplaySettings* out) override;
    // slot 4 MA 0x000337c0 (RenderStats MA 0x00037920).
    void setStatsEnabled(bool on) override { m_stats.setEnabled(on); }
    // slot 5 MA 0x000357c0: a copy of the statistics text (MA 0x00022860
    // is the /OPT:ICF `return this`).
    std::string statsText() const override { return m_stats.text(); }
    // slot 6 MA 0x000340c0: the window word (the original's first word is
    // uninitialised stack; OpenMA 0).
    void getWindow(RenderWindow* out) const override;
    // slot 7 MA 0x000340e0
    bool setWindow(const RenderWindow& window) override;
    // slots 8-12: the mesh manager's (MA 0x00033980, 0x00033970, 0x00033990,
    // 0x00033950, 0x00033960): a mesh of a type (MeshManager::MeshType) made
    // of its parts, a .mesh file's, a copy, vertex data (the data copied in
    // when given), index data.
    bool createMesh(std::int32_t type, VertexGroup* vertices, IndexList* indices, mgMaterialBase* material,
                    mgMesh** out) override;
    bool findMesh(const char* name, mgMesh** out) override;
    bool cloneMesh(mgMesh* mesh, mgMesh** out) override;
    bool createVertexGroup(std::uint32_t fvf, std::int32_t count, const void* data,
                           VertexGroup** out) override;
    bool createIndexList(std::int32_t count, const std::uint16_t* indices, IndexList** out) override;
    // slots 13-14: the material manager's (MA 0x00033ad0, 0x00033ac0).
    bool createMaterial(std::int32_t type, mgMaterialBase** out) override;
    bool findMaterial(const char* name, mgMaterialBase** out) override;
    // slots 15-16: the texture manager's (MA 0x00033af0 with usage 0,
    // 0x00033ae0).
    bool createTexture(std::int32_t width, std::int32_t height, std::int32_t levels, std::int32_t format,
                       mgTexture** out) override;
    bool findTexture(const char* name, mgTexture** out) override;
    // slot 17 MA 0x000344c0 mgD3DRenderer::LoadEnvironmentMap: the cube map
    // (LoadCubeTextureFromFile) replaces the current one; the memory moves
    // from the "OS" heaps to the renderer's.
    bool loadEnvironmentMap(const char* path) override;
    // slot 18 MA 0x00034570
    bool releaseEnvironmentMap() override;
    // slot 19 MA 0x000343c0: in the scene (the device's BeginScene is the
    // /OPT:ICF `return true`).
    bool beginScene() override;
    // slot 20 MA 0x00034d90: the state cache reset, the cached material's
    // pass ended and dropped, out of the scene.
    bool endScene() override;
    // slots 21-28: the device wrapper's (MA 0x00033890, 0x000338a0,
    // 0x000338f0, 0x00033900, 0x00033910, 0x00033920, 0x00033930,
    // 0x00033940). Present (slot 22) also samples the frame rate every five
    // seconds of the boot stopwatch and ends the statistics' frame.
    bool clear(std::uint32_t flags, std::uint32_t color, float z, std::uint32_t stencil) override;
    bool present() override;
    bool persistDisplay() override;
    bool setRenderMode(std::int32_t mode, bool on) override;
    bool enableTest(std::int32_t kind, bool on) override;
    bool setCompareFunc(std::int32_t kind, std::int32_t func) override;
    bool setStencilOps(std::int32_t pass, std::int32_t fail, std::uint32_t ref) override;
    bool setAlphaTest(bool on, float ref) override;
    // slots 29-30 MA 0x00034280, 0x000342a0: D3DTS_WORLD.
    bool setWorldMatrix(const Mat44& world) override;
    bool getWorldMatrix(Mat44* out) override;
    // slot 31 MA 0x00034e20 mgD3DRenderer::DrawMeshWithParams: without
    // overrides (mask 0) DrawMesh; otherwise the material's instance state
    // becomes the overrides merged over its own state.
    bool drawMeshWithParams(mgMesh* mesh, const MaterialRenderState& params) override;
    // slot 32 MA 0x00034de0 mgD3DRenderer::DrawMesh: the material's instance
    // state reset to its own, then DrawMeshPasses.
    bool drawMesh(mgMesh* mesh) override;
    // slot 33 MA 0x00034820: the mesh's own Draw, counted when it worked; the
    // cached material dropped.
    bool drawMeshNoMaterial(mgMesh* mesh) override;
    // slot 34 MA 0x00035290 mgD3DRenderer::CreateCamera: a camera over the
    // whole display, the active one when there is none.
    bool createCamera(mgD3DCamera** out) override;
    // slot 35 MA 0x00035070 mgD3DRenderer::DestroyCamera.
    bool destroyCamera(mgD3DCamera* camera) override;
    // slot 36 MA 0x00033820 mgD3DRenderer::SetActiveCamera.
    bool setActiveCamera(mgD3DCamera* camera) override;
    // slot 37 MA 0x00030ff0 (an /OPT:ICF getter of +0x70)
    mgD3DCamera* activeCamera() const override { return m_activeCamera; }
    // slots 38-43: the light manager's (MA 0x000339a0, 0x000339b0,
    // 0x000339c0, 0x000339d0, 0x000339f0, 0x000339e0).
    bool createAmbientLight(D3DLight** out) override;
    bool createDirectionalLight(D3DLight** out) override;
    bool createPointLight(D3DLight** out) override;
    bool createSpotLight(D3DLight** out) override;
    bool addLight(D3DLight* light) override;
    bool destroyLight(D3DLight* light) override;
    // slot 44 MA 0x00033a00: the overlay material (internal, type 7) with the
    // named texture; false (and none) when the texture is not found.
    bool setOverlayTexture(const char* name) override;
    // slot 45 MA 0x00033a80
    bool releaseOverlayMaterial() override;
    // slot 46 MA 0x00033aa0: the overlay material with a new reference.
    mgMaterialBase* overlayMaterial() override;
    // slot 47 MA 0x00034860 mgD3DRenderer::DrawScreenOverlays.
    bool drawScreenOverlays(const ScreenOverlay* items, std::int32_t count, mgTexture* source) override;
    // slots 48-51 MA 0x00034d30, 0x00034d50, 0x00033850, 0x000342c0.
    bool setFogEnable(bool on) override;
    bool setFog(const std::uint8_t* color, float start, float end) override;
    bool isFogEnabled() const override { return m_fogEnabled; }
    void getFog(std::uint8_t* color, float* start, float* end) const override;
    // slot 52 MA 0x00034350 mgD3DRenderer::SetCullMode: D3DRS_CULLMODE 0,
    // CW or CCW; returns the cache's 0 as false, as the original.
    bool setCullMode(std::int32_t mode) override;
    // slot 53 MA 0x00033860
    std::int32_t cullMode() const override { return m_cullMode; }
    // slot 54 MA 0x00034390 mgD3DRenderer::SetZBias: D3DRS_ZBIAS =
    // ftol(bias * 0.16f); false, as slot 52.
    bool setZBias(float bias) override;
    // slot 55 MA 0x00033870: the mip-level view on or off.
    void setMipLevelDebug(bool on) override;
    // slot 56 MA 0x00033e20 mgD3DRenderer::CreateVertexShader: a new
    // reference (from the shader heap) to the FVF shader of slot 59.
    VertexShaderRef* createVertexShaderRef(std::uint32_t fvf, const std::uint32_t* program) override;
    // slot 57 MA 0x00033c70 mgD3DRenderer::GetFixedFunctionShader(kind):
    // kind 0 only.
    VertexShaderRef* fixedFunctionShader(std::int32_t kind) override;
    // slots 58-59 MA 0x00033fd0, 0x00033fe0: the shader cache's.
    mgVertexShader* createVertexShaderFromDecl(const std::uint32_t* declaration,
                                               const std::uint32_t* program) override;
    mgVertexShader* createVertexShaderFromFvf(std::uint32_t fvf, const std::uint32_t* program) override;
    // slot 60 MA 0x00033ff0 mgD3DRenderer::SetVertexShaderConstant(reg,
    // data, count) (one and four registers through the fast setters).
    bool setVertexShaderConstant(std::int32_t reg, const void* data, std::int32_t count) override;
    // slot 61 MA 0x00034030: the texture manager's render target (MA
    // 0x0003b3b0: one level, the back buffer's depth, linear or swizzled), or
    // null.
    mgTexture* createRenderTargetTexture(std::int32_t width, std::int32_t height, bool linear) override;
    // slots 62-64 MA 0x00034070, 0x00034090, 0x00034080: the render-target
    // stack's Push, Pop and Reset.
    bool pushRenderTarget(mgTexture* texture, bool useDepth, bool scaleViewport) override;
    bool popRenderTarget() override;
    bool resetRenderTargets() override;
    // slot 65 MA 0x00034590 mgD3DRenderer::SaveTextureToBMP (debug): a
    // 32-bit texture as it is, any other through an X8R8G8B8 copy.
    bool saveTextureToBmp(mgTexture* texture, const char* path) override;
    // slot 66 MA 0x000340a0 mgD3DRenderer::DumpTextureStats.
    bool dumpTextureStats(void (*printer)(const char* format, ...)) override;

    // slots 68-70 MA 0x000340f0, 0x00034100, 0x00034110: the active camera's
    // view, projection and view-projection matrices (null without one;
    // OpenMA: the original calls through it unchecked).
    virtual const Mat44* viewMatrix() const;
    virtual const Mat44* projectionMatrix() const;
    virtual const Mat44* activeViewProjectionMatrix() const;
    // slot 71 MA 0x00033ef0: slot 56 with a declaration (slot 58).
    virtual VertexShaderRef* createVertexShaderRefFromDecl(const std::uint32_t* declaration,
                                                           const std::uint32_t* program);
    // slot 72 MA 0x00033d20 mgD3DRenderer::LoadVertexShader(name):
    // "SIMPLE" (case-insensitive) is the fixed-function shader; any other
    // name a shader file (slot 73).
    virtual VertexShaderRef* loadVertexShader(const char* name);
    // slot 73 MA 0x00033fc0: the shader cache's ParseShaderFile.
    virtual mgVertexShader* parseShaderFile(const char* path);

    // MA 0x00034200 mgD3DRenderer::SetDefaultRenderStates: LIGHTING 1,
    // NORMALIZENORMALS 1, ALPHATESTENABLE 1, ALPHAFUNC GREATER, ALPHAREF
    // 0xe0, SPECULARMATERIALSOURCE material, ZFUNC LESSEQUAL, ZENABLE 1,
    // DITHERENABLE 1. Returns true.
    bool setDefaultRenderStates();
    // MA 0x000342f0 mgD3DRenderer::ApplyFog: with fog on FOGCOLOR, linear
    // table fog, FOGSTART and FOGEND; FOGENABLE either way.
    bool applyFog();
    // MA 0x00034b70 mgD3DRenderer::DrawMeshPasses.
    bool drawMeshPasses(mgMesh* mesh);
    // MA 0x000337f0: the mesh's Draw, counted when it worked.
    bool drawMeshSimple(mgMesh* mesh);
    // MA 0x000347b0: the material (and a copy of its instance state) cached
    // for the next draw, unless it is cached with that state already.
    void cacheMaterial(mgMaterialBase* material);
    // MA 0x00034ac0 mgD3DRenderer::FlushCachedMaterial(material): the cached
    // material's pass ended and the material dropped (the argument is not
    // used: materials call it when their state changes).
    void flushCachedMaterial(mgMaterialBase* unused);
    // MA 0x00034ec0: every camera deleted, the list emptied, none active.
    bool destroyAllCameras();
    // MA 0x00035370 mgD3DRenderer::CreateFullscreenQuad: four vertices
    // (FVF 0x1001) at the NDC corners with UVs, the indices 0 1 2 3 2 1, a
    // BASE material with the mask | 0x103 and bits ((bits | 0xf) & ~0x410).
    mgMesh* createFullscreenQuad();

    // OpenMA: what the original reads from the members directly.
    xgfx::Device* device() const { return m_device; }
    mgD3DDevice* deviceWrapper() const { return m_deviceWrapper.get(); }
    MeshManager* meshManager() const { return m_meshes; }
    D3DLightMgr* lightManager() const { return m_lights.get(); }
    MaterialManager* materialManager() const { return m_materials; }
    TextureManager* textureManager() const { return m_textures; }
    VertexShaderCache* shaderCache() const { return m_shaderCache.get(); }
    RenderTargetStack* renderTargets() const { return m_renderTargets.get(); }
    xgfx::Texture* environmentMap() const { return m_environmentMap.get(); }
    const RenderStats& stats() const { return m_stats; }
    mgMaterialBase* defaultMaterial() const { return m_defaultMaterial; }
    mgMaterialBase* cachedMaterial() const { return m_cachedMaterial; }
    const MaterialRenderState& cachedState() const { return m_cachedState; }
    float fogStart() const { return m_fogStart; }
    float fogEnd() const { return m_fogEnd; }
    const std::uint8_t* fogColor() const { return m_fogColor; }
    bool initialised() const { return m_initialised; }
    bool flag88() const { return m_flag88; }
    bool inScene() const { return m_inScene; }
    mgMesh* fullscreenQuad() const { return m_fullscreenQuad; }
    const std::list<mgD3DCamera*>& cameras() const { return m_cameras; }
    const MipLevelDebug& mipLevelDebug() const { return m_mipLevelDebug; }
    // OpenMA: the file manager the shader files and environment maps are
    // read through (the original's file layer is a singleton).
    // The texture, mesh and material managers read through it too.
    void setFileManager(vfs::FileManager* files);
    vfs::FileManager* fileManager() const { return m_files; }

private:
    bool m_initialised = false;                         // +0x04
    render::Device* m_window = nullptr;                 // +0x08 (the window: the RHI device)
    std::uint32_t m_direct3d = 0;                       // +0x0c (Direct3DCreate8's)
    xgfx::Device* m_device = nullptr;                   // +0x10 (not set by the constructor)
    std::unique_ptr<xgfx::Texture> m_environmentMap;    // +0x14
    std::unique_ptr<mgD3DDevice> m_deviceWrapper;       // +0x18
    MeshManager* m_meshes = nullptr;                    // +0x1c
    std::unique_ptr<D3DLightMgr> m_lights;              // +0x20
    MaterialManager* m_materials = nullptr;             // +0x24
    TextureManager* m_textures = nullptr;               // +0x28
    std::unique_ptr<VertexShaderCache> m_shaderCache;   // +0x2c
    std::unique_ptr<RenderTargetStack> m_renderTargets; // +0x30
    RenderStats m_stats;                                // +0x34
    mgMaterialBase* m_defaultMaterial = nullptr;        // +0x54
    bool m_fogEnabled = false;                          // +0x58
    std::uint8_t m_fogColor[4] = {0x80, 0x80, 0x80,
                                  0};            // +0x59 (the alpha byte is not set by the constructor)
    float m_fogStart = kDefaultFogStart;         // +0x60
    float m_fogEnd = kDefaultFogEnd;             // +0x64
    std::int32_t m_cullMode = kDefaultCullMode;  // +0x68
    std::list<mgD3DCamera*> m_cameras;           // +0x6c
    mgD3DCamera* m_activeCamera = nullptr;       // +0x70
    mgMaterialBase* m_cachedMaterial = nullptr;  // +0x74
    MaterialRenderState m_cachedState;           // +0x78
    bool m_flag88 = true;                        // +0x88 (not read by the renderer)
    bool m_inScene = false;                      // +0x89
    mgMaterialBase* m_overlayMaterial = nullptr; // +0x8c
    mgMesh* m_fullscreenQuad = nullptr;          // +0x90 (not set by the constructor)
    MipLevelDebug m_mipLevelDebug;               // +0x94
    vfs::FileManager* m_files = nullptr;         // OpenMA
};

// MA 0x000343d0 LoadCubeTextureFromFile(device, path, out): the file read
// whole and given to D3DXCreateCubeTextureFromFileInMemoryEx. D3DX is
// replaced: OpenMA reads the DDS (fmt::readDds) and makes the cube texture
// with the file's size, format and levels (DXT blocks copied, other formats
// converted to swizzled A8R8G8B8; a face that is not square is scaled to the
// width by nearest texels), inferred from the D3DX documentation.
bool loadCubeTextureFromFile(xgfx::Device* device, vfs::FileManager* files, const char* path,
                             std::unique_ptr<xgfx::Texture>* out);

// OpenMA: the seconds since boot of the stopwatch the renderer's Present
// reads (0x33d8d8, running from its initial data, started by static
// initialiser slot 9): its tick reading minus the boot reading, in seconds.
X87 bootStopwatchSeconds();

} // namespace ma::engine
