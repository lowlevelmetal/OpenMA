#pragma once

// xgfx::Device: the Direct3D 8 (Xbox) device the ported renderer calls
// where the original called D3D (render.md 2 lists the 49 D3D functions the
// game uses). Methods keep the XDK's names and argument order so that call
// sites port one to one; values are the Xbox's (XboxD3D.h). It draws with
// a render::Device:
//
//   * device state: render states (with the Xbox numbering), texture stage
//     states, textures, transforms, material, lights (any index; 8 enabled
//     at once, the NV2A's limit), viewport, render targets;
//   * vertex shaders: FVF codes (the fixed function, FixedFunction.h) or
//     programs created from Xbox microcode and a declaration
//     (VertexProgram.h), with their 192 constants;
//   * pixel shaders: register combiner programs (Combiners.h), or the
//     texture stage states when none is set;
//   * the runtime shaders each state needs are generated, compiled through
//     render::Device::createShader and cached by state key.
//
// Frames: the application begins the RHI frame (render::Device::beginFrame)
// and ends it (overlay, endFrame); between, the game's calls open the scene
// pass (or a render target pass) when they first need one, and Present()
// closes it. Coordinates are the back buffer's (640x480 for the game): the
// viewport, pre-transformed vertices, point sizes and Clear rectangles are
// scaled to the RHI's scene target, whatever its resolution.
//
// Errors never throw: methods that can fail return false, a null handle or
// a null pointer, and lastError() says why.
//
// Ownership: resources (textures, buffers, image surfaces) belong to the
// caller (the unique_ptrs the Create* methods return) and must not outlive
// the device. The device keeps plain pointers to what is bound (textures,
// the stream, the index buffer, the render target and depth surface) and
// counts no references: unbind a resource before destroying it.

#include "core/Math.h"
#include "render/Device.h"
#include "xgfx/Combiners.h"
#include "xgfx/FixedFunction.h"
#include "xgfx/Resources.h"
#include "xgfx/VertexDeclaration.h"
#include "xgfx/VertexProgram.h"
#include "xgfx/XboxD3D.h"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace ma::xgfx {

class Device {
public:
    Device(render::Device& rhi, const D3DPRESENT_PARAMETERS& parameters);
    ~Device();
    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;

    render::Device& rhi() { return m_rhi; }
    const std::string& lastError() const { return m_lastError; }

    // --- Presentation (D3DDevice_Reset, Swap, fences, gamma) ---
    bool Reset(const D3DPRESENT_PARAMETERS& parameters);
    const D3DPRESENT_PARAMETERS& presentParameters() const { return m_present; }
    void BeginScene() {}
    void EndScene() {}
    // D3DDevice_Swap: closes the open pass (the application ends the RHI
    // frame) and applies the gamma ramp.
    void Present();
    std::uint64_t frame() const { return m_frame; }
    // Fences complete with the frame (the RHI keeps the CPU at most a frame
    // or two ahead itself; inferred replacement of D3D's GPU fences).
    std::uint32_t InsertFence() { return ++m_fence; }
    bool IsFencePending(std::uint32_t) const { return false; }
    void BlockOnFence(std::uint32_t) {}
    // The ramp is applied to the scene target at Present (identity costs
    // nothing).
    void SetGammaRamp(std::uint32_t flags, const D3DGAMMARAMP& ramp);
    void GetGammaRamp(D3DGAMMARAMP& ramp) const { ramp = m_gamma; }

    // --- Targets ---
    void Clear(std::uint32_t count, const D3DRECT* rects, std::uint32_t flags, D3DCOLOR color, float z,
               std::uint32_t stencil);
    void SetViewport(const D3DVIEWPORT8& viewport);
    void GetViewport(D3DVIEWPORT8& viewport) const { viewport = m_viewport; }
    // D3DDevice_SetScreenSpaceOffset (MA 0x00265560): every vertex's screen
    // position is moved by (kScreenSpaceOffsetBias + x, kScreenSpaceOffsetBias
    // + y) back-buffer pixels (render::FixedState::screenOffset), and the
    // programs' c[-37] holds the move; every draw then cuts the moved
    // position to the NV2A's 1/16 pixel (kSubpixelGrid), so Direct3D's
    // integer pixel centres land on the NV2A's at i + 0.5. The default state
    // (resetState, as MA 0x0026a840) sets (0, 0); the game never calls it.
    void SetScreenSpaceOffset(float x, float y);
    // OpenMA: the move SetScreenSpaceOffset stored (the bias included).
    Vec2 screenSpaceOffset() const { return m_screenSpaceOffset; }
    Surface* GetBackBuffer() { return &m_backBuffer; }
    Surface* GetRenderTarget() { return m_target; }
    Surface* GetDepthStencilSurface() { return m_depthSurface; }
    // A texture level (RENDERTARGET usage) or the back buffer, with the
    // auto depth buffer, a depth image surface or none.
    bool SetRenderTarget(Surface* target, Surface* depth);
    // D3DDevice_CopyRects from the back buffer (or the current target) into
    // a texture level made with RENDERTARGET usage; one rectangle or all.
    bool CopyRects(Surface* source, const D3DRECT* sourceRect, Surface* destination);

