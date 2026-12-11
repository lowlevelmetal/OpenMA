#pragma once

// MAModMechHeatSink (MoeClassInfo 0x0034d0e0, 0x118 bytes, vtables
// 0x0030a008 with 30 slots, 0x0030a000 at +0x20, 0x00309ff8 at +0x24 and
// the node listener 0x00309ff0 at +0xc4; local/re/maps/subobj.md 5.7,
// mech.md 5.4): the glow of a 'Mech's heat sinks (1620 instances in the
// retail .mtb files). The bound node's meshes are drawn with a
// ModifierShaderA (unit G23) whose colour goes from the minimum heat colour
// to the maximum heat colour with the 'Mech's heat fraction, and whose
// scaling factor is the fraction times MaxScalingFactor plus a pulse that
// swings between -HeatScalingDelta and 0 at HeatScalingRate per second.
//
// A cloaked 'Mech (its defense on, of the null-signature type) does not
// glow; a target that is no 'Mech glows at Test Heat Percent.
//
// The shader constants are set in game frames and drawn as they are (no
// blending between game frames, PLAN 4.11: the renderer side is unit G23's).

#include "game/subobj/MAModSubObject.h"

#include <array>
#include <cstdint>
#include <memory>

namespace ma::engine {
class SceneNode;
class VertexShaderRef;
} // namespace ma::engine

