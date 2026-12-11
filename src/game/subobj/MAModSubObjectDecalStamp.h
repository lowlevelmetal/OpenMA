#pragma once

// MAModSubObjectDecalStamp (MoeClassInfo 0x0034ced4, 0x158 bytes, vtables
// 0x00308720, 0x00308718 at +0x20, 0x00308710 at +0x24, the node listener
// 0x00308708 at +0xc4; local/re/maps/subobj.md 5.7, fx.md 9.6, 10): on the
// first frame of its time window, stamps a decal conforming to the terrain
// below the bound node (scorch marks, craters, blood of the elementals) with
// a copy of its material, at a random angle; afterwards the decal follows
// the node (Translate) and its colour, size and blend move from their start
// to their end values at their rates.
//
// The colour step of later frames converts the stepped channels back to
// bytes with 225 where the first stamp and the loaders use 255 (the
// original's constant 0x00308704; kept), and only the red, green and blue
// channels have rates: the colours' alpha is never used.

#include "core/Math.h"
#include "game/subobj/MAModSubObject.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>

namespace ma::engine {
class mgMaterialBase;
}

namespace ma::game {

class ConformingTerrainDecal; // unit G09

class MAModSubObjectDecalStamp : public MAModSubObject {
public:
    // The colour scales: to bytes at the stamp (0x002e8518), at the later
    // steps (0x00308704), and from bytes (0x002e97f4).
    static constexpr float kToByte = 255.0f;
    static constexpr float kToByteStep = 225.0f;
    static constexpr float kFromByte = 0.003921569f;
    // The stamp's ray starts this far above the node, or 1 above the terrain
    // when that is higher (0x002e8548, 0x002e8dc0); the random angle's range
    // (0x43b40000).
    static constexpr float kRayLift = 10.0f;
    static constexpr float kTerrainLift = 1.0f;
    static constexpr float kMaxAngle = 360.0f;

    // MA 0x00147d90 MAModSubObjectDecalStamp::MAModSubObjectDecalStamp:
    // MAModSubObject's; no material, no decal, no stamp pending; size 1 to
    // 50 at 100 per second, blend 1 to 1 at 100 per second, colours (1, 1, 1,
    // 1) to (1, 1, 0, 0) (a, r, g, b; 0x0034fff0) without a transition; not
    // following the node.
    MAModSubObjectDecalStamp();
    // MA 0x00147f40 MAModSubObjectDecalStamp::Create (0x158 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00147ff0 (scalar deleting), MA 0x00147ed0 (the
    // destructor); the listener's slot 0 MA 0x00147ec0.
    ~MAModSubObjectDecalStamp() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (inherited).
    // slot 4 (+0x10) MA 0x00147350 (unnamed): "MAModSubObjectDecalStamp".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x00147580 MAModSubObjectDecalStamp::Reset: the
    // parent's; a stamp pending, the ray pointing down; the renderer finds
    // the material by name (false when it does not, or does not clone) and
    // the modifier keeps a copy of it; with a colour transition the red,
    // green and blue rates are |final - start| / transition (MA 0x00147540).
    bool activate() override;
    // slot 10 (+0x28) MA 0x00147310 (unnamed): the material released and
    // the decal deleted (its slot 0); then the parent's.
    void onRemove() override;
    // slot 11 (+0x2c) MA 0x00147880 (unnamed): a named material is found by
    // the renderer (Renderer::Get) and kept; false when it is not. And'ed
    // with the parent's (true).
    bool preActivate() override;
    // slot 14 (+0x38) MA 0x00148290 (unnamed): the material name, sizes,
    // blends, transition, colours and Translate (whatever keepIdentity
    // says), then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00147300 MAModSubObjectDecalStamp::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00147530 (unnamed): "Decal Stamp".
    const char* targetLabel() const override;
    // slot 22: MA 0x00069c50 (no description, inherited).
    // slot 23 (+0x5c) MA 0x00147940 MAModSubObjectDecalStamp::Update: inside
    // the time window and outside the editor, with a bound node: the first
    // frame stamps (the node's transforms updated; a ray straight down from
    // max(y + 10, terrain + 1) above the node; DecalMgr::StampConforming
    // with the terrain entity, the material, the start size and
    // RandFloatRange(0, 360) from the game RNG; the material's alpha set to
    // the blend start and its diffuse to the start colour; the decal's size
    // set); later frames with a decal follow the node (Translate) and step
    // the colour, the size and the blend (MA 0x001478d0), each animation
    // switched off once it arrives. True.
    bool isActiveNow() override;
    // +0x24 slot 0: MA 0x00120940 (inherited).

