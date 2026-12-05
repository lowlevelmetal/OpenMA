// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
// OpenGL 3.3 core backend.
//
// Structure mirrors the Vulkan backend: the 3D scene is rendered into an
// offscreen framebuffer (multisampled when MSAA is on, sized by the render
// scale), resolved, and drawn onto the default framebuffer by a full-screen
// "composite" triangle; overlays are then drawn at native resolution.
// Render target passes draw into textures through a framebuffer object.
// Transient geometry and constants go into per-frame ring buffers that are
// orphaned at the start of each frame.
//
// Offscreen targets (the scene and render targets) are rendered upside down
// (the shaders negate clip-space y, maFixed.misc.x = -1), so that their
// first row in memory is the top of the image as on Vulkan: textures
// rendered or copied into read the same on both backends, and pixel
// rectangles map to GL window coordinates unchanged. The y flip reverses the
// winding, so the front face is swapped while it is in force, and point
// sprite coordinates take their origin at the lower left.

#include "core/Log.h"
#include "platform/Window.h"
#include "render/Device.h"
#include "render/GpuConstants.h"
#include "render/HandleTable.h"
#include "render/ImageUtil.h"
#include "render/Primitives.h"
#include "render/Projection.h"
#include "render/ShaderBlobs.h"
#include "render/ShaderSource.h"
#include "render/TextureFormats.h"
#include "render/opengl/GlApi.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <format>
#include <string_view>
#include <unordered_map>

#ifndef GL_TEXTURE_MAX_ANISOTROPY
#define GL_TEXTURE_MAX_ANISOTROPY 0x84FE
#endif
#ifndef GL_MAX_TEXTURE_MAX_ANISOTROPY
#define GL_MAX_TEXTURE_MAX_ANISOTROPY 0x84FF
#endif
#ifndef GL_COMPRESSED_RGBA_S3TC_DXT1_EXT
#define GL_COMPRESSED_RGBA_S3TC_DXT1_EXT 0x83F1
#define GL_COMPRESSED_RGBA_S3TC_DXT3_EXT 0x83F2
#define GL_COMPRESSED_RGBA_S3TC_DXT5_EXT 0x83F3
#endif
#ifndef GL_RGB565
#define GL_RGB565 0x8D62
#endif

namespace ma::render {
namespace {

constexpr std::size_t kRingChunkSize = 4u << 20;

// Uniform block binding points (prelude_gl.glsl).
constexpr GLuint kFrameBinding = 0, kDrawBinding = 1, kFixedBinding = 2, kUserBinding = 3;

// How a TextureFormat is stored: internal format, upload format and type,
// the swizzle that makes sampling return what Direct3D returns. `cpu`
// formats are converted to B8G8R8A8 on upload (P8 always; DXT without
// S3TC support).
struct GlFormat {
    GLenum internal = GL_RGBA8;
    GLenum format = GL_BGRA;
    GLenum type = GL_UNSIGNED_BYTE;
    std::array<GLint, 4> swizzle{GL_RED, GL_GREEN, GL_BLUE, GL_ALPHA};
    bool compressed = false;
    bool cpu = false;
};

struct GlTexture {
    GLuint id = 0;
    GLenum target = GL_TEXTURE_2D;
    std::uint32_t width = 0, height = 0, mips = 1, layers = 1;
    TextureFormat format = TextureFormat::RGBA8;
    TextureType type = TextureType::Tex2D;
    std::uint8_t usage = TextureUsage::Sampled;
    std::vector<std::uint32_t> palette; // P8: the palette of the last upload
    std::string name;
};

struct GlBuffer {
    GLuint id = 0;
    std::size_t size = 0;
    bool index = false;
};

struct GlShader {
    GLuint program = 0;
    std::array<TextureKind, kMaxTextureStages> textures{};
    std::uint64_t hash = 0;
    std::uint32_t refs = 0;
    GLint userBlockSize = 0; // 0 = no USER_BLOCK
};

// Growable per-frame upload area made of fixed GL buffers. A slice handed
// out stays valid for the whole frame: when a chunk fills up we move on to
// another buffer object instead of orphaning the one still referenced.
struct Ring {
    struct Chunk {
        std::uint32_t handle = 0; // id in GlDevice::m_buffers
        GLuint gl = 0;
        std::size_t size = 0;
        std::size_t offset = 0;
    };
    std::vector<Chunk> chunks;
    std::size_t current = 0;
};

GLenum toGl(CompareOp op) {
    switch (op) {
    case CompareOp::Never: return GL_NEVER;
    case CompareOp::Less: return GL_LESS;
    case CompareOp::Equal: return GL_EQUAL;
    case CompareOp::LessEqual: return GL_LEQUAL;
    case CompareOp::Greater: return GL_GREATER;
    case CompareOp::NotEqual: return GL_NOTEQUAL;
    case CompareOp::GreaterEqual: return GL_GEQUAL;
    case CompareOp::Always: return GL_ALWAYS;
    }
    return GL_LEQUAL;
}

GLenum toGl(Topology t) {
    switch (t) {
    case Topology::TriangleList: return GL_TRIANGLES;
    case Topology::TriangleStrip: return GL_TRIANGLE_STRIP;
    case Topology::TriangleFan: return GL_TRIANGLE_FAN;
    case Topology::LineList: return GL_LINES;
    case Topology::LineStrip: return GL_LINE_STRIP;
    case Topology::PointList: return GL_POINTS;
    case Topology::QuadList: break; // converted by Device::draw
    }
    return GL_TRIANGLES;
}

GLint toGl(AddressMode m) {
    switch (m) {
    case AddressMode::Wrap: return GL_REPEAT;
    case AddressMode::Clamp: return GL_CLAMP_TO_EDGE;
    case AddressMode::Mirror: return GL_MIRRORED_REPEAT;
    case AddressMode::Border: return GL_CLAMP_TO_BORDER;
    }
    return GL_REPEAT;
}

GLenum toGl(BlendFactor f) {
    switch (f) {
    case BlendFactor::Zero: return GL_ZERO;
    case BlendFactor::One: return GL_ONE;
    case BlendFactor::SrcColor: return GL_SRC_COLOR;
    case BlendFactor::InvSrcColor: return GL_ONE_MINUS_SRC_COLOR;
    case BlendFactor::SrcAlpha: return GL_SRC_ALPHA;
    case BlendFactor::InvSrcAlpha: return GL_ONE_MINUS_SRC_ALPHA;
    case BlendFactor::DestAlpha: return GL_DST_ALPHA;
    case BlendFactor::InvDestAlpha: return GL_ONE_MINUS_DST_ALPHA;
    case BlendFactor::DestColor: return GL_DST_COLOR;
    case BlendFactor::InvDestColor: return GL_ONE_MINUS_DST_COLOR;
    case BlendFactor::SrcAlphaSat: return GL_SRC_ALPHA_SATURATE;
    case BlendFactor::ConstantColor: return GL_CONSTANT_COLOR;
    case BlendFactor::InvConstantColor: return GL_ONE_MINUS_CONSTANT_COLOR;
    case BlendFactor::ConstantAlpha: return GL_CONSTANT_ALPHA;
    case BlendFactor::InvConstantAlpha: return GL_ONE_MINUS_CONSTANT_ALPHA;
    }
    return GL_ONE;
}

GLenum toGl(BlendOp op) {
    switch (op) {
    case BlendOp::Add: return GL_FUNC_ADD;
    case BlendOp::Subtract: return GL_FUNC_SUBTRACT;
    case BlendOp::RevSubtract: return GL_FUNC_REVERSE_SUBTRACT;
    case BlendOp::Min: return GL_MIN;
    case BlendOp::Max: return GL_MAX;
    }
    return GL_FUNC_ADD;
}

GLenum toGl(StencilOp op) {
    switch (op) {
    case StencilOp::Keep: return GL_KEEP;
    case StencilOp::Zero: return GL_ZERO;
    case StencilOp::Replace: return GL_REPLACE;
    case StencilOp::IncrementClamp: return GL_INCR;
    case StencilOp::DecrementClamp: return GL_DECR;
    case StencilOp::Invert: return GL_INVERT;
    case StencilOp::IncrementWrap: return GL_INCR_WRAP;
    case StencilOp::DecrementWrap: return GL_DECR_WRAP;
    }
    return GL_KEEP;
}

GLint glFilter(TexFilter f) {
    return f == TexFilter::Linear || f == TexFilter::Anisotropic ? GL_LINEAR : GL_NEAREST;
}

void APIENTRY debugCallback(GLenum, GLenum type, GLuint id, GLenum severity, GLsizei, const GLchar* message,
                            const void* user) {
    if (severity == GL_DEBUG_SEVERITY_NOTIFICATION)
        return;
    auto* errors = static_cast<int*>(const_cast<void*>(user));
    if (type == GL_DEBUG_TYPE_ERROR || severity == GL_DEBUG_SEVERITY_HIGH) {
        ++*errors;
        log::error("gl: [{}] {}", id, message);
    } else {
        log::warn("gl: [{}] {}", id, message);
    }
}

class GlDevice final : public Device {
public:
    explicit GlDevice(platform::Window& window) : m_window(window) {}
    ~GlDevice() override;

    bool init(const DeviceCreateInfo& info, std::string* error);

    const DeviceInfo& info() const override { return m_info; }

