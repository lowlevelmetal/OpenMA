// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

// Render hardware interface (RHI) types.
//
// The RHI carries what MechAssault's Direct3D 8 (Xbox) usage needs, with the
// same results on the Vulkan and OpenGL backends: vertex layouts described
// like a D3D FVF (VertexLayout), the Xbox texture formats (TextureFormat),
// cube maps and mip chains, render targets and copies from the scene target,
// a D24S8 depth-stencil buffer with the full stencil state, the D3D blend
// factors and operations, colour write masks, cull and fill modes, depth
// bias (the Xbox ZBIAS mapping is DepthBias::fromXboxZBias), the D3D
// primitive types (quad lists are converted), and the parts of the fixed
// function that live in shaders (alpha test, table fog, point sizes and
// sprites, pre-transformed vertices: FixedState, implemented by
// shaders/prelude_common.glsl). Shaders are GLSL compiled at runtime
// (Device::createShader); the xgfx module generates them for the fixed
// function and translates the game's vertex programs. The baseline draw path
// from OpenMM2 (VertexFormat::Mesh/Overlay with the built-in mesh and overlay
// shaders, DrawConstants, the BlendMode presets) stays for OpenMA's own
// drawing (UI, ImGui, rendertest).
//
// Conventions shared by both backends:
//   * Matrices are ma::Mat44 (row-major, row vectors, p' = p * M), as D3D.
//   * Clip space is Direct3D's: x right, y up, depth 0 (near) .. 1 (far).
//     Use Mat44::perspectiveFovLH / orthoOffCenterLH.
//   * A draw says which winding is front (PipelineState::frontFace). The
//     RHI's default is CounterClockwise; Direct3D's is clockwise, so draws
//     made the original's way set FrontFace::Clockwise (as rendertest does),
//     or use d3dCull().
//   * Pixel/viewport coordinates have their origin at the top-left, in every
//     target. Render targets and the scene target are stored top row first
//     on both backends (OpenGL renders offscreen targets upside down to get
//     there), so a texture rendered or copied into is sampled with the same
//     coordinates as one uploaded from memory.
//   * Texture data is uploaded top row first; uv (0,0) is the top-left texel.
//   * Colours are 8-bit gamma-space values and blending happens in gamma
//     space, like the Xbox frame buffer (no sRGB conversion anywhere).

#include "core/Math.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ma::render {

enum class Backend { Auto, Vulkan, OpenGL };
const char* backendName(Backend b);

// Opaque resource handles. 0 is the null handle.
struct TextureHandle {
    std::uint32_t id = 0;
    explicit operator bool() const { return id != 0; }
    bool operator==(const TextureHandle&) const = default;
};
struct BufferHandle {
    std::uint32_t id = 0;
    explicit operator bool() const { return id != 0; }
    bool operator==(const BufferHandle&) const = default;
};
struct ShaderHandle {
    std::uint32_t id = 0;
    explicit operator bool() const { return id != 0; }
    bool operator==(const ShaderHandle&) const = default;
};

struct Extent2D {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    bool operator==(const Extent2D&) const = default;
};

struct Rect {
    std::int32_t x = 0, y = 0;
    std::uint32_t width = 0, height = 0;
    bool operator==(const Rect&) const = default;
};

struct Viewport {
    float x = 0, y = 0, width = 0, height = 0;
    float minDepth = 0.0f, maxDepth = 1.0f;
    bool operator==(const Viewport&) const = default;
};

// CPU-side RGBA8 image (top row first, tightly packed).
struct Image {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<std::uint8_t> pixels; // width * height * 4
};

// --- Textures ---------------------------------------------------------------

// Pixel formats. Names and memory layouts are Direct3D's (little-endian
// dwords/words, high bits first in the name): A8R8G8B8 is the bytes B, G, R,
// A. Sampling returns what Direct3D returns: the X formats' alpha and
// R5G6B5's read 1, L8 is (L, L, L, 1), A8L8 is (L, L, L, A), A8 is
// (1, 1, 1, A) (inferred: the NV2A's A8 format; no retail texture uses it).
// See TextureFormats.h for sizes and the CPU conversions.
enum class TextureFormat : std::uint8_t {
    RGBA8,    // bytes R, G, B, A (OpenMA's own images)
    A8R8G8B8, // D3DFMT_A8R8G8B8
    X8R8G8B8, // D3DFMT_X8R8G8B8: alpha reads 1
    R5G6B5,
    X1R5G5B5, // alpha reads 1
    A1R5G5B5,
    A4R4G4B4,
    L8,
    A8,
    A8L8,
    DXT1,  // BC1, with D3D's 1-bit alpha (colour0 <= colour1 blocks)
    DXT3,  // BC2 (also D3D's premultiplied DXT2)
    DXT5,  // BC3 (also DXT4)
    P8,    // 8-bit palette indices, expanded to A8R8G8B8 on upload (TextureData::palette)
    D24S8, // depth-stencil (TextureUsage::DepthStencil); samples as depth in R
};
inline constexpr std::uint32_t kTextureFormatCount = 15;