namespace ma::game {

class MAModMechHeatSink : public MAModSubObject {
public:
    // MA 0x00154680 MAModMechHeatSink::MAModMechHeatSink: MAModSubObject's;
    // HeatScalingDelta 0.25, HeatScalingRate 0.5, the scale and pulse 0, the
    // pulse rising (sign 1), Specular Power 1, MaxScalingFactor 1, Test Heat
    // Percent 0.3, the minimum heat colour (224, 112, 0, 255), the maximum
    // (224, 0, 0, 255) as R, G, B, A; no shader, not bound, no reset pending.
    MAModMechHeatSink();
    // MA 0x00154aa0 MAModMechHeatSink::Create (0x118 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00154740 (scalar deleting), MA 0x001543d0 (the destructor):
    // the shader's reference is released (its slot 3); the listener's slot
    // 0 MA 0x00154670.
    ~MAModMechHeatSink() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (the inherited
    // Validate). slot 3: MA 0x00120790 (true, as inherited).
    // slot 4 (+0x10) MA 0x00154560 (unnamed): "MAModMechHeatSink".
    const char* typeName() const override;
    // slot 7: MA 0x00122570 (MAModSubObject's tick, inherited).
    // slot 9 (+0x24) MA 0x00154760 MAModMechHeatSink::Reset: the parent's;
    // then a new ModifierShaderA (from the "GraphRend\VertexShaders" heap)
    // is held, one reference taken, and a reset is pending.
    bool activate() override;
    // slot 10 (+0x28) MA 0x00154b50 MAModMechHeatSink::OnRemove: a bound
    // modifier asks for its node (slot 29, the answer dropped) and is no
    // longer bound; then MAModSubObject's.
    void onRemove() override;
    // slot 11: MA 0x001433e0 (true, as inherited).
    // slot 14 (+0x38) MA 0x00154460 (unnamed; OpenMA: CopyFrom): unless
    // keepIdentity, the scaling, sign, pulse, test heat, colours (not their
    // alpha) and specular power, and (when this one has a shader) the other's
    // shader with one more reference; then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slots 16-18: the editor's (MA 0x00154580, 0x00154830, 0x00154980), not
    // ported.
    // slot 20 (+0x50) MA 0x001543c0 MAModMechHeatSink::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00154570 (unnamed): "'Mech Heatsink (VS) - Node".
    const char* targetLabel() const override;
    // slot 22 (+0x58) MA 0x00154450 (unnamed): the help text.
    const char* helpText() const override;
    // slot 23 (+0x5c) MA 0x00154c50 MAModMechHeatSink::Update: outside the
    // time window a bound modifier unbinds (as OnRemove) and the answer is
    // true; without a node, false. A pending reset rebinds the shader and
    // restarts the pulse. The heat fraction gives the scale (fraction *
    // MaxScalingFactor) and the colour (min + ftol((max - min) * fraction)
    // per channel R, G, B, wrapping as a byte); the pulse steps (MA
    // 0x0015e750, between -HeatScalingDelta and 0, the sign flipping at an
    // end). The first time, the shader is bound to the node's meshes, its
    // cone is off and its falloffs (2, 1) and (2, 0.5). Then the shader takes
    // pulse + scale, the specular power and the colour. True.
    bool isActiveNow() override;
    // slot 24: MA 0x00122bf0 MAModSubObject::ShouldRun (inherited).

    // +0x20 slot 0: MA 0x00154eb0 MAModMechHeatSink::SaveProperties
    // ("Specular Power", MaxScalingFactor floats; MinimumHeatColorRed, Green,
    // Blue, MaximumHeatColorRed, Green, Blue uint8; HeatScalingDelta,
    // HeatCurrentScaleDeltaSign, HeatScalingRate, "Test Heat Percent"
    // floats), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00155620 MAModMechHeatSink::LoadProperties: the same
    // keys, then the parent's.
    bool loadProperties(const moe::PropertyBag& bag) override;
    // +0x24 slot 0: MA 0x00131b00 (MoeEntity's: the message's type read).

    // MA 0x00154b80 MAModMechHeatSink::BindShaderToMeshes(node, shader): when
    // the node is an Object3D, each of its meshes takes the shader, and the
    // colour (+0xf8, all four bytes) becomes the mesh material's diffuse
    // colour.
    void bindShaderToMeshes(engine::SceneNode* node, engine::VertexShaderRef* shader);

    float heatScalingDelta() const { return m_heatScalingDelta; }
    float heatScalingRate() const { return m_heatScalingRate; }
    float heatScale() const { return m_heatScale; }
    float pulse() const { return m_pulse; }
    float pulseSign() const { return m_pulseSign; }
    float specularPower() const { return m_specularPower; }
    // The colour as bytes B, G, R, A (a D3DCOLOR in memory).
    const std::array<std::uint8_t, 4>& color() const { return m_color; }
    float maxScalingFactor() const { return m_maxScalingFactor; }
    bool resetPending() const { return m_resetPending; }
    float testHeatPercent() const { return m_testHeatPercent; }
    const std::array<std::uint8_t, 4>& minHeatColor() const { return m_minHeatColor; }
    const std::array<std::uint8_t, 4>& maxHeatColor() const { return m_maxHeatColor; }
    engine::VertexShaderRef* shader() const { return m_shader; }
    bool bound() const { return m_bound; }

protected:
    float m_heatScalingDelta = 0.25f;      // +0xe0 HeatScalingDelta (the pulse's depth)
    float m_heatScalingRate = 0.5f;        // +0xe4 HeatScalingRate (per second)
    float m_heatScale = 0.0f;              // +0xe8 the fraction times MaxScalingFactor
    float m_pulse = 0.0f;                  // +0xec
    float m_pulseSign = 1.0f;              // +0xf0 HeatCurrentScaleDeltaSign
    float m_specularPower = 1.0f;          // +0xf4 "Specular Power"
    std::array<std::uint8_t, 4> m_color{}; // +0xf8 B, G, R, A (not set by the constructor)
    float m_maxScalingFactor = 1.0f;       // +0xfc MaxScalingFactor
    bool m_resetPending = false;           // +0x100
    float m_testHeatPercent = 0.3f;        // +0x104 "Test Heat Percent" (0x3e99999a)
    std::array<std::uint8_t, 4> m_minHeatColor{0x00, 0x70, 0xe0, 0xff}; // +0x108 B, G, R, A
    std::array<std::uint8_t, 4> m_maxHeatColor{0x00, 0x00, 0xe0, 0xff}; // +0x10c B, G, R, A
    engine::VertexShaderRef* m_shader = nullptr; // +0x110 (a ModifierShaderA, one reference held)
    bool m_bound = false;                        // +0x114
};

} // namespace ma::game