    TextureHandle createTexture(const TextureDesc& desc, std::span<const TextureData> mips) override;
    void updateTexture(TextureHandle texture, std::uint32_t mip, const Rect& region, const void* data,
                       std::uint32_t rowPitch, std::uint32_t face, const std::uint32_t* palette) override;
    void destroyTexture(TextureHandle texture) override;
    ShaderHandle createShader(const ShaderDesc& desc, std::string* error) override;
    void destroyShader(ShaderHandle shader) override;
    BufferHandle createBuffer(BufferKind kind, std::size_t size, const void* data) override;
    void updateBuffer(BufferHandle buffer, std::size_t offset, std::span<const std::byte> data) override;
    void destroyBuffer(BufferHandle buffer) override;
    BufferSlice uploadTransient(BufferKind kind, std::span<const std::byte> data) override;

    void applySettings(const DisplaySettings& settings) override;
    void notifyResized() override { m_resizePending = true; }

    bool beginFrame() override;
    Extent2D outputExtent() const override { return m_output; }
    Extent2D sceneExtent() const override { return m_sceneExtent; }
    void beginScene(const ClearValues& clear) override;
    void endScene() override;
    bool beginRenderTarget(const RenderTargetDesc& target, const ClearValues& clear) override;
    void endRenderTarget() override;
    void beginOverlay(const Vec4& clearColor) override;
    void endOverlay() override;
    void endFrame() override;

    void setViewport(const Viewport& viewport) override;
    void setScissor(const Rect* rect) override;
    void clear(const ClearValues& values) override;
    void setFrameConstants(const FrameConstants& constants) override;
    void copyToTexture(const Rect& source, TextureHandle texture, std::uint32_t mip, const Rect& dest,
                       std::uint32_t face) override;

    void requestCapture() override { m_captureRequested = true; }
    bool readCapture(Image& out) override;
    void waitIdle() override { gl.Finish(); }
    const FrameStats& stats() const override { return m_stats; }

protected:
    void submit(const DrawCall& call) override;

private:
    enum class Pass { None, Scene, Target, Overlay };

    bool hasExtension(std::string_view name) const;
    GLuint compileProgram(const std::string& vs, const std::string& fs, std::string* error);
    void chooseFormats(int version);
    void createSceneTargets();
    void destroySceneTargets();
    void applySwapInterval();
    GLuint sampler(const SamplerDesc& desc);
    void rebuildSamplers();
    std::pair<GLuint, std::size_t> ringAlloc(Ring& ring, std::size_t size, std::size_t align, std::uint32_t* handle);
    void resetRing(Ring& ring);
    void applyState(const PipelineState& s, const DrawCall& call, GLuint program);
    void invalidateState() { m_stateValid = false; }
    void beginPass(Pass pass, GLuint fbo, Extent2D extent, bool flipped, bool depth, bool alpha);
    void setDefaultViewport();
    void uploadLevel(GlTexture& t, std::uint32_t face, std::uint32_t level, const Rect& region, const void* data,
                     std::uint32_t rowPitch, const std::uint32_t* palette, bool allocate);
    void bindTexture(std::uint32_t unit, GLenum target, GLuint id);
    void activate(std::uint32_t unit);
    GLuint makeWhite(TextureType type);

    platform::Window& m_window;
    SDL_GLContext m_context = nullptr;
    gl::Api gl;
    DeviceInfo m_info;
    DisplaySettings m_settings;
    FrameStats m_stats;
    int m_debugErrors = 0;
    std::array<GlFormat, kTextureFormatCount> m_formats{};

    detail::HandleTable<GlTexture> m_textures;
    detail::HandleTable<GlBuffer> m_buffers;
    detail::HandleTable<GlShader> m_shaders;
    std::unordered_map<std::uint64_t, std::uint32_t> m_shaderByHash;
    std::unordered_map<std::uint64_t, GLuint> m_samplers;
    TextureHandle m_whiteHandle, m_whiteCubeHandle;
    GLuint m_white = 0, m_whiteCube = 0;
    float m_maxAniso = 1.0f;
    GLint m_uboAlign = 256;
    GLint m_maxSamples = 1;

    GLuint m_progMesh = 0, m_progOverlay = 0, m_progComposite = 0;
    GLuint m_vaoMesh = 0, m_vaoOverlay = 0, m_vaoCustom = 0, m_vaoEmpty = 0;
    struct VaoBinding {
        GLuint vb = 0;
        std::size_t offset = ~std::size_t{0};
        GLuint ib = ~0u;
        std::uint64_t layout = 0;
    } m_vaoState[3];
    GLuint m_currentVao = 0;
    GLuint m_currentProgram = 0;

    Ring m_vertexRing, m_indexRing, m_uniformRing;

    // Scene targets.
    Extent2D m_output, m_sceneExtent;
    std::uint32_t m_samples = 1;
    GLuint m_sceneFbo = 0, m_resolveFbo = 0, m_sceneTex = 0, m_colorRb = 0, m_depthRb = 0;
    GLuint m_targetFbo = 0, m_copyFbo = 0;
    RenderTargetDesc m_target;
    Pass m_pass = Pass::None;
    GLuint m_passFbo = 0;
    Extent2D m_passExtent;
    bool m_passFlipped = false;
    bool m_passHasDepth = false;
    bool m_passColorAlpha = true;
    bool m_inFrame = false;
    bool m_sceneRendered = false;
    bool m_resizePending = true;
    Viewport m_viewport;
    bool m_scissorOn = false;
    Rect m_scissor;

    PipelineState m_state;
    bool m_stateValid = false;
    Vec4 m_blendConstant{-1, -1, -1, -1};
    float m_bias[2] = {0, 0};
    std::array<GLuint, kMaxTextureStages> m_boundTex{};
    std::array<GLenum, kMaxTextureStages> m_boundTarget{};
    std::array<GLuint, kMaxTextureStages> m_boundSampler{};
    std::uint32_t m_activeUnit = ~0u;

    std::vector<std::byte> m_blockScratch; // a draw's uniform blocks, reused

    bool m_captureRequested = false;
    bool m_captureReady = false;
    Image m_capture;
};

GlDevice::~GlDevice() {
    if (!m_context)
        return;
    SDL_GL_MakeCurrent(m_window.sdl(), m_context);
    destroySceneTargets();
    m_textures.forEach([&](std::uint32_t, GlTexture& t) { gl.DeleteTextures(1, &t.id); });
    m_buffers.forEach([&](std::uint32_t, GlBuffer& b) { gl.DeleteBuffers(1, &b.id); });
    m_shaders.forEach([&](std::uint32_t, GlShader& s) { gl.DeleteProgram(s.program); });
    for (auto& [k, s] : m_samplers)
        gl.DeleteSamplers(1, &s);
    for (GLuint p : {m_progMesh, m_progOverlay, m_progComposite})
        if (p)
            gl.DeleteProgram(p);
    for (GLuint v : {m_vaoMesh, m_vaoOverlay, m_vaoCustom, m_vaoEmpty})
        if (v)
            gl.DeleteVertexArrays(1, &v);
    for (GLuint f : {m_targetFbo, m_copyFbo})
        if (f)
            gl.DeleteFramebuffers(1, &f);
    SDL_GL_DestroyContext(m_context);
}

bool GlDevice::hasExtension(std::string_view name) const {
    GLint n = 0;
    gl.GetIntegerv(GL_NUM_EXTENSIONS, &n);
    for (GLint i = 0; i < n; ++i) {
        const auto* e = reinterpret_cast<const char*>(gl.GetStringi(GL_EXTENSIONS, static_cast<GLuint>(i)));
        if (e && name == e)
            return true;
    }
    return false;
}

void GlDevice::chooseFormats(int version) {
    const bool s3tc = hasExtension("GL_EXT_texture_compression_s3tc") && !debugForceCpuBlockDecode();
    const bool rgb565 = version >= 41 || hasExtension("GL_ARB_ES2_compatibility");
    const std::array<GLint, 4> id{GL_RED, GL_GREEN, GL_BLUE, GL_ALPHA};
    const std::array<GLint, 4> opaque{GL_RED, GL_GREEN, GL_BLUE, GL_ONE};
    for (std::uint32_t i = 0; i < kTextureFormatCount; ++i) {
        GlFormat f;
        switch (static_cast<TextureFormat>(i)) {
        case TextureFormat::RGBA8: f = {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, id}; break;
        case TextureFormat::A8R8G8B8: f = {GL_RGBA8, GL_BGRA, GL_UNSIGNED_BYTE, id}; break;
        case TextureFormat::X8R8G8B8: f = {GL_RGBA8, GL_BGRA, GL_UNSIGNED_BYTE, opaque}; break;
        case TextureFormat::R5G6B5: f = {rgb565 ? GLenum(GL_RGB565) : GLenum(GL_RGB5), GL_RGB, GL_UNSIGNED_SHORT_5_6_5, id}; break;
        case TextureFormat::X1R5G5B5: f = {GL_RGB5_A1, GL_BGRA, GL_UNSIGNED_SHORT_1_5_5_5_REV, opaque}; break;
        case TextureFormat::A1R5G5B5: f = {GL_RGB5_A1, GL_BGRA, GL_UNSIGNED_SHORT_1_5_5_5_REV, id}; break;
        case TextureFormat::A4R4G4B4: f = {GL_RGBA4, GL_BGRA, GL_UNSIGNED_SHORT_4_4_4_4_REV, id}; break;
        case TextureFormat::L8: f = {GL_R8, GL_RED, GL_UNSIGNED_BYTE, {GL_RED, GL_RED, GL_RED, GL_ONE}}; break;
        case TextureFormat::A8: f = {GL_R8, GL_RED, GL_UNSIGNED_BYTE, {GL_ONE, GL_ONE, GL_ONE, GL_RED}}; break;
        case TextureFormat::A8L8: f = {GL_RG8, GL_RG, GL_UNSIGNED_BYTE, {GL_RED, GL_RED, GL_RED, GL_GREEN}}; break;
        case TextureFormat::DXT1: f = {GL_COMPRESSED_RGBA_S3TC_DXT1_EXT, 0, 0, id, true}; break;
        case TextureFormat::DXT3: f = {GL_COMPRESSED_RGBA_S3TC_DXT3_EXT, 0, 0, id, true}; break;
        case TextureFormat::DXT5: f = {GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, 0, 0, id, true}; break;
        case TextureFormat::P8: f = {GL_RGBA8, GL_BGRA, GL_UNSIGNED_BYTE, id, false, true}; break;
        case TextureFormat::D24S8: f = {GL_DEPTH24_STENCIL8, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, id}; break;
        }
        if (f.compressed && !s3tc)
            f = {GL_RGBA8, GL_BGRA, GL_UNSIGNED_BYTE, id, false, true};
        m_formats[i] = f;
    }
    m_info.nativeBlockCompression = s3tc;
}

bool GlDevice::init(const DeviceCreateInfo& ci, std::string* error) {
    m_settings = ci.settings;
    m_settings.sanitize();
    m_context = SDL_GL_CreateContext(m_window.sdl());
    if (!m_context) {
        *error = std::format("cannot create an OpenGL 3.3 core context: {}", SDL_GetError());
        return false;
    }
    SDL_GL_MakeCurrent(m_window.sdl(), m_context);
    std::string missing;
    if (!gl.load(&missing)) {
        *error = "OpenGL functions missing: " + missing;
        return false;
    }
    GLint major = 0, minor = 0;
    gl.GetIntegerv(GL_MAJOR_VERSION, &major);
    gl.GetIntegerv(GL_MINOR_VERSION, &minor);
    if (major * 10 + minor < 33) {
        *error = std::format("OpenGL 3.3 required, driver provides {}.{}", major, minor);
        return false;
    }

    auto str = [&](GLenum e) {
        const auto* s = reinterpret_cast<const char*>(gl.GetString(e));
        return std::string(s ? s : "");
    };
    m_info.backend = Backend::OpenGL;
    m_info.apiVersion = "OpenGL " + str(GL_VERSION);
    m_info.deviceName = str(GL_RENDERER);
    m_info.driverInfo = str(GL_VENDOR);
    GLint maxTex = 0;
    gl.GetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTex);
    m_info.maxTextureSize = static_cast<std::uint32_t>(maxTex);
    gl.GetIntegerv(GL_MAX_SAMPLES, &m_maxSamples);
    for (std::uint32_t s = 1; s <= 8 && static_cast<GLint>(s) <= std::max(m_maxSamples, 1); s *= 2)
        m_info.msaaSamples.push_back(s);
    if (major * 10 + minor >= 46 || hasExtension("GL_ARB_texture_filter_anisotropic") ||
        hasExtension("GL_EXT_texture_filter_anisotropic")) {
        gl.GetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY, &m_maxAniso);
    }
    m_info.maxAnisotropy = m_maxAniso;
    GLfloat pointRange[2] = {1.0f, 1.0f};
    gl.GetFloatv(GL_POINT_SIZE_RANGE, pointRange);
    m_info.maxPointSize = pointRange[1];
    m_info.fillModes = true;
    m_info.depthStencilFormat = "D24S8";
    gl.GetIntegerv(GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT, &m_uboAlign);
    m_uboAlign = std::max<GLint>(m_uboAlign, 16);
    chooseFormats(major * 10 + minor);
    log::info("gl: depth-stencil {}, BCn {}, max point size {}", m_info.depthStencilFormat,
              m_info.nativeBlockCompression ? "native" : "decoded on the CPU", m_info.maxPointSize);