enum class TextureType : std::uint8_t { Tex2D, Cube };

namespace TextureUsage {
inline constexpr std::uint8_t Sampled = 1u << 0;
// A colour target of beginRenderTarget(): RGBA8, A8R8G8B8, X8R8G8B8 or
// R5G6B5. A target without alpha keeps alpha 1 (writes to it are masked).
inline constexpr std::uint8_t RenderTarget = 1u << 1;
inline constexpr std::uint8_t DepthStencil = 1u << 2; // the depth target of a pass (format D24S8)
} // namespace TextureUsage

struct TextureDesc {
    std::uint32_t width = 1;
    std::uint32_t height = 1; // cube maps are square (width == height)
    std::uint32_t mipLevels = 1;
    TextureFormat format = TextureFormat::RGBA8;
    TextureType type = TextureType::Tex2D;
    std::uint8_t usage = TextureUsage::Sampled;
    std::string debugName;
};

// Pixel data for one mip level of one face (tightly packed rows unless
// rowPitch is set). For block-compressed formats a "row" is a row of 4x4
// blocks. For cube maps createTexture() takes faces x levels entries,
// face-major (+X, -X, +Y, -Y, +Z, -Z, as D3DCUBEMAP_FACES), each face's
// levels in order.
struct TextureData {
    const void* data = nullptr;
    std::uint32_t rowPitch = 0;              // bytes; 0 = tightly packed
    const std::uint32_t* palette = nullptr;  // P8: 256 D3DCOLOR (0xAARRGGBB) entries
};

// The baseline filter presets; Filter::Custom uses SamplerDesc's
// D3D-style magFilter/minFilter/mipFilter instead.
enum class Filter : std::uint8_t {
    Point,     // nearest, no mip filtering
    Bilinear,  // linear, nearest mip
    Trilinear, // linear, linear mip; uses the global anisotropy setting
    Custom,
};

// D3DTEXTUREFILTERTYPE (D3DTSS_MAGFILTER/MINFILTER/MIPFILTER).
enum class TexFilter : std::uint8_t { None, Point, Linear, Anisotropic };

// D3DTEXTUREADDRESS WRAP, CLAMP (to the edge texel), MIRROR and BORDER
// (SamplerDesc::border; the colours both APIs offer without extensions).
// The game uses WRAP, MIRROR and CLAMP (render.md 7, MA 0x0003ffe0).
enum class AddressMode : std::uint8_t { Wrap, Clamp, Mirror, Border };
enum class BorderColor : std::uint8_t { TransparentBlack, OpaqueBlack, OpaqueWhite };

struct SamplerDesc {
    Filter filter = Filter::Trilinear;
    AddressMode addressU = AddressMode::Wrap;
    AddressMode addressV = AddressMode::Wrap;
    AddressMode addressW = AddressMode::Wrap; // cube maps
    // Filter::Custom only. mipFilter None samples level 0 only (D3D's
    // MIPFILTER NONE); Anisotropic as the min or mag filter turns on
    // anisotropic filtering with maxAnisotropy (0 = the display setting).
    TexFilter magFilter = TexFilter::Linear;
    TexFilter minFilter = TexFilter::Linear;
    TexFilter mipFilter = TexFilter::Linear;
    std::uint8_t maxAnisotropy = 0;
    float mipLodBias = 0.0f; // D3DTSS_MIPMAPLODBIAS
    BorderColor border = BorderColor::TransparentBlack;

    bool operator==(const SamplerDesc&) const = default;
    std::uint64_t key() const;
};

struct TextureBinding {
    TextureHandle texture; // null = white (a white cube for cube stages)
    SamplerDesc sampler;
};

inline constexpr std::uint32_t kMaxTextureStages = 4; // the Xbox's four texture stages

// --- Buffers ----------------------------------------------------------------

enum class BufferKind : std::uint8_t { Vertex, Index };

// A range inside a buffer. For transient data, `buffer` refers to an
// internal per-frame ring buffer and the slice is valid for the current frame.
struct BufferSlice {
    BufferHandle buffer;
    std::uint32_t offset = 0; // bytes
    explicit operator bool() const { return static_cast<bool>(buffer); }
};