    // +0x20 slot 0: MA 0x00148380 MAModSubObjectDecalStamp::SaveProperties
    // (Material; ScaleStart, ScaleEnd, ScaleDelta, BlendStart, BlendEnd,
    // BlendDelta, ColorTransition float; ColorStart, ColorFinal packed ARGB
    // uint32; Translate int32), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00148b00 MAModSubObjectDecalStamp::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x001478d0 MAModSubObjectDecalStamp::StepToward(value, start, end,
    // rate): towards end by frameDt * rate (the direction from start to
    // end; nothing when they are equal); reaching or passing end (the
    // unrounded sum compared) sets end and answers true.
    static bool stepToward(float& value, float start, float end, float rate);
    // MA 0x00147540 (unnamed; OpenMA: Rate): 0 for a zero time, otherwise
    // |(float)(b - a)| / time, unrounded.
    static X87 rate(float a, float b, float time);

    engine::mgMaterialBase* material() const { return m_material; }
    const std::string& materialName() const { return m_materialName; }
    bool stampPending() const { return m_stampPending; }
    const Vec3& rayDirection() const { return m_rayDirection; }
    float scaleStart() const { return m_scaleStart; }
    float scaleEnd() const { return m_scaleEnd; }
    float scaleDelta() const { return m_scaleDelta; }
    float blendStart() const { return m_blendStart; }
    float blendEnd() const { return m_blendEnd; }
    float blendDelta() const { return m_blendDelta; }
    const std::array<float, 4>& colorStart() const { return m_colorStart; }
    const std::array<float, 4>& colorFinal() const { return m_colorFinal; }
    float colorTransition() const { return m_colorTransition; }
    const std::array<float, 3>& colorRates() const { return m_colorRates; }
    bool translate() const { return m_translate; }
    ConformingTerrainDecal* decal() const { return m_decal; }

protected:
    engine::mgMaterialBase* m_material = nullptr;              // +0xe0 (a reference)
    std::string m_materialName;                                // +0xe4 (key Material)
    bool m_stampPending = false;                               // +0xf0
    Vec3 m_rayDirection{};                                     // +0xf4 (Reset: 0, -1, 0)
    float m_scaleStart = 1.0f;                                 // +0x104 (key ScaleStart)
    float m_scaleEnd = 50.0f;                                  // +0x108 (key ScaleEnd)
    float m_scaleDelta = 100.0f;                               // +0x10c (key ScaleDelta)
    float m_blendStart = 1.0f;                                 // +0x114 (key BlendStart)
    float m_blendEnd = 1.0f;                                   // +0x118 (key BlendEnd)
    float m_blendDelta = 100.0f;                               // +0x11c (key BlendDelta)
    std::array<float, 4> m_colorStart{1.0f, 1.0f, 1.0f, 1.0f}; // +0x120 (a, r, g, b; key ColorStart)
    std::array<float, 4> m_colorFinal{1.0f, 1.0f, 0.0f, 0.0f}; // +0x130 (key ColorFinal)
    float m_colorTransition = 0.0f;                            // +0x140 (key ColorTransition)
    std::array<float, 3> m_colorRates{};                       // +0x144 (r, g, b per second)
    bool m_translate = false;                                  // +0x150 (key Translate)
    ConformingTerrainDecal* m_decal = nullptr;                 // +0x154 (owned)
};

} // namespace ma::game
