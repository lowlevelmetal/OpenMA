#pragma once

// MAModSubObjectTreeRustle (MoeClassInfo 0x0034d130, 0x108 bytes, vtables
// 0x0030acb0, 0x0030aca8 at +0x20, 0x0030aca0 at +0x24, the node listener
// 0x0030ac98 at +0xc4; local/re/maps/subobj.md 5.7): sways a tree in the
// wind with a vertex shader (TreeRustleShader, unit G23). On activation it
// makes the shader; the first update gives it to every mesh of the bound
// Object3D, and each update feeds it the node's world position and the
// modifier's frequency, stiffness, sway, ramp distance and brightness range.
// It has no time window. (15 instances in the shipped trees.)

#include "core/Math.h"
#include "game/subobj/MAModSubObject.h"

#include <cstdint>
#include <memory>

namespace ma::engine {
class VertexShaderRef;
}

namespace ma::game {

class MAModSubObjectTreeRustle : public MAModSubObject {
public:
    // MA 0x00158070 MAModSubObjectTreeRustle::MAModSubObjectTreeRustle:
    // MAModSubObject's; frequency 2.5, stiffness 40, sway (4, 0.1, 4), ramp
    // distance 3, brightness 77..128, no shader, the meshes not given it.
    MAModSubObjectTreeRustle();
    // MA 0x00158370 MAModSubObjectTreeRustle::Create (0x108 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00158420 (scalar deleting), MA 0x00158110 (the destructor:
    // the shader's reference released); the listener's slot 0 MA 0x00158360.
    ~MAModSubObjectTreeRustle() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (inherited).
    // slot 4: MA 0x00122450, "MAModSubObject" (inherited).
    // slot 9 (+0x24) MA 0x00158440 MAModSubObjectTreeRustle::Reset: the
    // parent's; then a new TreeRustleShader (from the "GraphRend\VertexShaders"
    // heap), referenced. True.
    bool activate() override;
    // slot 10 (+0x28) MA 0x00158780 MAModSubObjectTreeRustle::OnRemove: when
    // the meshes have the shader, a bound Object3D's meshes are given none
    // and the parent's runs; a node that is missing or not an Object3D skips
    // the parent's too (as the original does).
    void onRemove() override;
    // slot 14 (+0x38) MA 0x001582d0 (unnamed): the frequency, stiffness,
    // sway, ramp distance and brightness range (whatever keepIdentity says),
    // then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00158060 MAModSubObjectTreeRustle::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x001582c0 (unnamed): "Tree Rustle (VS) - Node".
    const char* targetLabel() const override;
    // slot 22 (+0x58) MA 0x00158100 (unnamed): "Simulates tree rustling on the
    // sub object".
    const char* helpText() const override;
    // slot 23 (+0x5c) MA 0x001587f0 MAModSubObjectTreeRustle::Update: with a
    // bound Object3D: the first time each of its meshes gets the shader;
    // then the shader takes the node's world position, the stiffness, the
    // frequency, the sway, the ramp distance and the minimum and maximum
    // brightness. True. (No time window.)
    bool isActiveNow() override;

    // +0x20 slot 0: MA 0x00158910 MAModSubObjectTreeRustle::SaveProperties
    // (RustleFrequency, RustleStiffness, RustleScaleX/Y/Z, RampDistance,
    // MinBrightness, MaxBrightness; float), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00158e30 MAModSubObjectTreeRustle::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    bool meshesBound() const { return m_meshesBound; }
    float rustleFrequency() const { return m_rustleFrequency; }
    float rustleStiffness() const { return m_rustleStiffness; }
    const Vec3& rustleScale() const { return m_rustleScale; }
    float rampDistance() const { return m_rampDistance; }
    float minBrightness() const { return m_minBrightness; }
    float maxBrightness() const { return m_maxBrightness; }
    engine::VertexShaderRef* shader() const { return m_shader; }

protected:
    bool m_meshesBound = false;                  // +0xe0
    float m_rustleFrequency = 2.5f;              // +0xe4 (key RustleFrequency)
    float m_rustleStiffness = 40.0f;             // +0xe8 (key RustleStiffness)
    Vec3 m_rustleScale{4.0f, 0.1f, 4.0f};        // +0xec (keys RustleScaleX, Y, Z)
    float m_rampDistance = 3.0f;                 // +0xf8 (key RampDistance)
    float m_minBrightness = 77.0f;               // +0xfc (key MinBrightness)
    float m_maxBrightness = 128.0f;              // +0x100 (key MaxBrightness)
    engine::VertexShaderRef* m_shader = nullptr; // +0x104 (a TreeRustleShader)
};

} // namespace ma::game