enum class IndexType : std::uint8_t { U16, U32 };

// --- Vertex formats ---------------------------------------------------------

// The baseline vertex formats, drawn with the built-in shaders.
enum class VertexFormat : std::uint8_t {
    Mesh,    // Vertex3D: OpenMA's 3D drawing
    Overlay, // Vertex2D: UI, HUD, ImGui (layout identical to ImDrawVert)
};

struct Vertex3D {
    float position[3];
    float normal[3];
    std::uint32_t color; // RGBA8, R in the lowest byte (0xAABBGGRR)
    float uv0[2];
    float uv1[2];
};
static_assert(sizeof(Vertex3D) == 44);

struct Vertex2D {
    float position[2]; // output pixels (overlay pass) or any space mapped by FrameConstants::proj
    float uv[2];
    std::uint32_t color; // RGBA8
};
static_assert(sizeof(Vertex2D) == 20);

constexpr std::uint32_t packColor(std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a = 255) {
    return static_cast<std::uint32_t>(r) | (static_cast<std::uint32_t>(g) << 8) | (static_cast<std::uint32_t>(b) << 16) |
           (static_cast<std::uint32_t>(a) << 24);
}
constexpr std::uint32_t packColor(const Vec4& c) {
    auto u8 = [](float v) { return static_cast<std::uint8_t>(clampf(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
    return packColor(u8(c.x), u8(c.y), u8(c.z), u8(c.w));
}
// A Direct3D D3DCOLOR (0xAARRGGBB; in memory the bytes B, G, R, A).
constexpr std::uint32_t d3dColor(std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a = 255) {
    return (static_cast<std::uint32_t>(a) << 24) | (static_cast<std::uint32_t>(r) << 16) |
           (static_cast<std::uint32_t>(g) << 8) | static_cast<std::uint32_t>(b);
}

// Vertex attributes of a shader-drawn vertex (DrawCall::shader). Each
// semantic has a fixed shader input location (its value; MA_LOC_* in
// shaders/prelude_common.glsl), so any layout works with any shader:
// attributes missing from a layout read D3D's defaults (kVertexDefaults).
enum class VertexSemantic : std::uint8_t {
    Position,    // XYZ (w = 1) or XYZRHW (VertexLayout::pretransformed)
    BlendWeight, // D3DFVF_XYZB1..4
    Normal,
    PointSize, // D3DFVF_PSIZE
    Diffuse,
    Specular,
    TexCoord0,
    TexCoord1,
    TexCoord2,
    TexCoord3,
};
inline constexpr std::uint32_t kVertexSemanticCount = 10;

// What a shader reads for a semantic the vertex does not have: position
// (0, 0, 0, 1), blend weights and normal 0, point size 1 (the shader uses
// FixedState's point size instead, see ma_inPointSize()), diffuse white,
// specular (0, 0, 0, 0), texture coordinates (0, 0, 0, 1).
inline constexpr std::array<std::array<float, 4>, kVertexSemanticCount> kVertexDefaults = {{
    {0, 0, 0, 1},
    {0, 0, 0, 0},
    {0, 0, 0, 0},
    {1, 0, 0, 1},
    {1, 1, 1, 1},
    {0, 0, 0, 0},
    {0, 0, 0, 1},
    {0, 0, 0, 1},
    {0, 0, 0, 1},
    {0, 0, 0, 1},
}};

enum class VertexAttribFormat : std::uint8_t {
    Float1,
    Float2,
    Float3,
    Float4,
    D3DColor, // 4 bytes B, G, R, A (D3DCOLOR), read as normalised (r, g, b, a)
    UByte4N,  // 4 bytes R, G, B, A, normalised (packColor)
};
std::uint32_t attribSize(VertexAttribFormat format);

struct VertexAttribute {
    VertexSemantic semantic = VertexSemantic::Position;
    VertexAttribFormat format = VertexAttribFormat::Float3;
    std::uint16_t offset = 0;
    bool operator==(const VertexAttribute&) const = default;
};

// D3D8 flexible vertex format bits (d3d8types.h; the Xbox uses the same).
namespace Fvf {
inline constexpr std::uint32_t PositionMask = 0x00E;
inline constexpr std::uint32_t XYZ = 0x002;
inline constexpr std::uint32_t XYZRHW = 0x004;
inline constexpr std::uint32_t XYZB1 = 0x006;
inline constexpr std::uint32_t XYZB2 = 0x008;
inline constexpr std::uint32_t XYZB3 = 0x00A;
inline constexpr std::uint32_t XYZB4 = 0x00C;
inline constexpr std::uint32_t Normal = 0x010;
inline constexpr std::uint32_t PSize = 0x020;
inline constexpr std::uint32_t Diffuse = 0x040;
inline constexpr std::uint32_t Specular = 0x080;
inline constexpr std::uint32_t TexCountMask = 0xF00;
inline constexpr std::uint32_t TexCountShift = 8;
// D3DFVF_TEXn.
constexpr std::uint32_t texCount(std::uint32_t n) { return n << TexCountShift; }
// D3DFVF_TEXCOORDSIZEn(set): 2 bits per set from bit 16: 0 = 2 floats,
// 1 = 3, 2 = 4, 3 = 1.
constexpr std::uint32_t texCoordSize(std::uint32_t set, std::uint32_t floats) {
    const std::uint32_t code = floats == 1 ? 3u : floats == 3 ? 1u : floats == 4 ? 2u : 0u;
    return code << (16 + set * 2);
}
} // namespace Fvf

// A vertex buffer layout: one interleaved stream.
struct VertexLayout {
    std::array<VertexAttribute, kVertexSemanticCount> attributes{};
    std::uint8_t count = 0;
    std::uint16_t stride = 0;
    // The position is XYZRHW: pixels of FixedState::rhwViewport, z in 0..1,
    // and 1/w (D3DFVF_XYZRHW).
    bool pretransformed = false;

    // Appends an attribute at the current end of the vertex (stride grows).
    VertexLayout& add(VertexSemantic semantic, VertexAttribFormat format);
    const VertexAttribute* find(VertexSemantic semantic) const;
    std::uint32_t semanticMask() const; // bit n = VertexSemantic n present
    std::uint64_t hash() const;

    // The layout of a D3D8 FVF code: attributes in D3D's order (position,
    // blend weights, normal, point size, diffuse, specular, texture
    // coordinate sets), sized as the FVF says. nullopt for codes the RHI
    // cannot draw (no position, XYZB5, more than 4 texture coordinate sets).
    static std::optional<VertexLayout> fromFvf(std::uint32_t fvf);

    bool operator==(const VertexLayout& o) const;
};

// --- Pipeline state -------------------------------------------------------

enum class CullMode : std::uint8_t { None, Back, Front };
enum class FrontFace : std::uint8_t { CounterClockwise, Clockwise };
enum class FillMode : std::uint8_t { Solid, Wireframe, Point }; // D3DFILLMODE
// D3DCMPFUNC order (D3DCMP_NEVER = 1 .. ALWAYS = 8; the Xbox's 0x200..0x207).
enum class CompareOp : std::uint8_t { Never, Less, Equal, LessEqual, Greater, NotEqual, GreaterEqual, Always };
// QuadList (the Xbox's D3DPT_QUADLIST) is drawn as two triangles per quad,
// (0, 1, 2) and (0, 2, 3) (inferred split; the NV2A rasterises quads itself).
enum class Topology : std::uint8_t { TriangleList, TriangleStrip, TriangleFan, LineList, LineStrip, PointList, QuadList };

// D3DBLEND. The Constant* factors use DrawCall::blendConstant (the Xbox's
// D3DRS_BLENDCOLOR).
enum class BlendFactor : std::uint8_t {
    Zero,
    One,
    SrcColor,
    InvSrcColor,
    SrcAlpha,
    InvSrcAlpha,
    DestAlpha,
    InvDestAlpha,
    DestColor,
    InvDestColor,
    SrcAlphaSat,
    ConstantColor,
    InvConstantColor,
    ConstantAlpha,
    InvConstantAlpha,
};
// D3DBLENDOP: ADD, SUBTRACT (src - dst), REVSUBTRACT (dst - src), MIN, MAX
// (MIN and MAX ignore the factors, in Direct3D as in both APIs).
enum class BlendOp : std::uint8_t { Add, Subtract, RevSubtract, Min, Max };

// The baseline blend presets (converted to a BlendState).
enum class BlendMode : std::uint8_t {
    Opaque,        // no blending
    Alpha,         // src*a + dst*(1-a)
    Additive,      // src*a + dst
    Modulate,      // src * dst (multiplicative, e.g. shadows/lightmaps)
    Premultiplied, // src + dst*(1-a)
    Add,           // src + dst (Direct3D ONE/ONE)
};

struct BlendState {
    bool enable = false;
    BlendFactor srcColor = BlendFactor::One;
    BlendFactor dstColor = BlendFactor::Zero;
    BlendOp colorOp = BlendOp::Add;
    // Direct3D 8 blends alpha with the colour factors and operation
    // (BlendState::d3d); OpenMA's presets set alpha separately.
    BlendFactor srcAlpha = BlendFactor::One;
    BlendFactor dstAlpha = BlendFactor::Zero;
    BlendOp alphaOp = BlendOp::Add;

    constexpr BlendState() = default;
    constexpr BlendState(BlendMode preset); // NOLINT(google-explicit-constructor): presets convert
    // D3DRS_SRCBLEND/DESTBLEND/BLENDOP, used for colour and alpha alike.
    static constexpr BlendState d3d(BlendFactor src, BlendFactor dst, BlendOp op = BlendOp::Add) {
        BlendState b;
        b.enable = true;
        b.srcColor = b.srcAlpha = src;
        b.dstColor = b.dstAlpha = dst;
        b.colorOp = b.alphaOp = op;
        return b;
    }
    bool operator==(const BlendState&) const = default;
};

constexpr BlendState::BlendState(BlendMode preset) {
    using F = BlendFactor;
    // Colour source, colour destination, alpha source, alpha destination.
    F f[4] = {F::One, F::Zero, F::One, F::Zero};
    switch (preset) {
    case BlendMode::Opaque: return;
    case BlendMode::Alpha: f[0] = F::SrcAlpha, f[1] = F::InvSrcAlpha, f[2] = F::One, f[3] = F::InvSrcAlpha; break;
    case BlendMode::Additive: f[0] = F::SrcAlpha, f[1] = F::One, f[2] = F::Zero, f[3] = F::One; break;
    case BlendMode::Modulate: f[0] = F::DestColor, f[1] = F::Zero, f[2] = F::Zero, f[3] = F::One; break;
    case BlendMode::Premultiplied: f[0] = F::One, f[1] = F::InvSrcAlpha, f[2] = F::One, f[3] = F::InvSrcAlpha; break;
    case BlendMode::Add: f[0] = F::One, f[1] = F::One, f[2] = F::Zero, f[3] = F::One; break;
    }
    enable = true;
    srcColor = f[0];
    dstColor = f[1];
    srcAlpha = f[2];
    dstAlpha = f[3];
}

// D3DCOLORWRITEENABLE bits.
namespace ColorWrite {
inline constexpr std::uint8_t R = 1u << 0;
inline constexpr std::uint8_t G = 1u << 1;
inline constexpr std::uint8_t B = 1u << 2;
inline constexpr std::uint8_t A = 1u << 3;
inline constexpr std::uint8_t All = R | G | B | A;
} // namespace ColorWrite

// D3DSTENCILOP. IncrementWrap/DecrementWrap are D3D8's INCR/DECR (the
// Xbox's 0x8507/0x8508, which the game uses), IncrementClamp/DecrementClamp
// INCRSAT/DECRSAT.
enum class StencilOp : std::uint8_t {
    Keep,
    Zero,
    Replace,
    IncrementClamp,
    DecrementClamp,
    Invert,
    IncrementWrap,
    DecrementWrap,
};

struct StencilFace {
    StencilOp fail = StencilOp::Keep;      // D3DRS_STENCILFAIL
    StencilOp depthFail = StencilOp::Keep; // D3DRS_STENCILZFAIL
    StencilOp pass = StencilOp::Keep;      // D3DRS_STENCILPASS
    CompareOp compare = CompareOp::Always; // D3DRS_STENCILFUNC: (reference & readMask) FUNC (stencil & readMask)
    bool operator==(const StencilFace&) const = default;
};

// The stencil test. Without twoSided, `front` applies to every face; with
// it, `back` applies to back faces (Direct3D 9 style two-sided stencil,
// where front is the PipelineState::frontFace winding). The two-pass shadow
// volume style the game uses (MA 0x0004f1e0: one draw culling CW with INCR,
// one culling CCW with DECR) is two single-sided draws.
struct StencilState {
    bool enable = false;
    bool twoSided = false;
    StencilFace front;
    StencilFace back;
    std::uint8_t reference = 0;    // D3DRS_STENCILREF
    std::uint8_t readMask = 0xFF;  // D3DRS_STENCILMASK
    std::uint8_t writeMask = 0xFF; // D3DRS_STENCILWRITEMASK
    bool operator==(const StencilState&) const = default;
};

// A PipelineState's pipeline-relevant bits.
struct PipelineKey {
    std::uint64_t state = 0;
    std::uint64_t stencil = 0;
    bool operator==(const PipelineKey&) const = default;
};

// Fixed-function state that maps to a pipeline object on Vulkan.
struct PipelineState {
    VertexFormat vertexFormat = VertexFormat::Mesh; // built-in shaders only
    Topology topology = Topology::TriangleList;
    BlendState blend = BlendMode::Opaque;
    std::uint8_t colorWriteMask = ColorWrite::All;
    CullMode cull = CullMode::Back;
    FrontFace frontFace = FrontFace::CounterClockwise;
    FillMode fill = FillMode::Solid;
    bool depthTest = true;
    bool depthWrite = true;
    CompareOp depthCompare = CompareOp::LessEqual;
    bool depthBias = false; // uses DrawCall::depthBias (decals, shadows; DepthBias::fromXboxZBias)
    StencilState stencil;

    bool operator==(const PipelineState&) const = default;
    // The pipeline-relevant bits: everything but the stencil reference and
    // masks (dynamic state on Vulkan).
    PipelineKey key() const;
};

// D3DRS_CULLMODE: NONE, CW (cull clockwise faces), CCW (cull
// counter-clockwise faces, D3D's default).
enum class D3DCull : std::uint8_t { None, CW, CCW };
// Sets cull and frontFace so that `cull` culls the faces Direct3D would
// (front faces are clockwise, as Direct3D's).
void d3dCull(PipelineState& state, D3DCull cull);

// Depth bias in the RHI's units: `constant` steps of the depth buffer's
// smallest resolvable difference plus `slope` times the polygon's depth
// slope; positive values pull geometry towards the viewer.
struct DepthBias {
    float constant = 0.0f;
    float slope = 0.0f;
    // The Xbox's D3DRS_ZBIAS (the game sets 0, 2, 16, 75 and 100 through
    // MA 0x00034390 Renderer::SetZBias). The XDK's render-state handler
    // (Xbox D3D library, 0x00267440, replaced) converts the value to float
    // and sets POLYGONOFFSETZSLOPESCALE = -0.25 * zbias and
    // POLYGONOFFSETZOFFSET = -zbias, with the solid, wireframe and point
    // offsets enabled when zbias is non-zero. The NV2A's offset unit is
    // taken to be one step of the 24-bit depth buffer (inferred, as
    // OpenGL's polygon offset); the sign is the RHI's (towards the viewer).
    static DepthBias fromXboxZBias(float zbias) { return {zbias, 0.25f * zbias}; }
};

// --- Fixed function implemented in shaders -------------------------------------

// D3DRS_FOGTABLEMODE: per-pixel fog from the eye-space depth: Linear
// f = (end - d) / (end - start), Exp f = 1 / e^(d * density),
// Exp2 f = 1 / e^((d * density)^2), clamped to 0..1; colour =
// lerp(fogColor, colour, f) on RGB, alpha kept (ma_applyFog). The game uses
// LINEAR in world units (MA 0x000342f0 Renderer::ApplyFog).
enum class FogMode : std::uint8_t { None, Linear, Exp, Exp2 };

struct FogState {
    FogMode mode = FogMode::None;
    Vec3 color{0.5f, 0.5f, 0.5f}; // D3DRS_FOGCOLOR
    float start = 0.0f;           // D3DRS_FOGSTART
    float end = 1.0f;             // D3DRS_FOGEND
    float density = 1.0f;         // D3DRS_FOGDENSITY
};

// D3DRS_ALPHATESTENABLE/ALPHAFUNC/ALPHAREF. The shader compares the
// fragment's alpha quantised to 8 bits with `reference` (0..255): passes
// when alpha FUNC reference (inferred: the NV2A's 8-bit alpha test; the
// game's default is GREATER 0xe0, MA 0x00034200).
struct AlphaTestState {
    bool enable = false;
    CompareOp compare = CompareOp::Always;
    std::uint8_t reference = 0;
};

// Direct3D's point state (D3DRS_POINTSIZE, _MIN, _MAX, POINTSCALEENABLE,
// POINTSCALE_A/B/C, POINTSPRITEENABLE). Sizes are pixels of
// FixedState::rhwViewport (the original's back buffer) and are scaled to
// the target's pixels in the shader (ma_pointSizePixels).
//
// The game's particles (MA 0x002112f0 mgFX::ParticleEmitter::RenderSprites)
// are drawn by MA 0x00041f30 (unnamed; the point-list draw) as point lists
// with POINTSPRITEENABLE and POINTSCALEENABLE on and LIGHTING off, through
// the vertex program embedded at 0x00345cb0 (bound by the code at
// 0x00041ee1), which writes oPts = size * c4.x / w, c4 = (back buffer
// height, 0, 0, 1) set by 0x00041f30 from the display settings: the size
// is a world-space size projected to back-buffer pixels, so sprites scale
// with distance and keep their size relative to the screen at any
// resolution. A vertex program's oPts is used as given (POINTSCALEENABLE
// only applies to the fixed function; inferred, NV2A), so programs pass it
// to ma_pointSizePixels(); xgfx holds it, and maxSize, to the NV2A's
// largest point (63.875 back-buffer pixels, xgfx::kMaxPointSize) first.
// The fixed-function size with scaleEnable is
// rhwViewport.height * size * sqrt(1 / (A + B*d + C*d^2)), d the eye
// distance (ma_pointSize), as Direct3D 8 defines it. spriteEnable replaces
// the texture coordinates with (0,0)..(1,1) across the point, (0,0) at its
// top-left (ma_spriteCoord).
struct PointState {
    float size = 1.0f;
    float minSize = 1.0f;
    float maxSize = 64.0f;
    bool scaleEnable = false;
    float scaleA = 1.0f;
    float scaleB = 0.0f;
    float scaleC = 0.0f;
    bool spriteEnable = false;
};

// Per-draw fixed-function state that shaders implement (shader-drawn
// draws; the built-in shaders ignore it).
struct FixedState {
    AlphaTestState alphaTest;
    FogState fog;
    PointState point;
    // The rectangle XYZRHW positions and point sizes are measured in (the
    // D3D viewport in the original's screen pixels, e.g. 0, 0, 640, 480);
    // width 0 = the current viewport in target pixels.
    Viewport rhwViewport{};
    // Added to every vertex's screen position, in rhwViewport pixels (the
    // Xbox's SetScreenSpaceOffset; 0 by default, xgfx gives every draw the
    // D3D library's 0.53125, xgfx::kScreenSpaceOffsetBias).
    Vec2 screenOffset{0, 0};
    // n > 0: after the offset, every vertex's screen position (rhwViewport
    // pixels, the viewport's origin included) is cut towards zero to a
    // multiple of 1/n, and where the target is scaled a pre-transformed
    // position on a rhwViewport pixel centre moves to the pixel's top-left
    // corner (ma_finishPosition). 0 = off; xgfx gives every draw the NV2A's
    // 16 (xgfx::kSubpixelGrid).
    float subpixelGrid = 0.0f;
};

// --- Shader constants -------------------------------------------------------

struct DirectionalLight {
    Vec3 direction{0, -1, 0}; // direction the light travels (D3D convention)
    Vec3 color{0, 0, 0};
};

// Set per view/pass with Device::setFrameConstants(). The fog here is the
// baseline mesh shader's (vertex fog); shader-drawn draws use FixedState.
struct FrameConstants {
    Mat44 view;
    Mat44 proj;
    Vec3 cameraPosition;
    FogMode fogMode = FogMode::None;
    Vec3 fogColor{0.5f, 0.5f, 0.5f};
    float fogStart = 0.0f;
    float fogEnd = 1000.0f;
    float fogDensity = 0.0f;
    Vec3 ambient{0.3f, 0.3f, 0.3f};
    std::array<DirectionalLight, 3> lights{};
};

// Per-draw feature switches of the built-in mesh shader (DrawConstants::flags).
namespace DrawFlag {
inline constexpr std::uint32_t Texture0 = 1u << 0;       // sample stage 0 (uv0)
inline constexpr std::uint32_t Texture1 = 1u << 1;       // sample stage 1 (uv1, or env map)
inline constexpr std::uint32_t AlphaTest = 1u << 2;      // discard if alpha < alphaRef
inline constexpr std::uint32_t Fog = 1u << 3;            // apply frame fog
inline constexpr std::uint32_t Lighting = 1u << 4;       // vertex lighting with frame lights
inline constexpr std::uint32_t VertexColor = 1u << 5;    // multiply by vertex colour
inline constexpr std::uint32_t EnvMap1 = 1u << 6;        // stage 1 uses sphere-map coords from the normal
inline constexpr std::uint32_t Tex1Add = 1u << 7;        // stage 1 combine: add (default: modulate)
inline constexpr std::uint32_t Tex1Modulate2x = 1u << 8; // stage 1 combine: modulate * 2
inline constexpr std::uint32_t Tex1Blend = 1u << 9;      // stage 1 combine: lerp by stage-1 alpha
} // namespace DrawFlag

// Push constants (Vulkan) / a uniform block (OpenGL), available to every
// shader as `draw` (DRAW_BLOCK).
struct DrawConstants {
    Mat44 world;
    Vec4 color{1, 1, 1, 1}; // material colour, multiplied in
    float alphaRef = 0.5f;
    std::uint32_t flags = DrawFlag::Texture0 | DrawFlag::VertexColor;
    Vec4 emissive{0, 0, 0, 0}; // added to lit colours (DrawFlag::Lighting)
};

// --- Shaders ----------------------------------------------------------------

enum class TextureKind : std::uint8_t { None, Tex2D, Cube };

// The largest user constant block a shader may declare (USER_BLOCK, std140):
// room for the Xbox's 192 vertex shader constants (3072 bytes) and the rest
// of a stage program's state.
inline constexpr std::uint32_t kMaxUserConstantBytes = 4096;

// A shader program compiled at runtime from GLSL: the vertex and fragment
// stage bodies without a #version line, written against the RHI prelude
// (shaders/prelude_common.glsl: IN/OUT, FRAME_BLOCK, DRAW_BLOCK, USER_BLOCK,
// the maFixed block, the ma_* helpers and the vertex inputs maIn*). Varyings
// are matched by name. Texture stage n is `maTex<n>`, a sampler2D or
// samplerCube as `textures` says (fragment stage). A vertex shader drawn as
// points (PointList or FillMode::Point) writes gl_PointSize. gl_FragCoord
// and the screen-space derivatives run down the image in the scene and
// render target passes on both backends; in the overlay pass OpenGL's run
// up. Vulkan compiles to SPIR-V with glslang, OpenGL compiles GLSL 3.30;
// identical descriptions share one compiled program.
struct ShaderDesc {
    std::string vertexSource;
    std::string fragmentSource;
    std::array<TextureKind, kMaxTextureStages> textures{TextureKind::Tex2D, TextureKind::Tex2D, TextureKind::Tex2D,
                                                        TextureKind::Tex2D};
    std::string debugName;
};

// --- Draw calls ---------------------------------------------------------------

struct DrawCall {
    PipelineState state;
    // Null: the built-in shader of state.vertexFormat. Otherwise the shader,
    // and `layout` describes the vertices.
    ShaderHandle shader;
    VertexLayout layout;
    BufferSlice vertices;
    BufferSlice indices; // null = non-indexed
    IndexType indexType = IndexType::U16;
    std::uint32_t count = 0;     // indices (indexed) or vertices
    std::uint32_t first = 0;     // first index or first vertex
    std::int32_t baseVertex = 0; // added to indices (indexed only)
    std::array<TextureBinding, kMaxTextureStages> textures{};
    DrawConstants constants;
    FixedState fixed;
    // The shader's USER_BLOCK contents (at most kMaxUserConstantBytes,
    // std140), copied at draw time.
    std::span<const std::byte> userConstants;
    // Pulls geometry towards the viewer (decals); needs state.depthBias.
    // `depthBias` is in steps of the depth buffer's resolution,
    // `depthBiasSlope` scales with the polygon's depth slope (DepthBias).
    float depthBias = 0.0f;
    float depthBiasSlope = 0.0f;
    Vec4 blendConstant{0, 0, 0, 0}; // BlendFactor::Constant*
};

// What a clear or a pass start writes. A pass begun with nothing to clear
// keeps the target's contents.
struct ClearValues {
    Vec4 color{0, 0, 0, 1};
    float depth = 1.0f;
    std::uint8_t stencil = 0;
    bool clearColor = true;
    bool clearDepth = true;
    bool clearStencil = true;
};

// A render target pass: a colour texture level (or cube face) made with
// TextureUsage::RenderTarget and/or a depth texture (D24S8,
// TextureUsage::DepthStencil). With both, they must be the same size.
struct RenderTargetDesc {
    TextureHandle color;
    std::uint32_t colorMip = 0;
    std::uint32_t colorFace = 0;
    TextureHandle depth;
};

// --- Device information -----------------------------------------------------

struct DeviceInfo {
    Backend backend = Backend::Auto;
    std::string apiVersion; // "Vulkan 1.3.290" / "OpenGL 4.6 (Core Profile) Mesa ..."
    std::string deviceName; // GPU name
    std::string driverInfo;
    float maxAnisotropy = 1.0f;
    std::vector<std::uint32_t> msaaSamples; // supported sample counts, e.g. {1,2,4,8}
    std::uint32_t maxTextureSize = 0;
    bool nativeBlockCompression = false; // DXT uploaded as BCn (else decoded on the CPU)
    float maxPointSize = 1.0f;
    bool fillModes = false;          // wireframe and point fill supported
    std::string depthStencilFormat; // e.g. "D24S8", "D32FS8"
};

} // namespace ma::render
