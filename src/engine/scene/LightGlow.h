#pragma once

// A light's glow (local/re/maps/scene.md 4.8): a textured quad drawn
// additively at the light, either with the light node's orientation or
// turned to face the camera, optionally growing with the distance to the
// camera and rolling as it comes closer. The glows share one quad mesh (MA
// 0x003683e4) and one vertex shader (LightGlowShader, MA 0x003683e8), whose
// constants place and colour the quad.
//
//   LightGlow       (0x20 bytes, no vtable, constructor MA 0x0005c080): the
//                    settings of the light_glow_* keys, the material and the
//                    quad.
//   LightGlowShader (vtable 0x2ecce0, 8 slots, 0x60 bytes, constructor MA
//                    0x0005c810): the embedded program 0x346350 (FVF 0x1001)
//                    with a world matrix and a colour.
//
// The glows are drawn through the light nodes' render items, which report
// themselves transparent, so they go to the back-to-front list.

#include "core/Math.h"
#include "engine/render/VertexShaderRef.h"
#include "engine/scene/SceneTypes.h"

#include <cstdint>

namespace ma::fmt {
class IniFile;
}

namespace ma::engine {

class LightGlowShader : public VertexShaderRef {
public:
    static constexpr std::uint32_t kFvf = 0x1001;
    static constexpr std::uint32_t kProgram = 0x00346350;

    // MA 0x0005c810 LightGlowShader::LightGlowShader: the matrix identity,
    // the colour (1, 1, 1, 1); the program from the renderer (slot 59,
    // CreateVertexShaderFromFVF), held, its creation reference dropped.
    LightGlowShader();
    // slot 0 MA 0x0005c780 (deleting), MA 0x0005c700 (the body: the base's)
    ~LightGlowShader() override;

    // slot 4 MA 0x0005c8b0: a new LightGlowShader (from the shader heap) that
    // copies this one (slot 5); null when the copy fails. Returns true.
    bool clone(VertexShaderRef** out) override;
    // slot 5 MA 0x0005c710: the base's copy, then the matrix and the colour.
    bool copyFrom(const VertexShaderRef& other) override;
    // slot 6 MA 0x00011690 (an /OPT:ICF "return true")
    bool slot6() override { return true; }
    // slot 7 MA 0x0005c970: c0-c3 = (matrix x the active camera's
    // view-projection) transposed, c16 = the colour, through the renderer's
    // SetVertexShaderConstant (slot 60). Returns true.
    bool apply() override;

    // MA 0x0005c760: the world matrix of the quad.
    void setMatrix(const Mat44& m) { m_matrix = m; }
    // MA 0x0005c7a0: the colour from a D3DCOLOR (r, g, b, a in that order,
    // each byte * (1 / 255)).
    void setColor(std::uint32_t argb);

    const Mat44& matrix() const { return m_matrix; }
    const float* color() const { return m_color; }

private:
    Mat44 m_matrix;                              // +0x10
    float m_color[4] = {1.0f, 1.0f, 1.0f, 1.0f}; // +0x50 r, g, b, a
};

class LightGlow {
public:
    // The defaults (MA 0x0005c080).
    static constexpr float kDefaultScale = 1.0f;
    static constexpr float kDefaultMaxScale = 3.0f;

    // MA 0x0005c080 LightGlow::LightGlow: disabled, the scale 1 (3 at most),
    // no radius, the colour (0x80, 0x80, 0x80); the shared shader made on
    // first use, then AddRef'd (slot 2).
    LightGlow();
    // MA 0x0005c6e0 LightGlow::CopyConstruct, MA 0x0005c1a0: the settings
    // and the colour copied, the shared quad (MA 0x0005bf30) and the
    // material (slot 13) with a new reference, the shader AddRef'd.
    LightGlow(const LightGlow& other);
    LightGlow& operator=(const LightGlow&) = delete;
    // MA 0x0005bec0 LightGlow::~LightGlow: the material (slot 14) and the
    // quad (mesh slot 29) released; the shader released, and forgotten when
    // that was its last reference.
    ~LightGlow();

    // MA 0x0005c4f0 LightGlow::Load: light_glow_facing, light_glow_dynamic
    // and light_glow_maxscale when present; light_glow_radius and
    // light_glow_map required; light_glow_color (r, g, b) with the alpha
    // 0x80 when present. The map's texture (renderer slot 16) becomes the
    // texture of a new BASE material (slot 13, type 1) drawn additively,
    // unlit, two-sided, without z writes; then the quad. True when all of
    // that worked, which enables the glow.
    bool load(fmt::IniFile& ini, float version, mgD3DRenderer* renderer);
    // MA 0x0005c220 LightGlow::Render(position, world, renderer)
    bool render(const Vec3& position, const Mat44& world, mgD3DRenderer* renderer);

    // MA 0x0001f690 (an /OPT:ICF byte setter at +4): on or off.
    void setEnabled(bool enabled) { m_enabled = enabled; }
    // MA 0x0005bf00 (an /OPT:ICF byte getter at +4)
    bool enabled() const { return m_enabled; }
    // MA 0x0005bf10: the radius, times the largest scale for a dynamic glow
    // (unrounded).
    X87 maxRadius() const;
    // MA 0x0005c160 LightGlow::GetColor: B, G, R, A.
    void color(std::uint8_t* bgra) const;

    bool facing() const { return m_facing; }
    bool dynamic() const { return m_dynamic; }
    float scale() const { return m_scale; }
    float maxScale() const { return m_maxScale; }
    float radius() const { return m_radius; }
    mgMaterialBase* material() const { return m_material; }
    mgMesh* quad() const { return m_quad; }

    // The shared resources (MA 0x003683e4, 0x003683e8), for tests.
    static mgMesh* sharedQuad();
    static LightGlowShader* sharedShader();

    // OpenMA, the soft relaunch (which stands in for XLaunchNewImage: the
    // original's process ends holding both). releaseSharedQuad gives back
    // the reference MA 0x0005bf30 keeps on the quad for the process, while
    // the renderer it came from exists: the glows still alive keep theirs,
    // and the last of them frees the quad and, with its own release, the
    // shader. forgetShared, once the World and its renderer are gone, drops
    // whatever the two pointers still name (freed with the renderer, or held
    // by a glow that was never destroyed), so that the next boot's first
    // glow makes both again.
    static void releaseSharedQuad();
    static void forgetShared();

private:
    // MA 0x0005c180: the shared quad (2 by 2) of the renderer kept; false
    // when there is none.
    bool makeQuad();

    mgD3DRenderer* m_renderer = nullptr;             // +0x00
    bool m_enabled = false;                          // +0x04
    bool m_facing = false;                           // +0x05
    bool m_dynamic = false;                          // +0x06
    float m_scale = kDefaultScale;                   // +0x08
    float m_maxScale = kDefaultMaxScale;             // +0x0c
    float m_radius = 0.0f;                           // +0x10
    std::uint8_t m_color[4] = {0x80, 0x80, 0x80, 0}; // +0x14 B, G, R, A (A not set by the constructor)
    mgMaterialBase* m_material = nullptr;            // +0x18
    mgMesh* m_quad = nullptr;                        // +0x1c
};

// MA 0x0005bf30: the glows' shared quad, a 4-vertex mesh of FVF 0x1001 from
// (-w, -h) to (w, h) with the glow shader, made through the renderer (slots
// 11, 12 and 8) the first time and AddRef'd (mesh slot 28) after.
mgMesh* glowQuadMesh(float width, float height, mgD3DRenderer* renderer);

} // namespace ma::engine