    // --- State ---
    void SetRenderState(std::uint32_t state, std::uint32_t value);
    std::uint32_t GetRenderState(std::uint32_t state) const { return state < D3DRS_MAX ? m_rs[state] : 0; }
    void SetTextureStageState(std::uint32_t stage, std::uint32_t type, std::uint32_t value);
    std::uint32_t GetTextureStageState(std::uint32_t stage, std::uint32_t type) const;
    void SetTexture(std::uint32_t stage, Texture* texture);
    Texture* GetTexture(std::uint32_t stage) const {
        return stage < kStageCount ? m_textures[stage] : nullptr;
    }
    void SetTransform(std::uint32_t state, const Mat44& matrix);
    void GetTransform(std::uint32_t state, Mat44& matrix) const;
    void SetMaterial(const D3DMATERIAL8& material) { m_material = material; }
    void GetMaterial(D3DMATERIAL8& material) const { material = m_material; }
    bool SetLight(std::uint32_t index, const D3DLIGHT8& light);
    bool GetLight(std::uint32_t index, D3DLIGHT8& light) const;
    // Fails (false) when enabling a ninth light.
    bool LightEnable(std::uint32_t index, bool enable);
    bool GetLightEnable(std::uint32_t index) const;

    // --- Vertex shaders ---
    // `declaration`: D3DVSD tokens up to D3DVSD_END; `function`: the
    // microcode (header and instructions). Handles have bit 0 set, as on the
    // Xbox (FVF codes have it clear).
    bool CreateVertexShader(const std::uint32_t* declaration, const std::uint32_t* function,
                            std::uint32_t* handle, std::uint32_t usage = 0);
    void DeleteVertexShader(std::uint32_t handle);
    void SetVertexShader(std::uint32_t handle);
    std::uint32_t GetVertexShader() const { return m_vertexShader; }
    // `reg` is D3D's -96..95; `count` vec4 registers.
    void SetVertexShaderConstant(int reg, const void* data, std::uint32_t count);
    void GetVertexShaderConstant(int reg, void* data, std::uint32_t count) const;
    // The translated GLSL of a program (diagnostics, tests).
    const nv2a::VertexProgram* vertexProgram(std::uint32_t handle) const;

    // --- Pixel shaders ---
    bool CreatePixelShader(const D3DPIXELSHADERDEF* definition, std::uint32_t* handle);
    void DeletePixelShader(std::uint32_t handle);
    // Copies the program into render states 0..56 and PSTEXTUREMODES; 0
    // goes back to the texture stage states.
    void SetPixelShader(std::uint32_t handle);
    std::uint32_t GetPixelShader() const { return m_pixelShader; }
    // Sets the combiner constants the program maps D3D constant `reg` to
    // (PSC0Mapping, PSC1Mapping, PSFinalCombinerConstants), as D3DCOLORs.
    void SetPixelShaderConstant(std::uint32_t reg, const void* data, std::uint32_t count);

    // --- Geometry ---
    void SetStreamSource(std::uint32_t stream, VertexBuffer* buffer, std::uint32_t stride);
    // D3DDevice_GetStreamSource: the buffer stream 0 draws from (null for
    // other streams) and its stride.
    VertexBuffer* GetStreamSource(std::uint32_t stream, std::uint32_t* stride) const;
    void SetIndices(IndexBuffer* buffer, std::uint32_t baseVertexIndex);
    void DrawVertices(std::uint32_t primitive, std::uint32_t startVertex, std::uint32_t vertexCount);
    void DrawIndexedVertices(std::uint32_t primitive, std::uint32_t indexCount, const std::uint16_t* indices);
    void DrawVerticesUP(std::uint32_t primitive, std::uint32_t vertexCount, const void* data,
                        std::uint32_t stride);
    void DrawIndexedVerticesUP(std::uint32_t primitive, std::uint32_t indexCount,
                               const std::uint16_t* indices, const void* data, std::uint32_t stride);

