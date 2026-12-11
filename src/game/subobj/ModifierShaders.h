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
//                     MAModSubObjectAlphaFalloff (unit G24; program 0x34de28)
//   TreeRustleShader  vtable 0x311df8, 0x80 bytes, constructor MA 0x00194c80:
//                     MAModSubObjectTreeRustle's wind sway (unit G25; program
//                     0x34df50)
//
// The programs are Xbox vertex programs the executable holds; OpenMA reads
// them from the user's executable (engine/render/EmbeddedPrograms.h).
// Slot 6 of each is the /OPT:ICF `return true` (MA 0x00011690). Drawing
// only: nothing here feeds the game. The original advances the scroll
// offsets by the game timer's frame time on every Apply; OpenMA advances them
// once per game frame and draws them blended (frame rate, port plan 4.11).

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
    // game frame (the timer's tick count) they were last advanced in.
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

class ModifierShaderA final : public engine::VertexShaderRef {
public:
    static constexpr std::uint32_t kFvf = 0x1003;
    static constexpr std::uint32_t kProgram = 0x0034de28;

    // MA 0x00194750 (named maybe_ModifierShaderA::Create; the constructor):
    // no light direction, the front highlight's power 16 and scale 1, the
    // back's 4 and 0.3, a grey colour (0x80 each), c5 (1, 4), unlit; the
    // program for FVF 0x1003 (slot 59), held with its creation reference
    // dropped.
    ModifierShaderA();
    // slot 0 MA 0x00194810 (scalar deleting), MA 0x001946c0 (the destructor)
    ~ModifierShaderA() override = default;

    // slot 4 MA 0x00194830 (unnamed): a new ModifierShaderA (0x3c bytes of
    // the vertex-shader heap) that copies this one (slot 5); released and
    // null when the copy fails. True.
    bool clone(engine::VertexShaderRef** out) override;
    // slot 5 MA 0x001948f0 (unnamed): the base's copy, then (when it worked)
    // every field.
    bool copyFrom(const engine::VertexShaderRef& other) override;
    // slot 6 MA 0x00011690 (an /OPT:ICF `return true`)
    bool slot6() override { return true; }
    // slot 7 MA 0x00194970 (named VertexShaderLight::ComputeFalloff; OpenMA:
    // Apply): the base's; the eye in the object's frame in c4; lit, the
    // highlight: d = (normalized eye) . light, then pow(d, front power) *
    // front scale for d >= 0, else pow(|d|, back power) * back scale
    // (Math::Pow); (c5x, c5y / 2, highlight, 0) in c5; the colour (r, g, b /
    // 512, 0.5) in c16; (0.5, 0, 0, 0) in c17. True.
    bool apply() override;

    // MA 0x001946f0 (unnamed): the light direction (+0x10). True.
    bool setLightDirection(const Vec3& direction) {
        m_lightDirection = direction;
        return true;
    }
    // MA 0x00194710 (unnamed): the front highlight's power and scale. True.
    bool setFront(float power, float scale) {
        m_frontPower = power;
        m_frontScale = scale;
        return true;
    }
    // MA 0x00194730 (unnamed): the back highlight's power and scale. True.
    bool setBack(float power, float scale) {
        m_backPower = power;
        m_backScale = scale;
        return true;
    }
    // MA 0x001946d0 (unnamed): c5's x (+0x30). True.
    bool setC5x(float value) {
        m_c5x = value;
        return true;
    }
    // MA 0x001946e0 (the /OPT:ICF setter of +0x34, also
    // WaveBankStream::SetVolumeType): c5's y, which the heat sink and the
    // alpha falloff (unit G24) give as their specular power. True.
    bool setC5y(float value) {
        m_c5y = value;
        return true;
    }
    // MA 0x00213080 (the /OPT:ICF D3DCOLOR setter of +0x2c..+0x2f, also
    // mgFX::OrientedParticleShader::SetColor): the colour's bytes in memory
    // order (blue, green, red, alpha).
    void setColor(std::uint32_t argb) {
        m_color = {static_cast<std::uint8_t>(argb), static_cast<std::uint8_t>(argb >> 8),
                   static_cast<std::uint8_t>(argb >> 16), static_cast<std::uint8_t>(argb >> 24)};
    }
    // OpenMA accessors of the fields the shader's users (unit G24) write.
    void setColorBytes(const std::array<std::uint8_t, 4>& bgra) { m_color = bgra; }
    void setLit(bool lit) { m_lit = lit; }

