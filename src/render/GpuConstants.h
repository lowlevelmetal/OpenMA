// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

// std140 mirrors of the shader constant blocks (FRAME_BLOCK and DRAW_BLOCK
// in shaders/*.vert/.frag, FIXED_BLOCK in shaders/prelude_common.glsl).
// Shared by the Vulkan and OpenGL backends.

#include "render/Types.h"

#include <cstring>

namespace ma::render::detail {

struct alignas(16) GpuFrameConstants {
    float view[16];
    float proj[16];
    float viewProj[16];
    float cameraPos[4];
    float fogColor[4];
    float fogParams[4]; // start, end, density, mode
    float ambient[4];
    float lightDir[3][4];
    float lightColor[3][4];
};
static_assert(sizeof(GpuFrameConstants) == 3 * 64 + 4 * 16 + 6 * 16);

// Push constants on Vulkan, a uniform block on OpenGL. The push constant
// range is 128 bytes, the minimum every Vulkan device offers.
struct alignas(16) GpuDrawConstants {
    float world[16];
    float color[4];
    float alphaRef;
    std::uint32_t flags;
    float pad[2];
    float emissive[4];
};
static_assert(sizeof(GpuDrawConstants) <= 128);
inline constexpr std::uint32_t kPushConstantBytes = 128;

// Matrices are stored row-major exactly as Mat44 holds them. GLSL reads them
// column-major, i.e. transposed, so `M * v` in a shader equals the engine's
// row-vector `v * M`.
inline void storeMatrix(float* dst, const Mat44& m) {
    std::memcpy(dst, m.m, sizeof(float) * 16);
}

inline GpuFrameConstants toGpu(const FrameConstants& fc) {
    GpuFrameConstants g{};
    storeMatrix(g.view, fc.view);
    storeMatrix(g.proj, fc.proj);
    storeMatrix(g.viewProj, fc.view * fc.proj);
    g.cameraPos[0] = fc.cameraPosition.x;
    g.cameraPos[1] = fc.cameraPosition.y;
    g.cameraPos[2] = fc.cameraPosition.z;
    g.fogColor[0] = fc.fogColor.x;
    g.fogColor[1] = fc.fogColor.y;
    g.fogColor[2] = fc.fogColor.z;
    g.fogParams[0] = fc.fogStart;
    g.fogParams[1] = fc.fogEnd;
    g.fogParams[2] = fc.fogDensity;
    g.fogParams[3] = static_cast<float>(static_cast<int>(fc.fogMode));
    g.ambient[0] = fc.ambient.x;
    g.ambient[1] = fc.ambient.y;
    g.ambient[2] = fc.ambient.z;
    for (int i = 0; i < 3; ++i) {
        const Vec3 d = fc.lights[static_cast<std::size_t>(i)].direction.normalized();
        const Vec3& c = fc.lights[static_cast<std::size_t>(i)].color;
        g.lightDir[i][0] = d.x;
        g.lightDir[i][1] = d.y;
        g.lightDir[i][2] = d.z;
        g.lightColor[i][0] = c.x;
        g.lightColor[i][1] = c.y;
        g.lightColor[i][2] = c.z;
    }
    return g;
}

// The maFixed block (FIXED_BLOCK in shaders/prelude_common.glsl): the
// fixed-function state shaders implement, plus what the device knows about
// the draw (vertex semantics, the pass viewport and orientation).
namespace FixedFlag {
inline constexpr std::int32_t Pretransformed = 1;
inline constexpr std::int32_t PointSprite = 2;
inline constexpr std::int32_t PointScale = 4;
inline constexpr std::int32_t AlphaTest = 8;
} // namespace FixedFlag

struct alignas(16) GpuFixedBlock {
    std::int32_t info[4];  // vertex semantics present, FixedFlag bits, alpha CompareOp, FogMode
    float viewport[4];     // the pass viewport: x, y, width, height (target pixels)
    float rhwViewport[4];  // the space of XYZRHW positions and point sizes
    float misc[4];         // y flip, target pixels per rhwViewport pixel, alpha reference, max point size
    float screenOffset[4]; // x, y (rhwViewport pixels), subpixel grid (0 = off)
    float fogColor[4];
    float fogParams[4];   // start, end, density
    float pointParams[4]; // size, min, max
    float pointScale[4];  // A, B, C
};
static_assert(sizeof(GpuFixedBlock) == 9 * 16);

// `semantics` is VertexLayout::semanticMask() of a shader-drawn draw;
// `yFlip` is -1 while OpenGL renders into an offscreen target.
inline GpuFixedBlock toGpu(const FixedState& fs, std::uint32_t semantics, bool pretransformed,
                           const Viewport& passViewport, float yFlip, float maxPointSize) {
    GpuFixedBlock g{};
    const Viewport& rhw = fs.rhwViewport.width > 0.0f && fs.rhwViewport.height > 0.0f ? fs.rhwViewport : passViewport;
    g.info[0] = static_cast<std::int32_t>(semantics);
    g.info[1] = (pretransformed ? FixedFlag::Pretransformed : 0) | (fs.point.spriteEnable ? FixedFlag::PointSprite : 0) |
                (fs.point.scaleEnable ? FixedFlag::PointScale : 0) | (fs.alphaTest.enable ? FixedFlag::AlphaTest : 0);
    g.info[2] = static_cast<std::int32_t>(fs.alphaTest.compare);
    g.info[3] = static_cast<std::int32_t>(fs.fog.mode);
    g.viewport[0] = passViewport.x;
    g.viewport[1] = passViewport.y;
    g.viewport[2] = passViewport.width;
    g.viewport[3] = passViewport.height;
    g.rhwViewport[0] = rhw.x;
    g.rhwViewport[1] = rhw.y;
    g.rhwViewport[2] = rhw.width > 0.0f ? rhw.width : 1.0f;
    g.rhwViewport[3] = rhw.height > 0.0f ? rhw.height : 1.0f;
    g.misc[0] = yFlip;
    g.misc[1] = rhw.height > 0.0f ? passViewport.height / rhw.height : 1.0f;
    g.misc[2] = static_cast<float>(fs.alphaTest.reference);
    g.misc[3] = maxPointSize;
    g.screenOffset[0] = fs.screenOffset.x;
    g.screenOffset[1] = fs.screenOffset.y;
    g.screenOffset[2] = fs.subpixelGrid;
    g.fogColor[0] = fs.fog.color.x;
    g.fogColor[1] = fs.fog.color.y;
    g.fogColor[2] = fs.fog.color.z;
    g.fogColor[3] = 1.0f;
    g.fogParams[0] = fs.fog.start;
    g.fogParams[1] = fs.fog.end;
    g.fogParams[2] = fs.fog.density;
    g.pointParams[0] = fs.point.size;
    g.pointParams[1] = fs.point.minSize;
    g.pointParams[2] = fs.point.maxSize;
    g.pointScale[0] = fs.point.scaleA;
    g.pointScale[1] = fs.point.scaleB;
    g.pointScale[2] = fs.point.scaleC;
    return g;
}

inline GpuDrawConstants toGpu(const DrawConstants& dc) {
    GpuDrawConstants g{};
    storeMatrix(g.world, dc.world);
    g.color[0] = dc.color.x;
    g.color[1] = dc.color.y;
    g.color[2] = dc.color.z;
    g.color[3] = dc.color.w;
    g.alphaRef = dc.alphaRef;
    g.flags = dc.flags;
    g.emissive[0] = dc.emissive.x;
    g.emissive[1] = dc.emissive.y;
    g.emissive[2] = dc.emissive.z;
    g.emissive[3] = dc.emissive.w;
    return g;
}

} // namespace ma::render::detail