    // --- Resources ---
    std::unique_ptr<Texture> CreateTexture(std::uint32_t width, std::uint32_t height, std::uint32_t levels,
                                           std::uint32_t usage, std::uint32_t format);
    std::unique_ptr<Texture> CreateCubeTexture(std::uint32_t edge, std::uint32_t levels, std::uint32_t usage,
                                               std::uint32_t format);
    std::unique_ptr<VertexBuffer> CreateVertexBuffer(std::uint32_t length);
    std::unique_ptr<IndexBuffer> CreateIndexBuffer(std::uint32_t length);
    // A depth-stencil image surface (D24S8 / LIN_D24S8), as the render
    // target stack makes for targets larger than the back buffer (MA 0x00036990).
    std::unique_ptr<Surface> CreateImageSurface(std::uint32_t width, std::uint32_t height,
                                                std::uint32_t format);

    // OpenMA: the number of distinct shaders generated so far.
    std::size_t shaderCount() const { return m_shaders.size(); }

private:
    struct LightSlot {
        D3DLIGHT8 light;
        bool enabled = false;
    };
    struct VertexShaderObject {
        std::uint32_t id = 0;
        nv2a::VertexProgram program;
        InputBinding binding;
        VertexPart part;
    };
    struct PixelShaderObject {
        D3DPIXELSHADERDEF def;
    };
    enum class Pass { None, Scene, Target };

    bool fail(std::string message);
    void resetState();
    render::Extent2D targetSize() const;
    void openPass();
    void closePass();
    void applyViewport();
    render::Viewport rhiViewport(const D3DVIEWPORT8& v) const;
    void draw(std::uint32_t primitive, std::uint32_t count, std::uint32_t firstVertex,
              std::span<const std::uint16_t> indices, const std::byte* upData, std::uint32_t upStride);
    render::ShaderHandle shaderFor(std::array<render::TextureKind, 4>& textures, std::uint8_t& stagesUsed);
    void packConstants(bool program);
    // OPENMA_DEBUG_XGFX_TRACE: whether this frame's draws are traced, one
    // draw's description, and the frame's file written at Present.
    bool tracing() const;
    void traceDraw(std::uint32_t primitive, std::uint32_t count, std::uint32_t firstVertex, bool indexed,
                   const std::byte* upData, const render::VertexLayout& layout, std::uint64_t bytesRead,
                   const std::array<render::TextureKind, 4>& kinds, std::uint8_t stagesUsed);
    void flushTrace();
    render::TextureHandle depthFor(Surface* depth, render::Extent2D size);
    void applyGamma();

    render::Device& m_rhi;
    D3DPRESENT_PARAMETERS m_present;
    std::string m_lastError;
    std::uint64_t m_frame = 0;
    std::uint32_t m_fence = 0;
    D3DGAMMARAMP m_gamma;
    bool m_gammaIdentity = true;

    std::array<std::uint32_t, D3DRS_MAX> m_rs{};
    std::array<std::array<std::uint32_t, D3DTSS_MAX>, kStageCount> m_tss{};
    std::array<Texture*, kStageCount> m_textures{};
    std::array<Mat44, D3DTS_MAX> m_transforms{};
    D3DMATERIAL8 m_material;
    std::map<std::uint32_t, LightSlot> m_lights;

    std::uint32_t m_vertexShader = 0; // FVF or program handle
    std::vector<std::unique_ptr<VertexShaderObject>> m_vertexShaders;
    std::uint32_t m_nextShaderId = 1;
    std::array<std::array<float, 4>, nv2a::kConstantCount> m_vsConstants{};
    std::vector<std::unique_ptr<PixelShaderObject>> m_pixelShaders;
    std::uint32_t m_pixelShader = 0;
    std::uint32_t m_psC0Mapping = 0xFFFFFFFF, m_psC1Mapping = 0xFFFFFFFF, m_psFinalConstants = 0xFF;

    VertexBuffer* m_stream = nullptr;
    std::uint32_t m_stride = 0;
    IndexBuffer* m_indices = nullptr;
    std::uint32_t m_baseVertex = 0;

    D3DVIEWPORT8 m_viewport;
    Vec2 m_screenSpaceOffset{}; // device + 0xaa8 / + 0xaac
    Surface m_backBuffer;
    Surface m_autoDepth;
    Surface* m_target = &m_backBuffer;
    Surface* m_depthSurface = &m_autoDepth;
    Pass m_pass = Pass::None;
    std::map<std::pair<std::uint32_t, std::uint32_t>, render::TextureHandle> m_targetDepth;

    std::unordered_map<std::string, render::ShaderHandle> m_shaders;
    std::vector<float> m_constants; // the USER_BLOCK of the current draw
    std::vector<std::byte> m_padded; // a draw's vertices with their tail past the stream (streamFit)

    render::TextureHandle m_gammaCopy, m_gammaLut;
    render::Extent2D m_gammaCopySize;
    render::ShaderHandle m_gammaShader;

    std::string m_trace;           // the traced frame's lines, written at Present
    std::uint32_t m_traceDraw = 0; // draws traced in the frame
};

} // namespace ma::xgfx
