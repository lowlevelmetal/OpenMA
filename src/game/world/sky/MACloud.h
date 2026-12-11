#pragma once

// MACloud (MoeClassInfo 0x0034c7a4, 0x1a8 bytes, primary vtable 0x00303060
// with 42 slots, scene observer 0x00303044 at +0x98, message receiver
// 0x0030304c at +0x24, property interface 0x00303054 at +0x20; unit G19,
// local/re/maps/world.md 5): a cloud (a particle or billboard model) at a
// random height of its layer that drifts with the level's MAEnvironment wind
// while it is within 500 of player 0's vehicle, jumps 950 upwind between 500
// and 700, and freezes beyond 700. Used by Mission03, Mission09 and
// DES_Frosty.
//
// Slots it keeps from MACorporal: 0, 5, 6, 8, 11-13, 15, 19, 21-41; slot 2
// MA 0x0017ad30 (an ICF copy of MACorporal::Validate), 3 MA 0x00126cd0 (a
// copy of IsValidParent), 10 MA 0x00126ca0 (a jump to OnRemove); the
// receiver's slot 0 MA 0x0011c7e0 is MACorporal::OnMessage followed by a
// parent read it drops (MAPrecipitation's too); the observer's slot 0 MA
// 0x0011c860 is the deleting destructor's thunk. Slots 16-18 (MA 0x0011c770
// DeclareAttributes, 0x0011ca50 SetAttribute, 0x0011cac0 GetAttribute) are
// the editor's.
//
// Frame rate (PLAN 4.11): the cloud moves its corporal node in game frames;
// the node's world matrix is blended between game frames like any other.

#include "core/Math.h"
#include "game/entity/MACorporal.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MACloud : public MACorporal {
public:
    // MA 0x0011c870 MACloud::MACloud: MACorporal's; layer 45 to 50, +0x190 =
    // 1, no wind, +0x1a4 = 500; flag 0x400 cleared; indestructible; not
    // collidable (MoeEntity's, the node's bits when there is a node), no
    // shadow (flags 0x8000 and 0x4000 cleared, the node's), flag 0x1000
    // cleared.
    MACloud();
    // MA 0x0011cd20 MACloud::Create (0x1a8 bytes).
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x00303060 --------------------------------------------
    // slot 1 (+0x04) MA 0x0011c970 (scalar deleting), MA 0x0011c740 (the
    // vtables reset, then MACorporal's destructor MA 0x000eb4c0).
    ~MACloud() override;
    // slot 4 (+0x10) MA 0x0011c800: "Cloud".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x0011cb20 MACloud::Update: see the .cpp.
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x0011c990 MACloud::Activate: MACorporal's; the
    // height drawn from the game's random stream (GameRandom,
    // RandFloatRange(min, max)) and stored as the position's y; then every
    // MAEnvironment among the library root's children gives its wind
    // (GetWind; the last one wins). True.
    bool activate() override;
    // slot 14 (+0x38) MA 0x0011c810 MACloud::CopyFrom: the layer unless
    // keepIdentity, then MACorporal's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0011c730 MACloud::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- property interface (+0x20, vtable 0x00303054) -------------------------
    // slot 0 MA 0x0011cdd0 MACloud::SaveProperties: CloudLayerMinY,
    // CloudLayerMaxY (float), then MACorporal's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x0011cf50 MACloud::LoadProperties: the same keys with the
    // current values as defaults, then MACorporal's.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // The distances of the drift rule (MA 0x00303174, 0x00303178,
    // 0x00303170).
    static constexpr float kDriftRange = 500.0f;
    static constexpr float kFreezeRange = 700.0f;
    static constexpr float kJump = 950.0f;

    float layerMinY() const { return m_layerMinY; }
    float layerMaxY() const { return m_layerMaxY; }
    void setLayer(float minY, float maxY) {
        m_layerMinY = minY;
        m_layerMaxY = maxY;
    }
    float windSpeed() const { return m_windSpeed; }
    const Vec3& windDirection() const { return m_windDirection; }
    // OpenMA (tests): the wind as MAEnvironment::GetWind gives it.
    void setWind(const Vec3& direction, float speed) {
        m_windDirection = direction;
        m_windSpeed = speed;
    }

protected:
    float m_layerMaxY = 50.0f;   // +0x188 CloudLayerMaxY
    float m_layerMinY = 45.0f;   // +0x18c CloudLayerMinY
    std::uint8_t m_byte190 = 1;  // +0x190 (no reader found)
    float m_windSpeed = 0.0f;    // +0x194 MAEnvironment's wind speed
    Vec3 m_windDirection;        // +0x198 MAEnvironment's wind direction
    float m_unknown1a4 = 500.0f; // +0x1a4 (no reader found)
};

} // namespace ma::game
