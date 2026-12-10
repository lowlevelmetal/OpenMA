#pragma once

// The vertex shaders of the mgFX mesh particles (local/re/maps/fx.md 7.7):
// the shader references a particle emitter binds to its model's mesh and
// fills per particle before each draw (VertexShaderRef subclasses, 8 slots).
//
//   BillboardParticleShader  vtable 0x31fe78, 0x80 bytes, constructor MA
//                            0x00212ab0: the type-0 emitter's camera-facing
//                            quads and meshes (program MA 0x350d68)
//   OrientedParticleShader   vtable 0x31fe9c, 0x64 bytes, constructor MA
//                            0x00212e60: the type-2 emitter's fully
//                            oriented meshes (program MA 0x350e10, FVF
//                            0x1003)
//
// The programs are Xbox vertex programs the executable holds; OpenMA reads
// them from the user's executable (engine/render/EmbeddedPrograms.h).
// Drawing only: nothing here feeds the game.

#include "core/Math.h"
#include "engine/render/VertexShaderRef.h"

#include <cstdint>

namespace ma::engine::mgfx {

class BillboardParticleShader final : public VertexShaderRef {
public:
    static constexpr std::uint32_t kProgram = 0x00350d68;

    // MA 0x00212ab0: size 0 (w 1), roll 0, an identity basis, a white
    // colour, and the program for `fvf` from the renderer (slot 59), held
    // with its creation reference dropped.
    explicit BillboardParticleShader(std::uint32_t fvf);
    // slot 0 MA 0x002129c0 (scalar deleting), MA 0x00212990
    ~BillboardParticleShader() override = default;

    // slot 4 MA 0x00212b60 mgFX::BillboardParticleShader::Clone: a new shader
    // for the same FVF (0x80 bytes of the vertex-shader heap) that copies
    // this one (slot 5); released and null when the copy fails. Returns true.
    bool clone(VertexShaderRef** out) override;
    // slot 5 MA 0x002129e0 mgFX::BillboardParticleShader::CopyFrom: the base's
    // copy, then (when it worked) the roll, size, basis and colour.
    bool copyFrom(const VertexShaderRef& other) override;
    // slot 6 MA 0x00011690 (an /OPT:ICF `return true`)
    bool slot6() override { return true; }
    // slot 7 MA 0x00212c30 mgFX::BillboardParticleShader::Apply: c80 the
    // size, c0-c3 the transposed (RotationZ(roll) x basis) x view-projection,
    // c16 the colour (r, g, b scaled by 1/512, alpha by 0.0019569471), c17
    // (0.5, 0, 0, 0).
    bool apply() override;

    // MA 0x002129a0 (named SetBasis): the 4x4 the particles face the camera
    // with (its row 3 becomes each particle's position).
    void setBasis(const Mat44& basis) { m_basis = basis; }
    // MA 0x00212a50 mgFX::BillboardParticleShader::SetSize: (s, s, s, 1).
    void setSize(float size);
    // MA 0x00212a70 mgFX::BillboardParticleShader::SetPosition: the basis's
    // row 3.
    void setPosition(const Vec3& position);
    // MA 0x00212a90 mgFX::BillboardParticleShader::SetColor: four bytes,
    // blue, green, red, alpha.
    void setColor(const std::uint8_t* bgra);
    // MA 0x00071690 (an /OPT:ICF store at +0x10 the analysis names
    // MoeTreeNode::SetChild): the roll.
    void setRoll(float roll) { m_roll = roll; }

    float roll() const { return m_roll; }
    const float* size() const { return m_size; }
    const Mat44& basis() const { return m_basis; }
    const std::uint8_t* color() const { return m_color; }

private:
    float m_roll = 0.0f;                                  // +0x10
    float m_size[4] = {0.0f, 0.0f, 0.0f, 1.0f};           // +0x14
    Mat44 m_basis;                                        // +0x30
    std::uint8_t m_color[4] = {0xff, 0xff, 0xff, 0xff};   // +0x70 blue, green, red, alpha
};

class OrientedParticleShader final : public VertexShaderRef {
public:
    static constexpr std::uint32_t kFvf = 0x1003;
    static constexpr std::uint32_t kProgram = 0x00350e10;

    // MA 0x00212e60: no light direction, the powers 16 and 4 and scales 1 and
    // 0.3 of the front and back highlight, a grey colour (0x80 each), unlit,
    // and the program for FVF 0x1003 (slot 59), held with its creation
    // reference dropped.
    OrientedParticleShader();
    // slot 0 MA 0x00212f20 (scalar deleting), MA 0x00212e10
    ~OrientedParticleShader() override = default;

    // slot 4 MA 0x00212f40 (named maybe_...Clone): a new shader (100 bytes of
    // the vertex-shader heap) that copies this one (slot 5); released and
    // null when the copy fails. Returns true.
    bool clone(VertexShaderRef** out) override;
    // slot 5 MA 0x00213000 mgFX::OrientedParticleShader::CopyFrom: the base's
    // copy, then (when it worked) the lighting, the colour and the lit flag
    // (not the particle's position, angles or size).
    bool copyFrom(const VertexShaderRef& other) override;
    // slot 6 MA 0x00011690 (an /OPT:ICF `return true`)
    bool slot6() override { return true; }
    // slot 7 MA 0x002130c0 (named maybe_...Apply)
    bool apply() override;

    // MA 0x00212e20 mgFX::OrientedParticleShader::SetPosition
    void setPosition(const Vec3& position) { m_position = position; }
    // MA 0x00212e40 mgFX::OrientedParticleShader::SetEuler: pitch, yaw, roll.
    void setEuler(const Vec3& pitchYawRoll) { m_euler = pitchYawRoll; }
    // MA 0x00213080 mgFX::OrientedParticleShader::SetColor: a D3DCOLOR (the
    // particle's four colour bytes read as one dword). Returns true.
    bool setColor(std::uint32_t argb);
    // MA 0x002130a0 mgFX::OrientedParticleShader::SetSize: (s, s, s, 1).
    void setSize(float size);

    const Vec3& position() const { return m_position; }
    const Vec3& euler() const { return m_euler; }
    const std::uint8_t* color() const { return m_color; }
    const float* size() const { return m_size; }

private:
    Vec3 m_lightDirection;                                // +0x10
    float m_frontPower = 16.0f;                           // +0x1c
    float m_frontScale = 1.0f;                            // +0x20
    float m_backPower = 4.0f;                             // +0x24
    float m_backScale = 0.3f;                             // +0x28 (0x3e99999a)
    std::uint8_t m_color[4] = {0x80, 0x80, 0x80, 0x80};   // +0x2c blue, green, red, alpha
    float m_c5x = 1.0f;                                   // +0x30
    float m_c5y = 4.0f;                                   // +0x34 (halved into c5)
    Vec3 m_euler;                                         // +0x38 (not set by the constructor)
    Vec3 m_position;                                      // +0x44 (not set by the constructor)
    float m_size[4] = {};                                 // +0x50 (not set by the constructor)
    bool m_lit = false;                                   // +0x60
};

} // namespace ma::engine::mgfx