    const Vec3& lightDirection() const { return m_lightDirection; }
    float frontPower() const { return m_frontPower; }
    float frontScale() const { return m_frontScale; }
    float backPower() const { return m_backPower; }
    float backScale() const { return m_backScale; }
    const std::uint8_t* color() const { return m_color.data(); }
    float c5x() const { return m_c5x; }
    float c5y() const { return m_c5y; }
    bool lit() const { return m_lit; }

private:
    Vec3 m_lightDirection{};                                     // +0x10
    float m_frontPower = 16.0f;                                  // +0x1c
    float m_frontScale = 1.0f;                                   // +0x20
    float m_backPower = 4.0f;                                    // +0x24
    float m_backScale = 0.3f;                                    // +0x28 (0x3e99999a)
    std::array<std::uint8_t, 4> m_color{0x80, 0x80, 0x80, 0x80}; // +0x2c blue, green, red, alpha
    float m_c5x = 1.0f;                                          // +0x30
    float m_c5y = 4.0f;                                          // +0x34 (halved into c5)
    bool m_lit = false;                                          // +0x38
};

class TreeRustleShader final : public engine::VertexShaderRef {
public:
    static constexpr std::uint32_t kFvf = 0x1003;
    static constexpr std::uint32_t kProgram = 0x0034df50;

    // MA 0x00194c80 TreeRustleShader::Create (the constructor): time 0, the
    // c23 scales 1, the c26 reciprocals (1/3, 1/3, 1/3, 1/4), the colours
    // (0.8, 0.8, 0.8, 1) and (0.3, 0.3, 0.3, 1); the program for FVF 0x1003
    // (slot 59), held with its creation reference dropped. (The c21, c22
    // and c25 values are left to the setters: 0 here.)
    TreeRustleShader();
    // slot 0 MA 0x00194d40 (scalar deleting), MA 0x00194d60 (the destructor)
    ~TreeRustleShader() override = default;

    // slot 4 MA 0x00194d70 (unnamed): a new TreeRustleShader (0x80 bytes of
    // the vertex-shader heap) that copies this one (slot 5); released and
    // null when the copy fails. True.
    bool clone(engine::VertexShaderRef** out) override;
    // slot 5 MA 0x00194b90 (unnamed): the base's copy, then (when it worked)
    // every field.
    bool copyFrom(const engine::VertexShaderRef& other) override;
    // slot 6 MA 0x00011690 (an /OPT:ICF `return true`)
    bool slot6() override { return true; }
    // slot 7 MA 0x00194f10 (unnamed; OpenMA: Apply; not the base's): the time
    // is the game time (the timer's double, rounded); c0-c2 the sine and
    // cosine series' constants (0x311dc8), c4-c7 the transposed world
    // matrix, c12-c15 the transposed view-projection; c20 (time, c21.xyz),
    // c21-c27 the fields; c17 (0.5, 0, 0, 0). True.
    bool apply() override;

    // MA 0x00194e30 (unnamed): c21 = 2^-11 / value on x, y and z, w 0.
    void setPeriod(float value);
    // MA 0x00194e50 (unnamed): c22 = (value, value, value, 0).
    void setC22(float value);
    // MA 0x00194e70 (unnamed): c23 = (x, y, z, 0).
    void setC23(float x, float y, float z);
    // MA 0x00194e90 (unnamed): c25's x, y, z.
    void setC25(const Vec3& v);
    // MA 0x00194eb0 (unnamed): c24 = (value / 255 on x, y and z, 1).
    void setC24(float value);
    // MA 0x00194ed0 (unnamed): c27 = (value / 255 on x, y and z, 1).
    void setC27(float value);
    // MA 0x00194ef0 (unnamed): c26 = 1 / value on every component.
    void setC26(float value);

    float time() const { return m_time; }
    const std::array<float, 4>& c21() const { return m_c21; }
    const std::array<float, 4>& c22() const { return m_c22; }
    const std::array<float, 4>& c23() const { return m_c23; }
    const std::array<float, 3>& c25() const { return m_c25; }
    const std::array<float, 4>& c26() const { return m_c26; }
    const std::array<float, 4>& c24() const { return m_c24; }
    const std::array<float, 4>& c27() const { return m_c27; }

private:
    float m_time = 0.0f;                                // +0x10 (c20.x)
    std::array<float, 4> m_c21{};                       // +0x14 (not set by the constructor)
    std::array<float, 4> m_c22{};                       // +0x24 (not set by the constructor)
    std::array<float, 4> m_c23{1.0f, 1.0f, 1.0f, 1.0f}; // +0x34
    std::array<float, 3> m_c25{};                       // +0x44 (not set by the constructor)
    std::array<float, 4> m_c26{1.0f / 3.0f, 1.0f / 3.0f, 1.0f / 3.0f,
                               0.25f};                  // +0x50 (0x3eaaaaab, 0x3e800000)
    std::array<float, 4> m_c24{0.8f, 0.8f, 0.8f, 1.0f}; // +0x60 (0x3f4ccccd)
    std::array<float, 4> m_c27{0.3f, 0.3f, 0.3f, 1.0f}; // +0x70 (0x3e99999a)
};

} // namespace ma::game
