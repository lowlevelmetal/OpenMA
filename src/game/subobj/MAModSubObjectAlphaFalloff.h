#pragma once

// MAModSubObjectAlphaFalloff (MoeClassInfo 0x0034d108, 0x128 bytes, vtables
// 0x0030a6d0 with 30 slots, 0x0030a6c4 at +0x20, 0x0030a6bc at +0x24 and
// the node listener 0x0030a6b4 at +0xc4; local/re/maps/subobj.md 5.7): a
// light-cone or glow whose alpha falls off with the view angle (1366
// instances in the retail .mtb files: lamps, beams, windows). The bound
// node's meshes are drawn with a ModifierShaderA (unit G23) given the
// specular power, the falloff powers and factors for both sides, an
// optional cone axis and a scaling factor that can animate between
// MinScalingFactor and MaxScalingFactor (ping-pong or loop) after a delay.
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

class MAModSubObjectAlphaFalloff : public MAModSubObject {
public:
    // The cone axes (ConeAxis, +0x114).
    static constexpr std::int32_t kConeNone = 0;
    static constexpr std::int32_t kConeX = 1;
    static constexpr std::int32_t kConeY = 2;
    static constexpr std::int32_t kConeZ = 3;

    // MA 0x001561d0 MAModSubObjectAlphaFalloff::MAModSubObjectAlphaFalloff:
    // MAModSubObject's; the scaling factors 1 (original, current, maximum)
    // and 0 (minimum, delta), the sign 1, Specular Power 4, no ping-pong or
    // loop, no delay, no cone, the falloffs (2, 1) and (2, 0.5); no shader,
    // not bound, no reset pending.
    MAModSubObjectAlphaFalloff();
    // MA 0x00156750 MAModSubObjectAlphaFalloff::Create (0x128 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00156280 (scalar deleting), MA 0x00155e40 (the destructor):
    // the shader's reference is released (its slot 3); the listener's slot
    // 0 MA 0x001561c0.
    ~MAModSubObjectAlphaFalloff() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (the inherited
    // Validate). slot 3: MA 0x00120790 (true, as inherited).
    // slot 4 (+0x10) MA 0x00155fd0 (unnamed): "MAModSubObjectAlphaFalloff".
    const char* typeName() const override;
    // slot 7: MA 0x00120950 MAModSubObject::Tick (inherited).
    // slot 9 (+0x24) MA 0x001562a0 MAModSubObjectAlphaFalloff::Reset: the
    // parent's; then a new ModifierShaderA is held (one reference taken), the
    // original scaling factor becomes MaxScalingFactor and a reset is
    // pending.
    bool activate() override;
    // slot 10 (+0x28) MA 0x00156800 MAModSubObjectAlphaFalloff::OnRemove: a
    // bound modifier asks for its node (slot 29, the answer dropped) and is
    // no longer bound; then MAModSubObject's.
    void onRemove() override;
    // slot 11: MA 0x001433e0 (true, as inherited).
    // slot 14 (+0x38) MA 0x00155ed0 (unnamed; OpenMA: CopyFrom): unless
    // keepIdentity, the scaling factors, delta, sign, ping-pong, loop,
    // specular power, (when this one has a shader) the other's shader with
    // one more reference, the cone axis and the falloffs (not
    // ChangeScalingStartTime); then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slots 16-18: the editor's (MA 0x00155ff0, 0x00156380, 0x001565b0), not
    // ported.
    // slot 20 (+0x50) MA 0x00155e30 MAModSubObjectAlphaFalloff::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00155fe0 (unnamed): "AlphaFalloff (VS) - Node".
    const char* targetLabel() const override;
    // slot 22 (+0x58) MA 0x00155ec0 (unnamed): "Drops alpha based on
    // specular power formula".
    const char* helpText() const override;
    // slot 23 (+0x5c) MA 0x00156a10 MAModSubObjectAlphaFalloff::Update:
    // outside the time window a bound modifier unbinds (as OnRemove); without
    // a node nothing more. The first time, the shader is bound to the node's
    // meshes; a pending reset rebinds it, restores the original scaling
    // factor and starts the animation ChangeScalingStartTime ms from now.
    // From then on the current factor steps (MA 0x0015e750 between Min and
    // Max): at an end a ping-pong flips the sign, a loop restarts at the
    // original. The shader takes the factor, the specular power, the colour,
    // the cone (on for an axis 1-3 with that unit axis, off for 0) and the
    // falloffs. True.
    bool isActiveNow() override;
    // slot 24: MA 0x00122bf0 MAModSubObject::ShouldRun (inherited).

    // +0x20 slot 0: MA 0x00156c70 MAModSubObjectAlphaFalloff::SaveProperties
    // ("Specular Power", OrigScalingFactor, CurrentScalingFactor,
    // MaxScalingFactor, MinScalingFactor, ScalingDelta,
    // CurrentScaleDeltaSign floats; ScalingPingPong, ScalingLoop int32;
    // ChangeScalingStartTime uint32; ConeAxis int32; PosDPPower, PosDPFactor,
    // NegDPPower, NegDPFactor floats), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x001575b0 MAModSubObjectAlphaFalloff::LoadProperties:
    // "Specular Power"; ScalingFactor and then MaxScalingFactor, both into
    // the maximum; MinScalingFactor, OrigScalingFactor; CurrentScalingFactor
    // with the maximum as its default; then the rest as saved and the
    // parent's.
    bool loadProperties(const moe::PropertyBag& bag) override;
    // +0x24 slot 0: MA 0x0015f970 (MoeEntity's HandleMessage, then the
    // message's type read; nothing done).

    // MA 0x00156830 MAModSubObjectAlphaFalloff::BindShaderToMeshes(node,
    // shader): the scene's global light colour and the environment's
    // directional colour (white in the editor; the global colour without an
    // environment) are read; then, when the node is an Object3D, each mesh
    // takes the shader and the colour's B, G, R become clamp(diffuse +
    // global/2 + directional/2 - 128, 0, 255) of the mesh material's diffuse
    // colour (alpha kept).
    void bindShaderToMeshes(engine::SceneNode* node, engine::VertexShaderRef* shader);

    float origScalingFactor() const { return m_origScalingFactor; }
    float currentScalingFactor() const { return m_currentScalingFactor; }
    float specularPower() const { return m_specularPower; }
    // The colour as bytes B, G, R, A (a D3DCOLOR in memory).
    const std::array<std::uint8_t, 4>& color() const { return m_color; }
    float scalingDelta() const { return m_scalingDelta; }
    float scaleDeltaSign() const { return m_scaleDeltaSign; }
    float minScalingFactor() const { return m_minScalingFactor; }
    float maxScalingFactor() const { return m_maxScalingFactor; }
    bool pingPong() const { return m_pingPong; }
    bool loop() const { return m_loop; }
    bool resetPending() const { return m_resetPending; }
    std::uint32_t changeTime() const { return m_changeTime; }
    std::uint32_t changeScalingStartTime() const { return m_changeScalingStartTime; }
    engine::VertexShaderRef* shader() const { return m_shader; }
    bool bound() const { return m_bound; }
    std::int32_t coneAxis() const { return m_coneAxis; }
    float posDPPower() const { return m_posDPPower; }
    float posDPFactor() const { return m_posDPFactor; }
    float negDPPower() const { return m_negDPPower; }
    float negDPFactor() const { return m_negDPFactor; }

protected:
    float m_origScalingFactor = 1.0f;            // +0xe0 OrigScalingFactor
    float m_currentScalingFactor = 1.0f;         // +0xe4 CurrentScalingFactor
    float m_specularPower = 4.0f;                // +0xe8 "Specular Power"
    std::array<std::uint8_t, 4> m_color{};       // +0xec B, G, R, A (not set by the constructor)
    float m_scalingDelta = 0.0f;                 // +0xf0 ScalingDelta (per second)
    float m_scaleDeltaSign = 1.0f;               // +0xf4 CurrentScaleDeltaSign
    float m_minScalingFactor = 0.0f;             // +0xf8 MinScalingFactor
    float m_maxScalingFactor = 1.0f;             // +0xfc MaxScalingFactor (also ScalingFactor)
    bool m_pingPong = false;                     // +0x100 ScalingPingPong
    bool m_loop = false;                         // +0x101 ScalingLoop
    bool m_resetPending = false;                 // +0x102
    std::uint32_t m_changeTime = 0;              // +0x104 the game time the animation starts
    std::uint32_t m_changeScalingStartTime = 0;  // +0x108 ChangeScalingStartTime (ms)
    engine::VertexShaderRef* m_shader = nullptr; // +0x10c (a ModifierShaderA, one reference held)
    bool m_bound = false;                        // +0x110
    std::int32_t m_coneAxis = kConeNone;         // +0x114 ConeAxis
    float m_posDPPower = 2.0f;                   // +0x118 PosDPPower
    float m_posDPFactor = 1.0f;                  // +0x11c PosDPFactor
    float m_negDPPower = 2.0f;                   // +0x120 NegDPPower
    float m_negDPFactor = 0.5f;                  // +0x124 NegDPFactor
};

} // namespace ma::game
