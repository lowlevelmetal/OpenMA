#pragma once

// The vertex shaders of the sub-object modifiers (VertexShaderRef
// subclasses, 8 slots; local/re/maps/fx.md 9.4, subobj.md 5.7):
//
//   ShieldShader      vtable 0x311d64, 0x44 bytes, constructor MA 0x00193ea0:
//                     MAModSubObjectShield's scrolling, rippling shield
//                     (program 0x34dad0, FVF 0x1003)
//   UVAnimateShader   vtable 0x311d88, 0x2c bytes, constructor MA 0x001942a0:
//                     MAModSubObjectUVAnimate's scrolling UVs (programs
//                     0x34dce8 fogged, 0x34dd90 unfogged, FVF 0x1003)
//   ModifierShaderA   vtable 0x311da8, 0x3c bytes, constructor MA 0x00194750:
//                     the lit shader of MAModMechHeatSink and
//                     MAModSubObjectAlphaFalloff (unit G24; program 0x34de38)
//   TreeRustleShader  vtable 0x311df8, 0x80 bytes, constructor MA 0x00194c80:
//                     MAModSubObjectTreeRustle's wind sway (unit G25; program
//                     0x34df50)
//
// The programs are Xbox vertex programs the executable holds; OpenMA reads
// them from the user's executable (engine/render/EmbeddedPrograms.h).
// Slot 6 of each is the /OPT:ICF `return true` (MA 0x00011690). Drawing
// only: nothing here feeds the game, but the scroll offsets advance with the
// game timer's frame time when a mesh is drawn (Apply), as in the original.

#include "core/Math.h"
#include "engine/render/VertexShaderRef.h"

#include <array>
#include <cstdint>

namespace ma::game {

class ShieldShader final : public engine::VertexShaderRef {
public:
    static constexpr std::uint32_t kFvf = 0x1003;
    static constexpr std::uint32_t kProgram = 0x0034dad0;

    // MA 0x00193ea0 (named maybe_ShieldShader::Create; the constructor): a
    // white colour with alpha 1, the offsets 0 and the speeds 1, the c5
    // pair (1.1, 0.3), strength 1, and the program for FVF 0x1003 from the
    // renderer (slot 59), held with its creation reference dropped.
    ShieldShader();
    // slot 0 MA 0x00193f50 (scalar deleting), MA 0x00193e20 (the destructor)
    ~ShieldShader() override = default;

    // slot 4 MA 0x00193f70 (unnamed): a new ShieldShader (0x44 bytes of the
    // vertex-shader heap) that copies this one (slot 5); released and null
    // when the copy fails. True.
    bool clone(engine::VertexShaderRef** out) override;
    // slot 5 MA 0x00193e30 (unnamed): the base's copy, then (when it worked)
    // the c5 pair, the offsets and the speeds.
    bool copyFrom(const engine::VertexShaderRef& other) override;
    // slot 6 MA 0x00011690 (an /OPT:ICF `return true`)
    bool slot6() override { return true; }
    // slot 7 MA 0x00194050 (unnamed; OpenMA: Apply): the base's; the eye's
    // direction in the object's frame (the active camera's position minus
    // the world matrix's row 3, each rounded, turned by the inverted world
    // matrix's 3x3) in c4, (c5x, c5y / 2, 0, 0) in c5, the colour (r, g, b
    // / 512) and the strength in c16; the offsets advanced by frameDt *
    // speed, (u, v, 1, 1) in c18; the hit direction in c19; (amplitude,
    // frequency, 0, 0) in c20. True.
    bool apply() override;

    // MA 0x00194030 (unnamed; OpenMA: SetColor): a D3DCOLOR's four bytes
    // (blue first). True.
    bool setColor(std::uint32_t argb);
    // MA 0x00193e80 (moved here from unit G03; OpenMA: SetRipple): the
    // ripple's frequency (+0x2c) and amplitude (+0x30).
    void setRipple(float frequency, float amplitude) {
        m_frequency = frequency;
        m_amplitude = amplitude;
    }
    // MA 0x00212e40 (mgFX::OrientedParticleShader::SetEuler, the same
    // /OPT:ICF body): the direction of the last hit (+0x38).
    void setHitDirection(const Vec3& direction) { m_hitDirection = direction; }
    void setSpeeds(float u, float v) {
        m_uSpeed = u; // +0x18
        m_vSpeed = v; // +0x20
    }
    void setStrength(float strength) { m_strength = strength; } // +0x34