    if (m_settings.validation && gl.DebugMessageCallback) {
        gl.Enable(GL_DEBUG_OUTPUT);
        gl.Enable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
        gl.DebugMessageCallback(debugCallback, &m_debugErrors);
        log::info("gl: debug output enabled");
    }
    // Shaders write gl_PointSize; cube maps filter across faces as on Vulkan.
    gl.Enable(GL_PROGRAM_POINT_SIZE);
    gl.Enable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
    // Flat-shaded varyings take the first vertex's value, as Direct3D and
    // Vulkan do (xgfx's D3DSHADE_FLAT).
    gl.ProvokingVertex(GL_FIRST_VERTEX_CONVENTION);

    std::string perr;
    m_progMesh = compileProgram(MA_SHADER_GLSL(mesh_vert), MA_SHADER_GLSL(mesh_frag), &perr);
    if (m_progMesh)
        m_progOverlay = compileProgram(MA_SHADER_GLSL(overlay_vert), MA_SHADER_GLSL(overlay_frag), &perr);
    if (m_progOverlay)
        m_progComposite = compileProgram(MA_SHADER_GLSL(composite_vert), MA_SHADER_GLSL(composite_frag), &perr);
    if (!m_progComposite) {
        *error = "shader compilation failed: " + perr;
        return false;
    }
    // One VAO per built-in vertex format, one for shader draws, plus an
    // empty one for attribute-less draws.
    gl.GenVertexArrays(1, &m_vaoMesh);
    gl.GenVertexArrays(1, &m_vaoOverlay);
    gl.GenVertexArrays(1, &m_vaoCustom);
    gl.GenVertexArrays(1, &m_vaoEmpty);
    gl.BindVertexArray(m_vaoMesh);
    for (GLuint i = 0; i < 5; ++i)
        gl.EnableVertexAttribArray(i);
    gl.BindVertexArray(m_vaoOverlay);
    for (GLuint i = 0; i < 3; ++i)
        gl.EnableVertexAttribArray(i);
    gl.BindVertexArray(0);
    gl.GenFramebuffers(1, &m_targetFbo);
    gl.GenFramebuffers(1, &m_copyFbo);

    const std::uint32_t white[6] = {0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
    TextureDesc wd;
    wd.debugName = "white";
    std::array<TextureData, 6> wdata;
    for (std::uint32_t i = 0; i < 6; ++i)
        wdata[i] = {&white[i], 0};
    m_whiteHandle = createTexture(wd, std::span(wdata.data(), 1));
    wd.type = TextureType::Cube;
    wd.debugName = "white cube";
    m_whiteCubeHandle = createTexture(wd, wdata);
    if (!m_whiteHandle || !m_whiteCubeHandle) {
        *error = "cannot create the default textures";
        return false;
    }
    m_white = m_textures.get(m_whiteHandle.id)->id;
    m_whiteCube = m_textures.get(m_whiteCubeHandle.id)->id;

    applySwapInterval();
    m_resizePending = true;
    return true;
}

GLuint GlDevice::compileProgram(const std::string& vsSrc, const std::string& fsSrc, std::string* error) {
    auto compile = [&](GLenum type, const std::string& src) -> GLuint {
        GLuint s = gl.CreateShader(type);
        const char* text = src.c_str();
        gl.ShaderSource(s, 1, &text, nullptr);
        gl.CompileShader(s);
        GLint ok = 0;
        gl.GetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char buf[4096];
            GLsizei len = 0;
            gl.GetShaderInfoLog(s, sizeof(buf), &len, buf);
            *error = std::string(buf, static_cast<std::size_t>(len));
            gl.DeleteShader(s);
            return 0;
        }
        return s;
    };
    GLuint vs = compile(GL_VERTEX_SHADER, vsSrc);
    if (!vs)
        return 0;
    GLuint fs = compile(GL_FRAGMENT_SHADER, fsSrc);
    if (!fs) {
        gl.DeleteShader(vs);
        return 0;
    }
    GLuint p = gl.CreateProgram();
    gl.AttachShader(p, vs);
    gl.AttachShader(p, fs);
    gl.LinkProgram(p);
    gl.DeleteShader(vs);
    gl.DeleteShader(fs);
    GLint ok = 0;
    gl.GetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char buf[4096];
        GLsizei len = 0;
        gl.GetProgramInfoLog(p, sizeof(buf), &len, buf);
        *error = std::string(buf, static_cast<std::size_t>(len));
        gl.DeleteProgram(p);
        return 0;
    }
    // GLSL 3.30 has no binding qualifiers: assign them here.
    for (auto [name, binding] : {std::pair{"FrameBlock", kFrameBinding}, {"DrawBlock", kDrawBinding},
                                 {"FixedBlock", kFixedBinding}, {"UserBlock", kUserBinding}})
        if (GLuint b = gl.GetUniformBlockIndex(p, name); b != GL_INVALID_INDEX)
            gl.UniformBlockBinding(p, b, binding);
    gl.UseProgram(p);
    for (auto [name, unit] : {std::pair{"uTexture0", 0}, {"uTexture1", 1}, {"uScene", 0}, {"maTex0", 0},
                              {"maTex1", 1}, {"maTex2", 2}, {"maTex3", 3}})
        if (GLint loc = gl.GetUniformLocation(p, name); loc >= 0)
            gl.Uniform1i(loc, unit);
    gl.UseProgram(0);
    m_currentProgram = 0;
    return p;
}

void GlDevice::applySwapInterval() {
    int interval = 1;
    switch (m_settings.vsync) {
    case VsyncMode::Off: interval = 0; break;
    case VsyncMode::On: interval = 1; break;
    case VsyncMode::Mailbox: interval = 1; break; // no mailbox in OpenGL; closest tear-free mode
    case VsyncMode::Adaptive: interval = -1; break;
    }
    if (!SDL_GL_SetSwapInterval(interval) && interval == -1)
        SDL_GL_SetSwapInterval(1);
}

