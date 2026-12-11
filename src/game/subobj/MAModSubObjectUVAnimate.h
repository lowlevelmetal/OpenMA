#pragma once

// MAModSubObjectUVAnimate (MoeClassInfo 0x0034ceac, 0xf8 bytes, vtables
// 0x00308418, 0x0030840c at +0x20, 0x00308404 at +0x24, the node listener
// 0x003083fc at +0xc4; local/re/maps/subobj.md 5.7): binds a
// UVAnimateShader to the meshes of its node and scrolls their UVs at Uspeed
// and Vspeed (waterfalls, conveyor belts, energy fields). The scroll itself
// happens when the meshes are drawn (the shader's Apply).

#include "game/subobj/MAModSubObject.h"

#include <array>
#include <cstdint>
#include <memory>

namespace ma::game {

class UVAnimateShader;

class MAModSubObjectUVAnimate : public MAModSubObject {
public:
    // MA 0x00146930 MAModSubObjectUVAnimate::MAModSubObjectUVAnimate:
    // MAModSubObject's; no shader, not bound, no rebind pending, lit (Unlit
    // off), shader type 0, speeds 1.
    MAModSubObjectUVAnimate();
    // MA 0x00146bf0 MAModSubObjectUVAnimate::Create (0xf8 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00146990 (scalar deleting), MA 0x00146750 (the destructor:
    // the shader released, slot 3); the listener's slot 0 MA 0x00146920.
    ~MAModSubObjectUVAnimate() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (inherited).
    // slot 4 (+0x10) MA 0x00146860 (unnamed): "MAModSubObjectUVAnimate".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x001469b0 (unnamed; OpenMA: Start): the parent's; a
    // new UVAnimateShader of ShaderType (0x2c bytes of the vertex-shader
    // heap) held (slot 2) and a rebind pending.
    bool activate() override;
    // slot 10: MA 0x001440e0 (inherited). slot 11: MA 0x001433e0 (true).
    // slot 14 (+0x38) MA 0x001467e0 (unnamed): unless keepIdentity, a
    // modifier with a shader takes src's (one more reference); then (whatever
    // keepIdentity says) the speeds, Unlit and ShaderType; then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00146740 MAModSubObjectUVAnimate::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00146870 (unnamed): "UV Animate (VS) - Node".
    const char* targetLabel() const override;
    // slot 22 (+0x58) MA 0x001467d0 (unnamed): "Animates an object's
    // material's UVs".
    const char* helpText() const override;
    // slot 23 (+0x5c) MA 0x00146ca0 MAModSubObjectUVAnimate::Update: inside
    // the time window, with a node: the shader bound to its meshes the first
    // time (MA 0x00145f00) and again after a rebind; the shader gets the
    // colour (MA 0x001944b0) and the speeds. True.
    bool isActiveNow() override;
    // +0x24 slot 0: MA 0x0015f970 (inherited).

    // +0x20 slot 0: MA 0x00146d60 MAModSubObjectUVAnimate::SaveProperties
    // (Uspeed, Vspeed float; Unlit, ShaderType uint32), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00147010 MAModSubObjectUVAnimate::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    UVAnimateShader* shader() const { return m_shader; }
    const std::array<std::uint8_t, 4>& colour() const { return m_colour; }
    bool bound() const { return m_bound; }
    bool rebindPending() const { return m_rebindPending; }
    bool unlit() const { return m_unlit; }
    std::uint32_t shaderType() const { return m_shaderType; }
    float uSpeed() const { return m_uSpeed; }
    float vSpeed() const { return m_vSpeed; }

protected:
    std::array<std::uint8_t, 4> m_colour{}; // +0xe0 (MA 0x00145f00's output; not set by the constructor)
    UVAnimateShader* m_shader = nullptr;    // +0xe4 (a reference)
    bool m_bound = false;                   // +0xe8
    bool m_rebindPending = false;           // +0xe9
    bool m_unlit = false;                   // +0xea (key Unlit)
    std::uint32_t m_shaderType = 0;         // +0xec (key ShaderType: 1 unfogged)
    float m_uSpeed = 1.0f;                  // +0xf0 (key Uspeed)
    float m_vSpeed = 1.0f;                  // +0xf4 (key Vspeed)
};

} // namespace ma::game