    const std::uint8_t* color() const { return m_color.data(); }
    float uOffset() const { return m_uOffset; }
    float uSpeed() const { return m_uSpeed; }
    float vOffset() const { return m_vOffset; }
    float vSpeed() const { return m_vSpeed; }
    float frequency() const { return m_frequency; }
    float amplitude() const { return m_amplitude; }
    float strength() const { return m_strength; }
    const Vec3& hitDirection() const { return m_hitDirection; }

private:
    std::array<std::uint8_t, 4> m_color{0xff, 0xff, 0xff, 0x01}; // +0x10 blue, green, red, alpha
    float m_uOffset = 0.0f;                                      // +0x14
    float m_uSpeed = 1.0f;                                       // +0x18
    float m_vOffset = 0.0f;                                      // +0x1c
    float m_vSpeed = 1.0f;                                       // +0x20
    float m_c5x = 1.1f;                                          // +0x24 (0x3f8ccccd)
    float m_c5y = 0.3f;                                          // +0x28 (0x3e99999a, halved into c5)
    float m_frequency = 0.0f;                                    // +0x2c (not set by the constructor)
    float m_amplitude = 0.0f;                                    // +0x30 (not set by the constructor)
    float m_strength = 1.0f;                                     // +0x34
    Vec3 m_hitDirection{};                                       // +0x38 (not set by the constructor)
    // OpenMA (frame rate): the offsets of the previous game frame and the
    // game frame they were last advanced in.
    float m_prevUOffset = 0.0f;
    float m_prevVOffset = 0.0f;
    std::uint32_t m_advanceFrame = ~0u;
};

class UVAnimateShader final : public engine::VertexShaderRef {
public:
    static constexpr std::uint32_t kFvf = 0x1003;
    static constexpr std::uint32_t kProgramFogged = 0x0034dce8;
    static constexpr std::uint32_t kProgramUnfogged = 0x0034dd90;

    // MA 0x001942a0 (named maybe_UVAnimateShader::Create; the constructor):
    // a white colour, scale 1, the offsets 0 and the speeds 1; the program
    // for FVF 0x1003 from the renderer (slot 59): type 1 the unfogged one,
    // any other the fogged one; held with its creation reference dropped.
    explicit UVAnimateShader(std::int32_t type);
    // slot 0 MA 0x00194360 (scalar deleting), MA 0x00194290 (the destructor)
    ~UVAnimateShader() override = default;

    // slot 4 MA 0x00194380 (unnamed): a new UVAnimateShader of the same type
    // (0x2c bytes of the vertex-shader heap) that copies this one (slot 5);
    // released and null when the copy fails. True.
    bool clone(engine::VertexShaderRef** out) override;
    // slot 5 MA 0x00194450 (unnamed): the base's copy, then (when it worked)
    // the colour, the scale, the offsets, the speeds and the type.
    bool copyFrom(const engine::VertexShaderRef& other) override;
    // slot 6 MA 0x00011690 (an /OPT:ICF `return true`)
    bool slot6() override { return true; }
    // slot 7 MA 0x001944d0 (unnamed; OpenMA: Apply): the base's; the eye in
    // the object's frame in c4, (scale, scale, scale, 0) in c5, the colour
    // (r, g, b / 512, 1) in c16, (0.5, 0, 0, 0) in c17; the offsets advanced
    // by frameDt * speed, (u, v, 1, 1) in c18. True.
    bool apply() override;

    // MA 0x001944b0 (unnamed; OpenMA: SetColor): a D3DCOLOR's four bytes
    // (blue first). True.
    bool setColor(std::uint32_t argb);
    void setSpeeds(float u, float v) {
        m_uSpeed = u; // +0x20
        m_vSpeed = v; // +0x28
    }

    std::int32_t type() const { return m_type; }
    const std::uint8_t* color() const { return m_color.data(); }
    float uOffset() const { return m_uOffset; }
    float vOffset() const { return m_vOffset; }
    float uSpeed() const { return m_uSpeed; }
    float vSpeed() const { return m_vSpeed; }

private:
    std::int32_t m_type = 0;                                     // +0x10 (0 fogged, 1 unfogged)
    std::array<std::uint8_t, 4> m_color{0xff, 0xff, 0xff, 0xff}; // +0x14 blue, green, red, alpha
    float m_scale = 1.0f;                                        // +0x18
    float m_uOffset = 0.0f;                                      // +0x1c
    float m_uSpeed = 1.0f;                                       // +0x20
    float m_vOffset = 0.0f;                                      // +0x24
    float m_vSpeed = 1.0f;                                       // +0x28
    // OpenMA (frame rate): as ShieldShader's.
    float m_prevUOffset = 0.0f;
    float m_prevVOffset = 0.0f;
    std::uint32_t m_advanceFrame = ~0u;
};

} // namespace ma::game