void GlDevice::applySettings(const DisplaySettings& settings) {
    DisplaySettings s = settings;
    s.sanitize();
    const bool targets = s.msaa != m_settings.msaa || s.renderScale != m_settings.renderScale;
    const bool aniso = s.anisotropy != m_settings.anisotropy;
    const bool vsync = s.vsync != m_settings.vsync;
    m_settings = s;
    if (vsync)
        applySwapInterval();
    if (aniso)
        rebuildSamplers();
    if (targets)
        m_resizePending = true;
}

// --- Textures ----------------------------------------------------------------

void GlDevice::activate(std::uint32_t unit) {
    if (m_activeUnit != unit) {
        gl.ActiveTexture(GL_TEXTURE0 + unit);
        m_activeUnit = unit;
    }
}

void GlDevice::bindTexture(std::uint32_t unit, GLenum target, GLuint id) {
    if (m_boundTex[unit] == id && m_boundTarget[unit] == target)
        return;
    activate(unit);
    gl.BindTexture(target, id);
    m_boundTex[unit] = id;
    m_boundTarget[unit] = target;
}

// Uploads a region of one level of one face (allocating the level first
// when `allocate`). The texture is bound to unit 0.
void GlDevice::uploadLevel(GlTexture& t, std::uint32_t face, std::uint32_t level, const Rect& region,
                           const void* data, std::uint32_t rowPitch, const std::uint32_t* palette, bool allocate) {
    const GlFormat& f = m_formats[static_cast<std::size_t>(t.format)];
    const GLenum target = t.type == TextureType::Cube ? GL_TEXTURE_CUBE_MAP_POSITIVE_X + face : GL_TEXTURE_2D;
    const auto w = static_cast<GLsizei>(region.width), h = static_cast<GLsizei>(region.height);
    std::vector<std::uint8_t> packed;
    const void* src = nullptr;
    std::size_t bytes = 0;
    if (data) {
        const std::uint32_t pitch = rowPitch ? rowPitch : formatRowBytes(t.format, region.width);
        if (f.cpu) {
            packed.resize(static_cast<std::size_t>(region.width) * region.height * 4);
            if (!decodeToBgra8(t.format, data, region.width, region.height, pitch, palette, packed.data())) {
                log::warn("gl: texture '{}': cannot convert {} data", t.name, formatInfo(t.format).name);
                packed.clear();
            }
        } else {
            // Repack to tight rows: one code path for plain and compressed data.
            const std::uint32_t rowBytes = formatRowBytes(t.format, region.width);
            const std::uint32_t rows = formatRows(t.format, region.height);
            packed.resize(static_cast<std::size_t>(rowBytes) * rows);
            for (std::uint32_t y = 0; y < rows; ++y)
                std::memcpy(packed.data() + static_cast<std::size_t>(y) * rowBytes,
                            static_cast<const std::uint8_t*>(data) + static_cast<std::size_t>(y) * pitch, rowBytes);
        }
        src = packed.empty() ? nullptr : packed.data();
        bytes = packed.size();
    }
    gl.PixelStorei(GL_UNPACK_ALIGNMENT, 1);
    gl.PixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    if (allocate) {
        if (f.compressed) {
            const std::size_t levelBytes = formatLevelBytes(t.format, region.width, region.height);
            std::vector<std::uint8_t> zero;
            if (!src) {
                zero.resize(levelBytes);
                src = zero.data();
            }
            gl.CompressedTexImage2D(target, static_cast<GLint>(level), f.internal, w, h, 0,
                                    static_cast<GLsizei>(levelBytes), src);
        } else {
            gl.TexImage2D(target, static_cast<GLint>(level), static_cast<GLint>(f.internal), w, h, 0, f.format, f.type,
                          src);
        }
    } else if (src) {
        if (f.compressed)
            gl.CompressedTexSubImage2D(target, static_cast<GLint>(level), region.x, region.y, w, h, f.internal,
                                       static_cast<GLsizei>(bytes), src);
        else
            gl.TexSubImage2D(target, static_cast<GLint>(level), region.x, region.y, w, h, f.format, f.type, src);
    }
}

TextureHandle GlDevice::createTexture(const TextureDesc& desc, std::span<const TextureData> mips) {
    GlTexture t;
    t.width = std::max(desc.width, 1u);
    t.height = std::max(desc.height, 1u);
    t.mips = std::clamp(desc.mipLevels, 1u, mipCount(t.width, t.height));
    t.type = desc.type;
    t.layers = desc.type == TextureType::Cube ? 6 : 1;
    t.target = desc.type == TextureType::Cube ? GL_TEXTURE_CUBE_MAP : GL_TEXTURE_2D;
    t.format = desc.format;
    t.usage = desc.usage;
    t.name = desc.debugName;
    const bool depth = desc.format == TextureFormat::D24S8;
    const bool target = (desc.usage & TextureUsage::RenderTarget) != 0;
    const bool targetFormat = desc.format == TextureFormat::RGBA8 || desc.format == TextureFormat::A8R8G8B8 ||
                              desc.format == TextureFormat::X8R8G8B8 || desc.format == TextureFormat::R5G6B5;
    if (desc.type == TextureType::Cube && t.width != t.height) {
        log::error("gl: cube texture '{}' is not square ({}x{})", desc.debugName, t.width, t.height);
        return {};
    }
    if ((target && !targetFormat) || (depth != ((desc.usage & TextureUsage::DepthStencil) != 0))) {
        log::error("gl: texture '{}': format {} cannot have this usage", desc.debugName, formatInfo(desc.format).name);
        return {};
    }
    const GlFormat& f = m_formats[static_cast<std::size_t>(desc.format)];
    gl.GenTextures(1, &t.id);
    bindTexture(0, t.target, t.id);
    activate(0);
    gl.TexParameteri(t.target, GL_TEXTURE_BASE_LEVEL, 0);
    gl.TexParameteri(t.target, GL_TEXTURE_MAX_LEVEL, static_cast<GLint>(t.mips - 1));
    gl.TexParameteriv(t.target, GL_TEXTURE_SWIZZLE_RGBA, f.swizzle.data());
    if (t.format == TextureFormat::P8 && !mips.empty() && mips[0].palette)
        t.palette.assign(mips[0].palette, mips[0].palette + 256);
    for (std::uint32_t face = 0; face < t.layers; ++face) {
        for (std::uint32_t level = 0; level < t.mips; ++level) {
            const std::size_t i = static_cast<std::size_t>(face) * t.mips + level;
            const TextureData* d = i < mips.size() && mips[i].data ? &mips[i] : nullptr;
            const std::uint32_t* palette = d && d->palette ? d->palette : t.palette.empty() ? nullptr : t.palette.data();
            const Rect r{0, 0, mipDim(t.width, level), mipDim(t.height, level)};
            if (depth) {
                gl.TexImage2D(GL_TEXTURE_2D, static_cast<GLint>(level), GL_DEPTH24_STENCIL8, static_cast<GLsizei>(r.width),
                              static_cast<GLsizei>(r.height), 0, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, nullptr);
                continue;
            }
            uploadLevel(t, face, level, r, d ? d->data : nullptr, d ? d->rowPitch : 0, palette, true);
        }
    }
    if (gl.ObjectLabel && !desc.debugName.empty())
        gl.ObjectLabel(GL_TEXTURE, t.id, -1, desc.debugName.c_str());
    return TextureHandle{m_textures.insert(std::move(t))};
}

void GlDevice::updateTexture(TextureHandle handle, std::uint32_t mip, const Rect& r, const void* data,
                             std::uint32_t rowPitch, std::uint32_t face, const std::uint32_t* palette) {
    GlTexture* t = m_textures.get(handle.id);
    if (!t || mip >= t->mips || face >= t->layers || !data || r.width == 0 || r.height == 0 ||
        t->format == TextureFormat::D24S8)
        return;
    if (palette && t->format == TextureFormat::P8)
        t->palette.assign(palette, palette + 256);
    if (!palette && !t->palette.empty())
        palette = t->palette.data();
    bindTexture(0, t->target, t->id);
    activate(0);
    uploadLevel(*t, face, mip, r, data, rowPitch, palette, false);
}

void GlDevice::destroyTexture(TextureHandle handle) {
    if (handle == m_whiteHandle || handle == m_whiteCubeHandle)
        return;
    if (auto t = m_textures.remove(handle.id)) {
        gl.DeleteTextures(1, &t->id);
        m_boundTex.fill(0);
    }
}

