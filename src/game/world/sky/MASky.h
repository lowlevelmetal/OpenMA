#pragma once

// MASky (MoeClassInfo 0x0034caa0, 0x100 bytes, primary vtable 0x00305950
// with 24 slots, property interface 0x00305948 at +0x20, message receiver
// 0x00305940 at +0x24; unit G19, local/re/maps/world.md 4.1): the sky as a
// plain entity ("TerrainSky"), used by Mission02 and the Colosseum and
// Junkyard multiplayer maps. Its Activate makes the SkyNode (the sky model
// following the camera) and hands it the settings; MAEnvironment (unit G18)
// reads and changes its fog (the lightning flash), MACamera::OnViewBegin
// (G15) updates its node's transform when a view begins.
//
// Slots it keeps from MAEntity: 0, 5, 6, 8, 11-13, 15, 19, 21-23; slot 3 is
// MA 0x0012db10 (an ICF "true"). Its receiver's slot 0 is the no-op MA
// 0x00011b30 (written here). Slots 16-18 (MA 0x0012db80 DeclareAttributes,
// 0x0012e720 SetAttribute, 0x0012dfd0 GetAttribute) are the editor's.

#include "core/Math.h"
#include "game/entity/MAEntity.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>

namespace ma::game {

class SkyNode;

class MASky : public MAEntity {
public:
    // MA 0x0012e3c0 MASky::MASky: no node, no model; scale (1, 1, 1), offset
    // 0; fog colour (alpha 1, grey 0.5: 0x0034ffe0), off, 200 to 500; motion
    // speed 1; wind (1, 0, 0) at 0.001; flags 0xa8 set; +0x80 = 1.
    MASky();
    // MA 0x0012e530 MASky::Create (0x100 bytes).
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x00305950 --------------------------------------------
    // slot 1 (+0x04) MA 0x0012e5e0 (scalar deleting), MA 0x0012e4c0
    // MASky::~MASky: the model path freed, then MAEntity's. The node is not
    // destroyed here (Deactivate does it).
    ~MASky() override;
    // slot 2 (+0x08) MA 0x0012e600 MASky::Validate: MAEntity's; then the
    // parent must be the library's root ("MASky parent must be the root
    // node") and the library must hold at most one entity of this class
    // ("Only one MASky can exist in the database"); each message replaces
    // the error.
    bool validate(void* context, std::string& error) override;
    // slot 4 (+0x10) MA 0x0012dd80: "Sky".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x0012db60 MASky::Update: the frame step to the node
    // (SkyNode::SetFrameDtMs), nothing else (not even MAEntity's).
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x0012ddf0 MASky::Activate: MAEntity's; the node made
    // and added to the scene (static) unless there is one; the model set;
    // only when both worked: the scale, the offset, the fog (its colour
    // packed, ColorF::ToPackedARGB), the wind direction normalised in place,
    // the motion speed and the wind. Answers the AND of every step.
    bool activate() override;
    // slot 10 (+0x28) MA 0x0012db20 MASky::Deactivate: MAEntity's (a no-op),
    // then the node's tree destroyed (slot 4) and forgotten.
    void onRemove() override;
    // slot 14 (+0x38) MA 0x0012e950 MASky::CopyFrom: every setting (the
    // keepIdentity flag is not read), then MAEntity's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0012db00 MASky::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- message receiver (+0x24, vtable 0x00305940) ----------------------------
    // slot 0 MA 0x00011b30: nothing (MoeEntity's reads the message's type
    // only).
    void handleMessage(engine::MoeMsg& msg) override { (void)msg; }

    // --- property interface (+0x20, vtable 0x00305948) -------------------------
    // slot 0 MA 0x0012ea50 MASky::SaveProperties: TerrainSky (string),
    // TerrainSkyScale, TerrainSkyOffset (vec3), FogColorRed, FogColorGreen,
    // FogColorBlue (uint8, ftol of the colour times 255), FogOn (int32),
    // FogStart, FogEnd, MotionSpeed (float), WindDirection (vec3), WindSpeed
    // (float). True; MAEntity's keys are not saved.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x0012f1c0 MASky::LoadProperties: the same keys (the colour
    // bytes read with the current colour's bytes as defaults, then stored as
    // byte / 255; the alpha is kept). True; MAEntity's keys are not read.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- non-virtual -------------------------------------------------------------
    // MA 0x0012dd90 (unnamed; OpenMA: MASky::UpdateSkyTransform): the node's
    // transform update (slot 29) with force false. MACamera::OnViewBegin
    // calls it. OpenMA: nothing without a node (the original calls through
    // it unchecked).
    void updateSkyTransform();
    // MA 0x0012dda0 MASky::GetFog(on, colour, start, end): the fog settings,
    // the colour as four floats (alpha, red, green, blue).
    void getFog(bool* on, float* colour, float* start, float* end) const;
    // MA 0x0012e200 MASky::GetFogColorPacked: the colour's bytes as
    // ColorF::ToPackedARGB packs it (inline), in memory order (byte 0 the low
    // byte: blue).
    std::array<std::uint8_t, 4> fogColorPacked() const;
    // MA 0x0012e290 MASky::SetFogColorPacked(packed): the colour from the
    // packed ARGB value (ColorF::FromPackedRGBA), then the node's fog with
    // the value's bytes. OpenMA: the node's part needs a node.
    void setFogColorPacked(std::uint32_t packed);
    // MA 0x0012e2f0 MASky::SetFog(on, alpha, red, green, blue, start, end):
    // the settings stored, then the node's fog with the colour packed (as
    // ToPackedARGB, inline). OpenMA: the node's part needs a node.
    void setFog(bool on, const std::array<float, 4>& colour, float start, float end);

    SkyNode* skyNode() const { return m_node; }
    const std::string& modelPath() const { return m_modelPath; }
    const Vec3& skyScale() const { return m_scale; }
    const Vec3& offset() const { return m_offset; }
    const std::array<float, 4>& fogColour() const { return m_fogColour; }
    bool fogOn() const { return m_fogOn; }
    float fogStart() const { return m_fogStart; }
    float fogEnd() const { return m_fogEnd; }
    float motionSpeed() const { return m_motionSpeed; }
    const Vec3& windDirection() const { return m_windDirection; }
    float windSpeed() const { return m_windSpeed; }

protected:
    SkyNode* m_node = nullptr;      // +0x98 (in the scene; destroyed by Deactivate)
    std::string m_modelPath;        // +0x9c TerrainSky
    Vec3 m_scale{1.0f, 1.0f, 1.0f}; // +0xa8 TerrainSkyScale
    Vec3 m_offset;                  // +0xb4 TerrainSkyOffset
    // +0xc0-+0xcf: no writer or reader found.
    std::array<float, 4> m_fogColour{1.0f, 0.5f, 0.5f, 0.5f}; // +0xd0 alpha, red, green, blue (0x0034ffe0)
    bool m_fogOn = false;                                     // +0xe0 FogOn
    float m_fogStart = 200.0f;                                // +0xe4 FogStart
    float m_fogEnd = 500.0f;                                  // +0xe8 FogEnd
    float m_motionSpeed = 1.0f;                               // +0xec MotionSpeed
    Vec3 m_windDirection{1.0f, 0.0f, 0.0f};                   // +0xf0 WindDirection
    float m_windSpeed = 0.001f;                               // +0xfc WindSpeed (0x3a83126f)
};

} // namespace ma::game
