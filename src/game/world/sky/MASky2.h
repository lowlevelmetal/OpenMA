#pragma once

// MASky2 (MoeClassInfo 0x0034c77c, 0x1d4 bytes, primary vtable 0x00302da0
// with 42 slots, scene observer 0x00302d88 at +0x98, message receiver
// 0x00302d90 at +0x24, property interface 0x00302d98 at +0x20; unit G19,
// local/re/maps/world.md 4.1): the sky as a corporal, used by most levels.
// Its model is the corporal's (Corporal3DObj); its LoadModel slot makes a
// SkyNode for it instead of a plain scene node, so MACorporal's activation
// gives it the sky node as its scene node. It is indestructible, not
// collidable and casts no shadow, and it never moves its node (its
// SyncModelToBody is "true", and the sky node ignores positions).
//
// Slots it keeps from MACorporal: 0, 5, 6, 8, 12, 13, 15, 19, 22-36, 38-41;
// slot 3 MA 0x00126cd0 (a copy of MACorporal::IsValidParent), 10 MA
// 0x00126ca0 (a jump to MACorporal::OnRemove) and 11 MA 0x000fd3a0 (a jump
// to MACorporal::Preload); the receiver's slot 0 MA 0x00130940 (a copy of
// MACorporal::OnMessage); the observer's slot 0 MA 0x0011ae00 is the
// deleting destructor's thunk. Slots 16-18 (MA 0x0011abd0 DeclareAttributes,
// 0x0011b340 SetAttribute, 0x0011b500 GetAttribute) are the editor's.

#include "core/Math.h"
#include "game/entity/MACorporal.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>

namespace ma::game {

class SkyNode;

class MASky2 : public MACorporal {
public:
    // MA 0x0011ae10 MASky2::MASky2: MACorporal's; offset (0, -50, 0), node
    // scale (1, 1, 1), scale (500, 400, 500), no wind, fog colour 0x50 grey
    // with alpha 0, off, 200 to 500, +0x1c8 = 1, motion speed 1;
    // indestructible, flag 0x8; not collidable (MoeEntity's, the node's
    // bits when there is a node), no shadow (flag 0x8000, the node's), flags
    // 0x400 and 0x4000 cleared; terrain following off when there is a body.
    MASky2();
    // MA 0x0011b6e0 MASky2::Create (0x1d4 bytes).
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x00302da0 --------------------------------------------
    // slot 1 (+0x04) MA 0x0011af70 (scalar deleting), MA 0x0011ab90 (the
    // vtables reset, then MACorporal's destructor MA 0x000eb4c0).
    ~MASky2() override;
    // slot 2 (+0x08) MA 0x0011be80 MASky2::Validate: MACorporal's; then at
    // most one entity of this class in the library ("Only one MASky2 can
    // exist in the database", replacing the error).
    bool validate(void* context, std::string& error) override;
    // slot 4 (+0x10) MA 0x0011abc0: "Sky Object".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x0011adb0 MASky2::Update: the frame step to the sky
    // node, then MAEntity's (slot 21: nothing). No physics, no collisions.
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x0011af90 MASky2::Activate: MACorporal's (which
    // loads the model through slot 37); with a node, its scale kept (+0x194)
    // and its render state made unlit (shading 1). True.
    bool activate() override;
    // slot 14 (+0x38) MA 0x0011b250 MASky2::CopyFrom: every sky setting (the
    // keepIdentity flag is not read), then MACorporal's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0011ab80 MASky2::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00071750 (an ICF "true"): the node is not synced
    // to a body.
    bool syncModelToBody(std::uint32_t dtMs) override {
        (void)dtMs;
        return true;
    }
    // slot 37 (+0x94) MA 0x0011b030 MASky2::CreateSkyNode: without a model
    // path true. With a node already, false. Otherwise a SkyNode added to the
    // scene (static), the model set on it (on failure the node's tree
    // destroyed and false), the scale, offset, fog, the wind direction
    // normalised in place, the motion speed and the wind; then as
    // MACorporal::LoadModel: the corporal observes the node and owns it, the
    // model node is the node, flag 0x1000 set and 0x2000 cleared, the respond
    // states' flag (MoeEntitySubModifier::CountRespond(tree, 1)), InitLights.
    // Answers the AND of the steps.
    bool loadModel() override;

    // --- property interface (+0x20, vtable 0x00302d98) -------------------------
    // slot 0 MA 0x0011b790 MASky2::SaveProperties: SkyTerrainSkyScale,
    // SkyTerrainSkyOffset (vec3), SkyFogColorRed, SkyFogColorGreen,
    // SkyFogColorBlue (uint8), SkyFogOn (int32), SkyFogStart, SkyFogEnd,
    // SkyMotionSpeed (float), SkyWindDirection (vec3), SkyWindSpeed (float),
    // then MACorporal's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x0011bf50 MASky2::LoadProperties: the same keys with the
    // current values as defaults, then MACorporal's.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- non-virtual -------------------------------------------------------------
    // MA 0x0011ade0 (unnamed; OpenMA: MASky2::UpdateSkyTransform): the node's
    // transform update (slot 29) with force false. MACamera::OnViewBegin
    // calls it. OpenMA: nothing without a node (the original calls through
    // +0xa8 unchecked).
    void updateSkyTransform();

    // OpenMA: the sky node when the scene node is still the one
    // CreateSkyNode made (MACorporal may replace it with its disabled
    // marker); null otherwise.
    SkyNode* skyNode() const;

    const Vec3& offset() const { return m_offset; }
    const Vec3& nodeScale() const { return m_nodeScale; }
    const Vec3& skyScale() const { return m_scale; }
    const Vec3& windDirection() const { return m_windDirection; }
    const std::array<std::uint8_t, 4>& fogColour() const { return m_fogColour; }
    bool fogOn() const { return m_fogOn; }
    float fogStart() const { return m_fogStart; }
    float fogEnd() const { return m_fogEnd; }
    float windSpeed() const { return m_windSpeed; }
    float motionSpeed() const { return m_motionSpeed; }

protected:
    Vec3 m_offset{0.0f, -50.0f, 0.0f};                               // +0x188 SkyTerrainSkyOffset
    Vec3 m_nodeScale{1.0f, 1.0f, 1.0f};                              // +0x194 the node's scale (Activate)
    Vec3 m_scale{500.0f, 400.0f, 500.0f};                            // +0x1a0 SkyTerrainSkyScale
    Vec3 m_windDirection;                                            // +0x1ac SkyWindDirection
    std::array<std::uint8_t, 4> m_fogColour{0x50, 0x50, 0x50, 0x00}; // +0x1b8 B, G, R, A (SkyFogColor*)
    bool m_fogOn = false;                                            // +0x1bc SkyFogOn
    float m_fogStart = 200.0f;                                       // +0x1c0 SkyFogStart
    float m_fogEnd = 500.0f;                                         // +0x1c4 SkyFogEnd
    float m_unknown1c8 = 1.0f;                                       // +0x1c8 (no reader found)
    float m_windSpeed = 0.0f;                                        // +0x1cc SkyWindSpeed
    float m_motionSpeed = 1.0f;                                      // +0x1d0 SkyMotionSpeed
    SkyNode* m_skyNode = nullptr;                                    // OpenMA: see skyNode()
};

} // namespace ma::game