GLuint GlDevice::sampler(const SamplerDesc& desc) {
    const std::uint64_t key = desc.key();
    if (auto it = m_samplers.find(key); it != m_samplers.end())
        return it->second;
    GLuint s = 0;
    gl.GenSamplers(1, &s);
    GLint minF = GL_LINEAR_MIPMAP_LINEAR, magF = GL_LINEAR;
    float aniso = 1.0f;
    switch (desc.filter) {
    case Filter::Point:
        minF = GL_NEAREST_MIPMAP_NEAREST;
        magF = GL_NEAREST;
        break;
    case Filter::Bilinear: minF = GL_LINEAR_MIPMAP_NEAREST; break;
    case Filter::Trilinear: aniso = static_cast<float>(m_settings.anisotropy); break;
    case Filter::Custom: {
        magF = glFilter(desc.magFilter);
        const bool linearMin = glFilter(desc.minFilter) == GL_LINEAR;
        switch (desc.mipFilter) {
        case TexFilter::None: minF = linearMin ? GL_LINEAR : GL_NEAREST; break; // level 0 only
        case TexFilter::Point: minF = linearMin ? GL_LINEAR_MIPMAP_NEAREST : GL_NEAREST_MIPMAP_NEAREST; break;
        case TexFilter::Linear:
        case TexFilter::Anisotropic: minF = linearMin ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST_MIPMAP_LINEAR; break;
        }
        if (desc.minFilter == TexFilter::Anisotropic || desc.magFilter == TexFilter::Anisotropic)
            aniso = static_cast<float>(desc.maxAnisotropy ? desc.maxAnisotropy : m_settings.anisotropy);
        break;
    }
    }
    gl.SamplerParameteri(s, GL_TEXTURE_MIN_FILTER, minF);
    gl.SamplerParameteri(s, GL_TEXTURE_MAG_FILTER, magF);
    gl.SamplerParameteri(s, GL_TEXTURE_WRAP_S, toGl(desc.addressU));
    gl.SamplerParameteri(s, GL_TEXTURE_WRAP_T, toGl(desc.addressV));
    gl.SamplerParameteri(s, GL_TEXTURE_WRAP_R, toGl(desc.addressW));
    gl.SamplerParameterf(s, GL_TEXTURE_LOD_BIAS, desc.mipLodBias);
    const float borders[3][4] = {{0, 0, 0, 0}, {0, 0, 0, 1}, {1, 1, 1, 1}};
    gl.SamplerParameterfv(s, GL_TEXTURE_BORDER_COLOR, borders[static_cast<std::size_t>(desc.border)]);
    if (aniso > 1.0f && m_maxAniso > 1.0f)
        gl.SamplerParameterf(s, GL_TEXTURE_MAX_ANISOTROPY, std::min(m_maxAniso, aniso));
    m_samplers.emplace(key, s);
    return s;
}

void GlDevice::rebuildSamplers() {
    for (auto& [k, s] : m_samplers)
        gl.DeleteSamplers(1, &s);
    m_samplers.clear();
    m_boundSampler.fill(~0u);
}

// --- Shaders -------------------------------------------------------------------

ShaderHandle GlDevice::createShader(const ShaderDesc& desc, std::string* error) {
    const std::uint64_t hash = shaderHash(desc);
    if (auto it = m_shaderByHash.find(hash); it != m_shaderByHash.end()) {
        ++m_shaders.get(it->second)->refs;
        return ShaderHandle{it->second};
    }
    std::string log;
    const GLuint program = compileProgram(assembleShaderSource(Backend::OpenGL, ShaderStage::Vertex, desc),
                                          assembleShaderSource(Backend::OpenGL, ShaderStage::Fragment, desc), &log);
    if (!program) {
        const std::string msg = std::format("shader '{}': {}", desc.debugName, log);
        log::error("gl: {}", msg);
        if (error)
            *error = msg;
        return {};
    }
    GlShader s;
    s.program = program;
    s.textures = desc.textures;
    s.hash = hash;
    s.refs = 1;
    if (GLuint b = gl.GetUniformBlockIndex(program, "UserBlock"); b != GL_INVALID_INDEX)
        gl.GetActiveUniformBlockiv(program, b, GL_UNIFORM_BLOCK_DATA_SIZE, &s.userBlockSize);
    if (gl.ObjectLabel && !desc.debugName.empty())
        gl.ObjectLabel(GL_PROGRAM, program, -1, desc.debugName.c_str());
    const std::uint32_t id = m_shaders.insert(s);
    m_shaderByHash.emplace(hash, id);
    return ShaderHandle{id};
}

void GlDevice::destroyShader(ShaderHandle handle) {
    GlShader* s = m_shaders.get(handle.id);
    if (!s || --s->refs > 0)
        return;
    m_shaderByHash.erase(s->hash);
    if (m_currentProgram == s->program) {
        gl.UseProgram(0);
        m_currentProgram = 0;
    }
    gl.DeleteProgram(s->program);
    m_shaders.remove(handle.id);
}

// --- Buffers -------------------------------------------------------------------

BufferHandle GlDevice::createBuffer(BufferKind kind, std::size_t size, const void* data) {
    GlBuffer b;
    b.size = size;
    b.index = kind == BufferKind::Index;
    gl.GenBuffers(1, &b.id);
    // GL_COPY_WRITE_BUFFER is not VAO state, so uploads never disturb draws.
    gl.BindBuffer(GL_COPY_WRITE_BUFFER, b.id);
    gl.BufferData(GL_COPY_WRITE_BUFFER, static_cast<GLsizeiptr>(size), data, GL_STATIC_DRAW);
    const BufferHandle h{m_buffers.insert(b)};
    if (data && b.index)
        noteIndexData(h.id, 0, std::span(static_cast<const std::byte*>(data), size));
    return h;
}

void GlDevice::updateBuffer(BufferHandle handle, std::size_t offset, std::span<const std::byte> data) {
    const GlBuffer* b = m_buffers.get(handle.id);
    if (!b || offset + data.size() > b->size)
        return;
    if (b->index)
        noteIndexData(handle.id, offset, data);
    gl.BindBuffer(GL_COPY_WRITE_BUFFER, b->id);
    gl.BufferSubData(GL_COPY_WRITE_BUFFER, static_cast<GLintptr>(offset), static_cast<GLsizeiptr>(data.size()),
                     data.data());
}

void GlDevice::destroyBuffer(BufferHandle handle) {
    if (auto b = m_buffers.remove(handle.id)) {
        forgetIndexData(handle.id);
        gl.DeleteBuffers(1, &b->id);
        for (auto& v : m_vaoState)
            v = {};
    }
}

std::pair<GLuint, std::size_t> GlDevice::ringAlloc(Ring& ring, std::size_t size, std::size_t align,
                                                   std::uint32_t* handle) {
    while (true) {
        if (ring.current >= ring.chunks.size()) {
            Ring::Chunk c;
            c.size = std::max(kRingChunkSize, (size + align) * 2);
            gl.GenBuffers(1, &c.gl);
            gl.BindBuffer(GL_COPY_WRITE_BUFFER, c.gl);
            gl.BufferData(GL_COPY_WRITE_BUFFER, static_cast<GLsizeiptr>(c.size), nullptr, GL_STREAM_DRAW);
            c.handle = m_buffers.insert(GlBuffer{c.gl, c.size, false});
            ring.chunks.push_back(c);
        }
        Ring::Chunk& c = ring.chunks[ring.current];
        const std::size_t offset = (c.offset + align - 1) / align * align;
        if (offset + size <= c.size) {
            c.offset = offset + size;
            if (handle)
                *handle = c.handle;
            return {c.gl, offset};
        }
        ++ring.current;
    }
}

void GlDevice::resetRing(Ring& ring) {
    for (auto& c : ring.chunks) {
        if (c.offset == 0)
            continue;
        // Orphan: the driver hands us fresh storage, no waiting on the GPU.
        gl.BindBuffer(GL_COPY_WRITE_BUFFER, c.gl);
        gl.BufferData(GL_COPY_WRITE_BUFFER, static_cast<GLsizeiptr>(c.size), nullptr, GL_STREAM_DRAW);
        c.offset = 0;
    }
    ring.current = 0;
}

BufferSlice GlDevice::uploadTransient(BufferKind kind, std::span<const std::byte> data) {
    Ring& ring = kind == BufferKind::Vertex ? m_vertexRing : m_indexRing;
    std::uint32_t handle = 0;
    const auto [buf, offset] = ringAlloc(ring, std::max<std::size_t>(data.size(), 4), 16, &handle);
    gl.BindBuffer(GL_COPY_WRITE_BUFFER, buf);
    gl.BufferSubData(GL_COPY_WRITE_BUFFER, static_cast<GLintptr>(offset), static_cast<GLsizeiptr>(data.size()),
                     data.data());
    m_stats.transientBytes += data.size();
    if (kind == BufferKind::Index)
        noteIndexData(handle, offset, data);
    return {BufferHandle{handle}, static_cast<std::uint32_t>(offset)};
}

// --- Targets -------------------------------------------------------------------

void GlDevice::destroySceneTargets() {
    if (m_sceneFbo)
        gl.DeleteFramebuffers(1, &m_sceneFbo);
    if (m_resolveFbo)
        gl.DeleteFramebuffers(1, &m_resolveFbo);
    if (m_sceneTex)
        gl.DeleteTextures(1, &m_sceneTex);
    if (m_colorRb)
        gl.DeleteRenderbuffers(1, &m_colorRb);
    if (m_depthRb)
        gl.DeleteRenderbuffers(1, &m_depthRb);
    m_sceneFbo = m_resolveFbo = m_sceneTex = m_colorRb = m_depthRb = 0;
    m_boundTex.fill(0);
}

