#pragma once

// The two vertex shaders the scene's Object3D nodes share (local/re/maps/
// scene.md 6.2, render.md 9), both VertexShaderRef subclasses over programs
// embedded in the executable (read from the user's XBE, never kept):
//
//   ShadowVolumeShader (vtable 0x2eca20, 8 slots, 0x28 bytes; constructors
//                       MA 0x000592b0 and MA 0x00059200): program 0x346268,
//                       which pushes the back-facing vertices of a shadow
//                       mesh away from the light (the stencil volumes).
//   LightmapPassShader (vtable 0x2eca00, 8 slots, 0x14 bytes; constructor MA
//                       0x00058f40): program 0x346140, the second pass of the
//                       roads, whose UVs come from the world position over
//                       the terrain's size (SceneMgr::SetGlobalParams).

#include "core/Math.h"
#include "engine/render/VertexShaderRef.h"

#include <cstdint>

namespace ma::engine {

class ShadowVolumeShader : public VertexShaderRef {
public:
    static constexpr std::uint32_t kProgram = 0x00346268;
    // MA 0x00059200: the FVF of the copies (a point, one UV set).
    static constexpr std::uint32_t kCopyFvf = 0x1003;
    // The defaults (0x42960000, 0x3f000000).
    static constexpr float kDefaultExtrusion = 75.0f;
    static constexpr float kDefaultAlpha = 0.5f;

    // MA 0x000592b0 (named ShadowVolumeShader::ShadowVolumeShader): the
    // program for `fvf` from the renderer (slot 59), held, its creation
    // reference dropped; the extrusion 75. (Object3D makes it with the FVF
    // 3; the light direction, the radius and the alpha are left unset by
    // the original: OpenMA starts them at 0.)
    explicit ShadowVolumeShader(std::uint32_t fvf);
    // MA 0x00059200: as above with the FVF 0x1003 and the alpha 0.5 (the
    // copies' constructor).
    ShadowVolumeShader();
    // slot 0 MA 0x00059290 (deleting), MA 0x000591a0 (the body: the base's)
    ~ShadowVolumeShader() override;

    // slot 4 MA 0x00059330: a new ShadowVolumeShader (MA 0x00059200, from the
    // shader heap) that copies this one (slot 5); null when the copy fails.
    // Returns true.
    bool clone(VertexShaderRef** out) override;
    // slot 5 MA 0x000591b0: the base's copy, then the direction, the
    // extrusion, the radius and the alpha.
    bool copyFrom(const VertexShaderRef& other) override;
    // slot 6 MA 0x00011690 (an /OPT:ICF "return true")
    bool slot6() override { return true; }
    // slot 7 MA 0x00059420: the base's transform constants, then c9 = (0,
    // extrusion / 7500, 1, -1), c80 = the shadow's darkening (1 - clamp(0.97
    // + 0.0006 radius, 0.99, 0.999), three times, and 1), c12 = (0.1, 0.01,
    // 0.1, alpha) and c8 = the light direction in the object's space (the
    // inverse world matrix, normalized first) times 7500. Returns true.
    bool apply() override;

    // MA 0x000593f0: the light direction, normalized (Vector3::Normalize).
    void setLightDirection(const Vec3& direction);
    // The /OPT:ICF setters of +0x1c, +0x20 and +0x24 (MA 0x00070b40,
    // 0x00027ba0, 0x0021b0c0).
    void setExtrusion(float length) { m_extrusion = length; }
    void setRadius(float radius) { m_radius = radius; }
    void setAlpha(float alpha) { m_alpha = alpha; }

    const Vec3& lightDirection() const { return m_lightDirection; }
    float extrusion() const { return m_extrusion; }
    float radius() const { return m_radius; }
    float alpha() const { return m_alpha; }

private:
    Vec3 m_lightDirection;                 // +0x10
    float m_extrusion = kDefaultExtrusion; // +0x1c
    float m_radius = 0.0f;                 // +0x20 the caster's bounding radius
    float m_alpha = 0.0f;                  // +0x24
};

class LightmapPassShader : public VertexShaderRef {
public:
    static constexpr std::uint32_t kProgram = 0x00346140;
    // MA 0x00058f40: the world size the constructor sets (0x45000000).
    static constexpr float kDefaultWorldSize = 2048.0f;

    // MA 0x00058f40 LightmapPassShader::LightmapPassShader: no program yet
    // (SetFVF makes it), one reference of its own (AddRef), and the shared
    // world size reset to 2048 by 2048.
    LightmapPassShader();
    // slot 0 MA 0x00059010 (deleting), MA 0x00058fa0 (the body: the base's)
    ~LightmapPassShader() override;

    // slot 4 MA 0x00035870 (VertexShaderRef::Create), slot 5 MA 0x0021cca0
    // (an /OPT:ICF "return false": it copies nothing), slot 6 MA 0x001a9fa0
    // (the base's "return false").
    bool copyFrom(const VertexShaderRef& other) override {
        (void)other;
        return false;
    }
    // slot 7 MA 0x00059030: c0-c3 = (world x the active camera's
    // view-projection) transposed, c4-c7 = the world matrix transposed, c8 =
    // (1 / size x, 0, 1 / size z, 1), c16 = (1, 1, 1, 1). Returns true.
    bool apply() override;

    // MA 0x00058fb0 LightmapPassShader::SetFVF: a new program for another
    // FVF (renderer slot 59), held, its creation reference dropped. Returns
    // true.
    bool setFvf(std::uint32_t fvf);
    // MA 0x00058ff0 LightmapPassShader::SetWorldSize (static: MA 0x003683e0,
    // 0x003683dc).
    static void setWorldSize(float x, float z);
    static float worldSizeX();
    static float worldSizeZ();
    // +0x10, which only the constructor writes (0).
    std::uint32_t unknown10() const { return m_unknown10; }

private:
    std::uint32_t m_unknown10 = 0; // +0x10 (only the constructor writes it)
};

} // namespace ma::engine