void GlDevice::createSceneTargets() {
    destroySceneTargets();
    m_sceneExtent = scaledExtent(m_output, m_settings.renderScale);
    m_samples = std::min<std::uint32_t>(m_settings.msaa, static_cast<std::uint32_t>(std::max(m_maxSamples, 1)));
    const auto w = static_cast<GLsizei>(m_sceneExtent.width), h = static_cast<GLsizei>(m_sceneExtent.height);

    gl.GenTextures(1, &m_sceneTex);
    bindTexture(0, GL_TEXTURE_2D, m_sceneTex);
    activate(0);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    gl.TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);

    // The original's D24S8 depth-stencil buffer (MA 0x000370b0).
    gl.GenRenderbuffers(1, &m_depthRb);
    gl.BindRenderbuffer(GL_RENDERBUFFER, m_depthRb);
    gl.RenderbufferStorageMultisample(GL_RENDERBUFFER, m_samples > 1 ? static_cast<GLsizei>(m_samples) : 0,
                                      GL_DEPTH24_STENCIL8, w, h);

    gl.GenFramebuffers(1, &m_sceneFbo);
    gl.BindFramebuffer(GL_FRAMEBUFFER, m_sceneFbo);
    if (m_samples > 1) {
        gl.GenRenderbuffers(1, &m_colorRb);
        gl.BindRenderbuffer(GL_RENDERBUFFER, m_colorRb);
        gl.RenderbufferStorageMultisample(GL_RENDERBUFFER, static_cast<GLsizei>(m_samples), GL_RGBA8, w, h);
        gl.FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, m_colorRb);
    } else {
        gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_sceneTex, 0);
    }
    gl.FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_depthRb);
    if (gl.CheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        log::error("gl: scene framebuffer incomplete");

    if (m_samples > 1) {
        gl.GenFramebuffers(1, &m_resolveFbo);
        gl.BindFramebuffer(GL_FRAMEBUFFER, m_resolveFbo);
        gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_sceneTex, 0);
        if (gl.CheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            log::error("gl: resolve framebuffer incomplete");
    }
    gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
    log::debug("gl: scene target {}x{} ({}x MSAA), output {}x{}", w, h, m_samples, m_output.width, m_output.height);
}

// --- Frame -----------------------------------------------------------------------

bool GlDevice::beginFrame() {
    SDL_GL_MakeCurrent(m_window.sdl(), m_context);
    const platform::Extent px = m_window.pixelSize();
    if (m_window.minimized() || px.empty())
        return false;
    const Extent2D out{static_cast<std::uint32_t>(px.width), static_cast<std::uint32_t>(px.height)};
    if (out != m_output || m_resizePending || !m_sceneFbo) {
        m_output = out;
        createSceneTargets();
        m_resizePending = false;
    }
    resetRing(m_vertexRing);
    resetRing(m_indexRing);
    resetRing(m_uniformRing);
    m_stats = {};
    m_stats.apiErrors = static_cast<std::uint32_t>(m_debugErrors);
    m_inFrame = true;
    m_sceneRendered = false;
    m_captureReady = false;
    m_pass = Pass::None;
    invalidateState();
    return true;
}

void GlDevice::beginPass(Pass pass, GLuint fbo, Extent2D extent, bool flipped, bool depth, bool alpha) {
    m_pass = pass;
    m_passFbo = fbo;
    m_passExtent = extent;
    m_passFlipped = flipped;
    m_passHasDepth = depth;
    m_passColorAlpha = alpha;
    gl.BindFramebuffer(GL_FRAMEBUFFER, fbo);
    // gl_PointCoord's (0, 0) at the top of the image in either orientation.
    gl.PointParameteri(GL_POINT_SPRITE_COORD_ORIGIN, flipped ? GL_LOWER_LEFT : GL_UPPER_LEFT);
    invalidateState();
}

void GlDevice::setDefaultViewport() {
    setViewport({0, 0, static_cast<float>(m_passExtent.width), static_cast<float>(m_passExtent.height), 0, 1});
    setScissor(nullptr);
}

void GlDevice::beginScene(const ClearValues& clearValues) {
    if (!m_inFrame || m_pass != Pass::None || !m_sceneFbo)
        return;
    // The X8R8G8B8 back buffer: alpha stays 1.
    beginPass(Pass::Scene, m_sceneFbo, m_sceneExtent, true, true, false);
    setDefaultViewport();
    clear(clearValues);
}

void GlDevice::endScene() {
    if (m_pass != Pass::Scene)
        return;
    if (m_samples > 1) {
        const auto w = static_cast<GLint>(m_sceneExtent.width), h = static_cast<GLint>(m_sceneExtent.height);
        gl.Disable(GL_SCISSOR_TEST);
        m_scissorOn = false;
        gl.BindFramebuffer(GL_READ_FRAMEBUFFER, m_sceneFbo);
        gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, m_resolveFbo);
        gl.BlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }
    gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
    m_sceneRendered = true;
    m_pass = Pass::None;
}

bool GlDevice::beginRenderTarget(const RenderTargetDesc& target, const ClearValues& cv) {
    if (!m_inFrame || m_pass != Pass::None)
        return false;
    const GlTexture* color = m_textures.get(target.color.id);
    const GlTexture* depth = m_textures.get(target.depth.id);
    bool ok = color || depth;
    if (color)
        ok = ok && (color->usage & TextureUsage::RenderTarget) && target.colorMip < color->mips &&
             target.colorFace < color->layers;
    if (depth)
        ok = ok && (depth->usage & TextureUsage::DepthStencil);
    if (ok && color && depth)
        ok = mipDim(color->width, target.colorMip) == depth->width && mipDim(color->height, target.colorMip) == depth->height;
    if (ok) {
        gl.BindFramebuffer(GL_FRAMEBUFFER, m_targetFbo);
        if (color) {
            const GLenum texTarget =
                color->type == TextureType::Cube ? GL_TEXTURE_CUBE_MAP_POSITIVE_X + target.colorFace : GL_TEXTURE_2D;
            gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, texTarget, color->id,
                                    static_cast<GLint>(target.colorMip));
            const GLenum buf = GL_COLOR_ATTACHMENT0;
            gl.DrawBuffers(1, &buf);
            gl.ReadBuffer(GL_COLOR_ATTACHMENT0);
        } else {
            gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
            const GLenum none = GL_NONE;
            gl.DrawBuffers(1, &none);
            gl.ReadBuffer(GL_NONE);
        }
        gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, depth ? depth->id : 0, 0);
        ok = gl.CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    }
    if (!ok) {
        log::warn("gl: render target pass with unusable textures");
        gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
        m_pass = Pass::Target;
        m_target = {};
        return false;
    }
    m_target = target;
    const Extent2D extent = color ? Extent2D{mipDim(color->width, target.colorMip), mipDim(color->height, target.colorMip)}
                                  : Extent2D{depth->width, depth->height};
    beginPass(Pass::Target, m_targetFbo, extent, true, depth != nullptr, !color || formatInfo(color->format).hasAlpha);
    setDefaultViewport();
    clear(cv);
    return true;
}

void GlDevice::endRenderTarget() {
    if (m_pass != Pass::Target)
        return;
    gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
    m_pass = Pass::None;
    m_target = {};
}

void GlDevice::copyToTexture(const Rect& source, TextureHandle texture, std::uint32_t mip, const Rect& dest,
                             std::uint32_t face) {
    if (!m_inFrame || m_pass == Pass::Overlay)
        return;
    const GlTexture* dst = m_textures.get(texture.id);
    if (!dst || mip >= dst->mips || face >= dst->layers || !(dst->usage & TextureUsage::RenderTarget) ||
        texture == m_target.color || dest.width == 0 || dest.height == 0 || source.width == 0 || source.height == 0)
        return;
    GLuint srcFbo = m_sceneFbo;
    if (m_pass == Pass::Target) {
        if (!m_target.color)
            return;
        srcFbo = m_targetFbo;
    } else if (m_samples > 1) {
        // Resolve what the scene holds so far.
        const auto w = static_cast<GLint>(m_sceneExtent.width), h = static_cast<GLint>(m_sceneExtent.height);
        gl.Disable(GL_SCISSOR_TEST);
        gl.BindFramebuffer(GL_READ_FRAMEBUFFER, m_sceneFbo);
        gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, m_resolveFbo);
        gl.BlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        srcFbo = m_resolveFbo;
    }
    gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, m_copyFbo);
    const GLenum texTarget = dst->type == TextureType::Cube ? GL_TEXTURE_CUBE_MAP_POSITIVE_X + face : GL_TEXTURE_2D;
    gl.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, texTarget, dst->id, static_cast<GLint>(mip));
    gl.BindFramebuffer(GL_READ_FRAMEBUFFER, srcFbo);
    gl.Disable(GL_SCISSOR_TEST);
    // Both are stored top row first, so the rectangles need no flip.
    const bool same = source.width == dest.width && source.height == dest.height;
    gl.BlitFramebuffer(source.x, source.y, source.x + static_cast<GLint>(source.width),
                       source.y + static_cast<GLint>(source.height), dest.x, dest.y,
                       dest.x + static_cast<GLint>(dest.width), dest.y + static_cast<GLint>(dest.height),
                       GL_COLOR_BUFFER_BIT, same ? GL_NEAREST : GL_LINEAR);
    gl.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, texTarget, 0, 0);
    // Back to the pass's framebuffer and scissor.
    gl.BindFramebuffer(GL_FRAMEBUFFER, m_pass == Pass::None ? 0 : m_passFbo);
    if (m_pass != Pass::None) {
        const bool on = m_scissorOn;
        const Rect saved = m_scissor;
        m_scissorOn = false;
        setScissor(on ? &saved : nullptr);
    }
}

void GlDevice::beginOverlay(const Vec4& clearColor) {
    if (!m_inFrame || m_pass != Pass::None)
        return;
    beginPass(Pass::Overlay, 0, m_output, false, false, true);
    setDefaultViewport();
    ClearValues cv;
    cv.color = clearColor;
    cv.clearDepth = false;
    cv.clearStencil = false;
    clear(cv);
    if (m_sceneRendered) {
        gl.Disable(GL_BLEND);
        gl.Disable(GL_DEPTH_TEST);
        gl.Disable(GL_STENCIL_TEST);
        gl.Disable(GL_CULL_FACE);
        gl.PolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        invalidateState();
        gl.UseProgram(m_progComposite);
        m_currentProgram = m_progComposite;
        gl.BindVertexArray(m_vaoEmpty);
        m_currentVao = m_vaoEmpty;
        bindTexture(0, GL_TEXTURE_2D, m_sceneTex);
        const Filter f = m_sceneExtent == m_output ? Filter::Point : Filter::Bilinear;
        const GLuint s = sampler({f, AddressMode::Clamp, AddressMode::Clamp});
        gl.BindSampler(0, s);
        m_boundSampler[0] = s;
        gl.DrawArrays(GL_TRIANGLES, 0, 3);
    }
}

void GlDevice::endOverlay() { m_pass = Pass::None; }

void GlDevice::endFrame() {
    if (m_captureRequested) {
        const auto w = static_cast<GLsizei>(m_output.width), h = static_cast<GLsizei>(m_output.height);
        m_capture.width = m_output.width;
        m_capture.height = m_output.height;
        m_capture.pixels.resize(static_cast<std::size_t>(w) * h * 4);
        gl.BindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        gl.ReadBuffer(GL_BACK);
        gl.PixelStorei(GL_PACK_ALIGNMENT, 1);
        gl.ReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, m_capture.pixels.data());
        flipVertical(m_capture);
        for (std::size_t i = 3; i < m_capture.pixels.size(); i += 4)
            m_capture.pixels[i] = 255;
        m_captureRequested = false;
        m_captureReady = true;
    }
    SDL_GL_SwapWindow(m_window.sdl());
    m_inFrame = false;
    if (GLenum e = gl.GetError(); e != GL_NO_ERROR) {
        log::error("gl: error 0x{:04x} during frame", e);
        ++m_debugErrors;
    }
    m_stats.apiErrors = static_cast<std::uint32_t>(m_debugErrors);
}

bool GlDevice::readCapture(Image& out) {
    if (!m_captureReady)
        return false;
    out = std::move(m_capture);
    m_captureReady = false;
    return true;
}

// --- Pass commands --------------------------------------------------------------

void GlDevice::setViewport(const Viewport& v) {
    m_viewport = v;
    if (m_pass == Pass::None)
        return;
    // Offscreen targets are stored top row first: pixel rows are GL rows.
    const float y = m_passFlipped ? v.y : static_cast<float>(m_passExtent.height) - (v.y + v.height);
    gl.Viewport(static_cast<GLint>(v.x), static_cast<GLint>(y), static_cast<GLsizei>(v.width),
                static_cast<GLsizei>(v.height));
    gl.DepthRange(v.minDepth, v.maxDepth);
}

void GlDevice::setScissor(const Rect* r) {
    if (!r) {
        if (m_scissorOn)
            gl.Disable(GL_SCISSOR_TEST);
        m_scissorOn = false;
        return;
    }
    if (!m_scissorOn)
        gl.Enable(GL_SCISSOR_TEST);
    m_scissorOn = true;
    m_scissor = *r;
    const auto th = static_cast<GLint>(m_passExtent.height);
    const GLint y = m_passFlipped ? r->y : th - (r->y + static_cast<GLint>(r->height));
    gl.Scissor(r->x, y, static_cast<GLsizei>(r->width), static_cast<GLsizei>(r->height));
}

void GlDevice::clear(const ClearValues& cv) {
    if (m_pass == Pass::None || (m_pass == Pass::Target && !m_target.color && !m_target.depth))
        return;
    GLbitfield mask = 0;
    const bool hasColor = m_pass != Pass::Target || m_target.color;
    if (cv.clearColor && hasColor) {
        gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        // Targets without alpha keep alpha 1.
        gl.ClearColor(cv.color.x, cv.color.y, cv.color.z, m_passColorAlpha ? cv.color.w : 1.0f);
        mask |= GL_COLOR_BUFFER_BIT;
    }
    if (cv.clearDepth && m_passHasDepth) {
        gl.DepthMask(GL_TRUE);
        gl.ClearDepth(cv.depth);
        mask |= GL_DEPTH_BUFFER_BIT;
    }
    if (cv.clearStencil && m_passHasDepth) {
        gl.StencilMask(0xFF);
        gl.ClearStencil(cv.stencil);
        mask |= GL_STENCIL_BUFFER_BIT;
    }
    if (!mask)
        return;
    // Clear only the current viewport (glClear honours the scissor box).
    const bool hadScissor = m_scissorOn;
    const Rect saved = m_scissor;
    const Rect vp{static_cast<std::int32_t>(m_viewport.x), static_cast<std::int32_t>(m_viewport.y),
                  static_cast<std::uint32_t>(m_viewport.width), static_cast<std::uint32_t>(m_viewport.height)};
    setScissor(&vp);
    gl.Clear(mask);
    if (hadScissor)
        setScissor(&saved);
    else
        setScissor(nullptr);
    invalidateState();
}

void GlDevice::setFrameConstants(const FrameConstants& fc) {
    const detail::GpuFrameConstants g = detail::toGpu(fc);
    const auto [buf, offset] = ringAlloc(m_uniformRing, sizeof(g), static_cast<std::size_t>(m_uboAlign), nullptr);
    gl.BindBuffer(GL_COPY_WRITE_BUFFER, buf);
    gl.BufferSubData(GL_COPY_WRITE_BUFFER, static_cast<GLintptr>(offset), sizeof(g), &g);
    gl.BindBufferRange(GL_UNIFORM_BUFFER, kFrameBinding, buf, static_cast<GLintptr>(offset), sizeof(g));
}

void GlDevice::applyState(const PipelineState& s, const DrawCall& call, GLuint program) {
    const bool force = !m_stateValid;
    const PipelineState& o = m_state;
    if (force || s.blend != o.blend) {
        if (!s.blend.enable) {
            gl.Disable(GL_BLEND);
        } else {
            gl.Enable(GL_BLEND);
            gl.BlendFuncSeparate(toGl(s.blend.srcColor), toGl(s.blend.dstColor), toGl(s.blend.srcAlpha),
                                 toGl(s.blend.dstAlpha));
            gl.BlendEquationSeparate(toGl(s.blend.colorOp), toGl(s.blend.alphaOp));
        }
    }
    if (s.blend.enable && (force || !(call.blendConstant == m_blendConstant))) {
        gl.BlendColor(call.blendConstant.x, call.blendConstant.y, call.blendConstant.z, call.blendConstant.w);
        m_blendConstant = call.blendConstant;
    }
    if (force || s.cull != o.cull) {
        if (s.cull == CullMode::None) {
            gl.Disable(GL_CULL_FACE);
        } else {
            gl.Enable(GL_CULL_FACE);
            gl.CullFace(s.cull == CullMode::Back ? GL_BACK : GL_FRONT);
        }
    }
    if (force || s.frontFace != o.frontFace) {
        // The y flip of offscreen targets reverses the winding.
        const bool ccw = (s.frontFace == FrontFace::CounterClockwise) != m_passFlipped;
        gl.FrontFace(ccw ? GL_CCW : GL_CW);
    }
    if (force || s.fill != o.fill)
        gl.PolygonMode(GL_FRONT_AND_BACK, s.fill == FillMode::Wireframe ? GL_LINE
                                          : s.fill == FillMode::Point   ? GL_POINT
                                                                        : GL_FILL);
    const bool depthTest = m_passHasDepth && s.depthTest;
    if (force || depthTest != (m_passHasDepth && o.depthTest) || s.depthCompare != o.depthCompare) {
        if (depthTest) {
            gl.Enable(GL_DEPTH_TEST);
            gl.DepthFunc(toGl(s.depthCompare));
        } else {
            gl.Disable(GL_DEPTH_TEST);
        }
    }
    if (force || s.depthWrite != o.depthWrite)
        gl.DepthMask(s.depthWrite ? GL_TRUE : GL_FALSE);
    std::uint8_t mask = s.colorWriteMask;
    if (!m_passColorAlpha)
        mask &= static_cast<std::uint8_t>(~ColorWrite::A); // X8 targets keep alpha 1
    if (force || s.colorWriteMask != o.colorWriteMask)
        gl.ColorMask(mask & ColorWrite::R ? GL_TRUE : GL_FALSE, mask & ColorWrite::G ? GL_TRUE : GL_FALSE,
                     mask & ColorWrite::B ? GL_TRUE : GL_FALSE, mask & ColorWrite::A ? GL_TRUE : GL_FALSE);
    if (s.depthBias) {
        // The Xbox enables the offset for solid, wireframe and point fill.
        if (force || !o.depthBias) {
            gl.Enable(GL_POLYGON_OFFSET_FILL);
            gl.Enable(GL_POLYGON_OFFSET_LINE);
            gl.Enable(GL_POLYGON_OFFSET_POINT);
        }
        if (force || !o.depthBias || m_bias[0] != call.depthBias || m_bias[1] != call.depthBiasSlope) {
            gl.PolygonOffset(-call.depthBiasSlope, -call.depthBias);
            m_bias[0] = call.depthBias;
            m_bias[1] = call.depthBiasSlope;
        }
    } else if (force || o.depthBias) {
        gl.Disable(GL_POLYGON_OFFSET_FILL);
        gl.Disable(GL_POLYGON_OFFSET_LINE);
        gl.Disable(GL_POLYGON_OFFSET_POINT);
    }
    const bool stencil = m_passHasDepth && s.stencil.enable;
    if (force || stencil != (m_passHasDepth && o.stencil.enable) || (stencil && !(s.stencil == o.stencil))) {
        if (stencil) {
            gl.Enable(GL_STENCIL_TEST);
            const StencilFace& back = s.stencil.twoSided ? s.stencil.back : s.stencil.front;
            const StencilState& st = s.stencil;
            gl.StencilFuncSeparate(GL_FRONT, toGl(st.front.compare), st.reference, st.readMask);
            gl.StencilFuncSeparate(GL_BACK, toGl(back.compare), st.reference, st.readMask);
            gl.StencilOpSeparate(GL_FRONT, toGl(st.front.fail), toGl(st.front.depthFail), toGl(st.front.pass));
            gl.StencilOpSeparate(GL_BACK, toGl(back.fail), toGl(back.depthFail), toGl(back.pass));
            gl.StencilMaskSeparate(GL_FRONT_AND_BACK, st.writeMask);
        } else {
            gl.Disable(GL_STENCIL_TEST);
        }
    }
    if (force || program != m_currentProgram) {
        gl.UseProgram(program);
        m_currentProgram = program;
        ++m_stats.pipelineBinds;
    }
    m_state = s;
    m_stateValid = true;
}

void GlDevice::submit(const DrawCall& call) {
    if (call.count == 0 || m_pass == Pass::None || (m_pass == Pass::Target && !m_target.color && !m_target.depth))
        return;
    const GlBuffer* vb = m_buffers.get(call.vertices.buffer.id);
    if (!vb)
        return;
    const GlBuffer* ib = call.indices ? m_buffers.get(call.indices.buffer.id) : nullptr;
    if (call.indices && !ib)
        return;
    const GlShader* shader = nullptr;
    if (call.shader) {
        shader = m_shaders.get(call.shader.id);
        if (!shader)
            return;
    }
    const GLuint vbId = vb->id;
    const GLuint ibId = ib ? ib->id : 0;
    const PipelineState s = effectiveState(call.state);
    const GLuint program = shader ? shader->program
                           : s.vertexFormat == VertexFormat::Mesh ? m_progMesh
                                                                  : m_progOverlay;
    applyState(s, call, program);

    // Vertex input.
    const int vao = shader ? 2 : s.vertexFormat == VertexFormat::Mesh ? 0 : 1;
    const GLuint vaoId = vao == 2 ? m_vaoCustom : vao == 0 ? m_vaoMesh : m_vaoOverlay;
    if (m_currentVao != vaoId) {
        gl.BindVertexArray(vaoId);
        m_currentVao = vaoId;
    }
    VaoBinding& vs = m_vaoState[vao];
    const std::uint64_t layoutHash = shader ? call.layout.hash() : 0;
    if (vs.vb != vbId || vs.offset != call.vertices.offset || vs.layout != layoutHash) {
        gl.BindBuffer(GL_ARRAY_BUFFER, vbId);
        auto at = [&](std::size_t off) {
            return reinterpret_cast<const void*>(static_cast<std::uintptr_t>(call.vertices.offset + off));
        };
        if (vao == 2) {
            const auto stride = static_cast<GLsizei>(call.layout.stride);
            for (std::uint32_t sem = 0; sem < kVertexSemanticCount; ++sem) {
                const VertexAttribute* a = call.layout.find(static_cast<VertexSemantic>(sem));
                if (!a) {
                    // Missing elements read Direct3D's defaults.
                    gl.DisableVertexAttribArray(sem);
                    const auto& d = kVertexDefaults[sem];
                    gl.VertexAttrib4f(sem, d[0], d[1], d[2], d[3]);
                    continue;
                }
                gl.EnableVertexAttribArray(sem);
                switch (a->format) {
                case VertexAttribFormat::Float1:
                case VertexAttribFormat::Float2:
                case VertexAttribFormat::Float3:
                case VertexAttribFormat::Float4:
                    gl.VertexAttribPointer(sem, static_cast<GLint>(a->format) + 1, GL_FLOAT, GL_FALSE, stride,
                                           at(a->offset));
                    break;
                case VertexAttribFormat::D3DColor:
                    gl.VertexAttribPointer(sem, GL_BGRA, GL_UNSIGNED_BYTE, GL_TRUE, stride, at(a->offset));
                    break;
                case VertexAttribFormat::UByte4N:
                    gl.VertexAttribPointer(sem, 4, GL_UNSIGNED_BYTE, GL_TRUE, stride, at(a->offset));
                    break;
                }
            }
        } else if (vao == 0) {
            constexpr GLsizei stride = sizeof(Vertex3D);
            gl.VertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, at(offsetof(Vertex3D, position)));
            gl.VertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, at(offsetof(Vertex3D, normal)));
            gl.VertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, stride, at(offsetof(Vertex3D, color)));
            gl.VertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, stride, at(offsetof(Vertex3D, uv0)));
            gl.VertexAttribPointer(4, 2, GL_FLOAT, GL_FALSE, stride, at(offsetof(Vertex3D, uv1)));
        } else {
            constexpr GLsizei stride = sizeof(Vertex2D);
            gl.VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, stride, at(offsetof(Vertex2D, position)));
            gl.VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, at(offsetof(Vertex2D, uv)));
            gl.VertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, stride, at(offsetof(Vertex2D, color)));
        }
        vs.vb = vbId;
        vs.offset = call.vertices.offset;
        vs.layout = layoutHash;
    }
    if (ib && vs.ib != ibId) {
        gl.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibId);
        vs.ib = ibId;
    }

    // Textures.
    for (std::uint32_t unit = 0; unit < kMaxTextureStages; ++unit) {
        const TextureKind kind = shader ? shader->textures[unit] : (unit < 2 ? TextureKind::Tex2D : TextureKind::None);
        if (kind == TextureKind::None)
            continue;
        const TextureBinding& tb = call.textures[unit];
        const bool cube = kind == TextureKind::Cube;
        const GlTexture* t = m_textures.get(tb.texture.id);
        GLuint id = cube ? m_whiteCube : m_white;
        if (t && (t->type == TextureType::Cube) == cube)
            id = t->id;
        bindTexture(unit, cube ? GL_TEXTURE_CUBE_MAP : GL_TEXTURE_2D, id);
        const GLuint smp = sampler(tb.sampler);
        if (m_boundSampler[unit] != smp) {
            gl.BindSampler(unit, smp);
            m_boundSampler[unit] = smp;
        }
    }

    // Per-draw constants: the draw block, the fixed-function block, the
    // shader's own block.
    const detail::GpuDrawConstants dc = detail::toGpu(call.constants);
    const detail::GpuFixedBlock fixed =
        detail::toGpu(call.fixed, shader ? call.layout.semanticMask() : 0u, shader && call.layout.pretransformed,
                      m_viewport, m_passFlipped ? -1.0f : 1.0f, m_info.maxPointSize);
    const auto align = static_cast<std::size_t>(m_uboAlign);
    const std::size_t userBytes = shader ? std::min<std::size_t>(call.userConstants.size(), kMaxUserConstantBytes) : 0;
    const std::size_t userSize = shader ? std::max<std::size_t>(userBytes, static_cast<std::size_t>(shader->userBlockSize)) : 0;
    const std::size_t fixedOff = (sizeof(dc) + align - 1) / align * align;
    const std::size_t userOff = fixedOff + (sizeof(fixed) + align - 1) / align * align;
    std::vector<std::byte>& block = m_blockScratch;
    block.assign(userOff + userSize, std::byte{});
    std::memcpy(block.data(), &dc, sizeof(dc));
    std::memcpy(block.data() + fixedOff, &fixed, sizeof(fixed));
    if (userBytes)
        std::memcpy(block.data() + userOff, call.userConstants.data(), userBytes);
    const auto [ubuf, uoff] = ringAlloc(m_uniformRing, block.size(), align, nullptr);
    gl.BindBuffer(GL_COPY_WRITE_BUFFER, ubuf);
    gl.BufferSubData(GL_COPY_WRITE_BUFFER, static_cast<GLintptr>(uoff), static_cast<GLsizeiptr>(block.size()),
                     block.data());
    gl.BindBufferRange(GL_UNIFORM_BUFFER, kDrawBinding, ubuf, static_cast<GLintptr>(uoff), sizeof(dc));
    gl.BindBufferRange(GL_UNIFORM_BUFFER, kFixedBinding, ubuf, static_cast<GLintptr>(uoff + fixedOff), sizeof(fixed));
    if (userSize)
        gl.BindBufferRange(GL_UNIFORM_BUFFER, kUserBinding, ubuf, static_cast<GLintptr>(uoff + userOff),
                           static_cast<GLsizeiptr>(userSize));

    const GLenum mode = toGl(s.topology);
    if (ib) {
        const std::size_t isz = call.indexType == IndexType::U16 ? 2 : 4;
        const auto* ptr = reinterpret_cast<const void*>(
            static_cast<std::uintptr_t>(call.indices.offset + static_cast<std::size_t>(call.first) * isz));
        gl.DrawElementsBaseVertex(mode, static_cast<GLsizei>(call.count),
                                  call.indexType == IndexType::U16 ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT, ptr,
                                  call.baseVertex);
    } else {
        gl.DrawArrays(mode, static_cast<GLint>(call.first), static_cast<GLsizei>(call.count));
    }
    ++m_stats.drawCalls;
    m_stats.primitives += primitiveCount(call.state.topology, call.count);
}

} // namespace

std::unique_ptr<Device> createOpenGLDevice(const DeviceCreateInfo& info, std::string* error) {
    if (!info.window || info.window->api() != platform::GraphicsApi::OpenGL) {
        *error = "window was not created for OpenGL";
        return nullptr;
    }
    auto dev = std::make_unique<GlDevice>(*info.window);
    if (!dev->init(info, error))
        return nullptr;
    return dev;
}

} // namespace ma::render
