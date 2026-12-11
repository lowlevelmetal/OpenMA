#pragma once

// MACameraThird, the player's chase camera (MoeClassInfo 0x0034be00, 0x1c0
// bytes, primary vtable 0x002fc358 with 32 slots, property interface
// 0x002fc350 at +0x20, message receiver 0x002fc348 at +0x24; unit G15,
// local/re/maps/camera.md 4): "Camera - Third Person". Each frame it puts the
// render camera behind and above its target (the player's vehicle): at the
// chased heading and camera angle, at a distance from the look-at point that
// the user's pitch, two collision rays and the ground clearance shorten, and
// looks at the target's focus point. Buildings that block the view turn
// transparent while the view is drawn.
//
// Slots it keeps: MACamera's 2 (through MA 0x000e2300), 3 (MA 0x000e2320),
// 7 (MA 0x000e24c0), 10 (MA 0x000e22f0), 21, 25-28. Slots 16-18 (MA
// 0x000e2330, 0x000e2790, 0x000e2980) are the editor's.

#include "engine/render/MaterialRenderState.h"
#include "engine/scene/SceneQuery.h"
#include "game/camera/MACamera.h"

#include <array>
#include <list>

namespace ma::input {
struct ChannelState;
} // namespace ma::input

namespace ma::engine {
class SceneNode;
} // namespace ma::engine

namespace ma::game {

// The filter of the chase camera's rays (vtable 0x002fc314, one slot; an
// 8-byte object on the stack of MACameraThird::UpdateView).
class CameraRayFilter final : public engine::SceneQueryFilter {
public:
    explicit CameraRayFilter(bool terrainOnly) : m_terrainOnly(terrainOnly) {}

    // slot 0 MA 0x000e2f20 CameraRayFilter::Accept: a node whose owner is an
    // MATerrain; unless terrain only, also one whose owner is an MACorporal
    // with the flag "Forces Camera Up" (0x40000000).
    bool accept(engine::SceneNode* node) override;

    bool terrainOnly() const { return m_terrainOnly; }

private:
    bool m_terrainOnly; // +0x04 (0: terrain and corporals that force the camera up; 1: terrain)
};

class MACameraThird : public MACamera {
public:
    static constexpr float kMinPullDistance = 12.0f;   // MA 0x34be28 (UpdateView)
    static constexpr float kGroundClearance = 2.0f;    // MA 0x34be30
    static constexpr float kHeadingOffsetScale = 0.1f; // MA 0x34be2c (AddHeadingOffset)
    static constexpr float kStaticLookOffset = 40.0f;  // MA 0x2fc344
    static constexpr float kGroundProbeRise = 17.0f;   // MA 0x2fc340
    static constexpr float kGroundProbeLength = 50.0f; // MA 0x2ecc68
    static constexpr float kStepBack = 1.0f;           // MA 0x2e8dc0

    // One building made transparent for a view (0x18 bytes in a list node).
    struct Blocker {
        engine::SceneNode* node = nullptr; // +0x00
        engine::MaterialRenderState state; // +0x04 the node's state before
        bool node250Visible = false;       // +0x14 the building's +0x250 node was visible
        bool node244Visible = false;       // +0x15 the building's +0x244 node was visible
    };

    // MA 0x000e3f00 MACameraThird::MACameraThird: MACamera's; no blockers;
    // focus and look-at 0; Height 100, heading 0, camera angle 45, distance
    // 0, chasing, follow heading (not the torso); Terrain Push Speed 30,
    // pitch limits 50 and -45, pitch rate 65, no user pitch or pull-in; the
    // eight debug inputs bound to channel 0 of the any-pad device; no heading
    // offset; flag 0x8; a fade-in time of 0.25.
    MACameraThird();
    // MA 0x000e4110 MACameraThird::Create (0x1c0 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x000e41c0 MACameraThird::ScalarDeletingDtor, MA
    // 0x000e40a0 MACameraThird::~MACameraThird (the blocker list freed, MA
    // 0x000e3e00 and its copy MA 0x000e3ee0; then MACamera's).
    ~MACameraThird() override;
    // slot 2 (+0x08) MA 0x000e2300 MACameraThird::Validate: MACamera's
    // (shared by the first-person and spiral cameras).
    bool validate(void* context, std::string& error) override;
    // slot 4 (+0x10) MA 0x000e24d0: "Camera - Third Person".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x000e2690 MACameraThird::Activate: the current angle
    // the camera angle; the distance sqrt(Height^2 + (Height / tan(angle))^2)
    // (a tangent of 0 counts as 1); MACamera's; then the debug inputs bound
    // on device 4 (LX, LY, RY, RX, RT, LT, B, the right stick's click).
    bool activate() override;
    // slot 14 (+0x38) MA 0x000e25b0 MACameraThird::CopyFrom: the height,
    // heading, angle, focus, pitch rate and limits, look-at point, push
    // speed, user pitch and pull-in; then MACamera's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x000e22e0 MACameraThird::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 24 (+0x60) MA 0x000e3110 MACameraThird::UpdateView (camera.md
    // 4.3), in the original's order with its float stores.
    void updateView(std::uint32_t dtMs) override;
    // slot 29 (+0x74) MA 0x000e4b30 MACameraThird::OnViewBegin: MACamera's,
    // then MakeBlockersTransparent.
    void onViewBegin() override;
    // slot 30 (+0x78) MA 0x000e3ed0 MACameraThird::OnViewEnd: MACamera's,
    // then RestoreBlockers.
    void onViewEnd() override;
    // slot 31 (+0x7c) MA 0x000e3bb0 MACameraThird::ConfigureForMech: the data
    // overridden for the player's mech type: a minimum pitch of -35, distance
    // 40, focus (0, 10, -2.5), then the type's focus height and distance;
    // half the distance in a 320-wide (split-screen) viewport; the debug
    // reset values taken.
    void configureForSlot() override;

    // --- property interface (+0x20, vtable 0x002fc350) -----------------------
    // slot 0 MA 0x000e4610 (named MACameraThird::SaveAttributes): CameraHeight,
    // CameraHeading, CameraAngle (float), CameraFocus (Vec3),
    // CameraNewMaxPitchRate, CameraMaxPitch, CameraMinPitch, TerrainPushSpeed
    // (float), then MACamera's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x000e4b40 MACameraThird::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- message receiver (+0x24, vtable 0x002fc348) -------------------------
    // slot 0 MA 0x000e2ee0 MACameraThird::HandleMessage: MoeEntity's (MA
    // 0x00120500); a destroyed message (0x66) goes to OnSubjectDestroyed, an
    // input message (0x67) to DebugCameraInput.
    void handleMessage(engine::MoeMsg& msg) override;

    // --- non-virtual ---------------------------------------------------------
    // MA 0x000e24e0 MACameraThird::SetFollowTorso(on): off always works; on
    // only when the target is an MAMech with a torso node.
    bool setFollowTorso(bool on);
    // MA 0x000e2560 MACameraThird::ResetUserPitch
    void resetUserPitch() { m_userPitch = 0.0f; }
    // MA 0x000e2570 MACameraThird::UndoHeadingOffset: the accumulated offset
    // taken off the heading (fmod 360) and forgotten.
    void undoHeadingOffset();
    // MA 0x000e2ae0 MACameraThird::DebugCameraInput: the debug pad's sticks
    // and triggers move the heading, angle, focus and distance; B restores
    // the values ConfigureForMech saved; the right stick's click toggles
    // following the target's heading.
    void debugCameraInput();
    // MA 0x000e2e40 MACameraThird::OnSubjectDestroyed: when the target is
    // pending deletion, each MAInput child is sent a destroyed message.
    void onSubjectDestroyed();
    // MA 0x000e2f80 MACameraThird::AddUserPitch(value): value * rate * frame
    // time added, kept within [min, max].
    void addUserPitch(float value);
    // MA 0x000e3000 MACameraThird::AddHeadingOffset(direction): frame ms *
    // 0.1 * direction added to the heading (fmod 360) and to the offset.
    void addHeadingOffset(float direction);
    // MA 0x000e3060 MACameraThird::GetPlayerMechType: the mech type of the
    // parent player's vehicle template (the game options' choice in single
    // player, the player's loadout template in a network game); 0 when not
    // known.
    std::int32_t playerMechType() const;
    // MA 0x000e3d10 MACameraThird::RestoreBlockers: each blocker gets its
    // state back (and a building its hidden nodes' visibility), then the
    // list is emptied.
    void restoreBlockers();
    // MA 0x000e41e0 MACameraThird::MakeBlockersTransparent: the scene nodes on
    // the stretch of the line from the render camera to the look-at point
    // short of the focus (collected by SceneMgr::CollectSegmentNodes) whose
    // owner is an MACorporal flagged "Transparent When Blocking Camera" and
    // whose blending is opaque or normal are blended with alpha 0.15 (a
    // building's two extra nodes hidden); the old state is kept in the list.
    void makeBlockersTransparent();

    // --- fields ------------------------------------------------------------------
    const std::list<Blocker>& blockers() const { return m_blockers; }
    const Vec3& focus() const { return m_focus; }
    void setFocus(const Vec3& f) { m_focus = f; }
    const Vec3& lookAt() const { return m_lookAt; }
    float height() const { return m_height; }
    void setHeight(float h) { m_height = h; }
    float defaultHeading() const { return m_defaultHeading; }
    void setDefaultHeading(float h) { m_defaultHeading = h; }
    float currentAngle() const { return m_currentAngle; }
    float cameraAngle() const { return m_cameraAngle; }
    void setCameraAngle(float a) { m_cameraAngle = a; }
    float distance() const { return m_distance; }
    void setDistance(float d) { m_distance = d; }
    float targetHeading() const { return m_targetHeading; }
    float currentHeading() const { return m_currentHeading; }
    void setCurrentHeading(float h) { m_currentHeading = h; }
    bool chasing() const { return m_chasing; }
    bool followTorso() const { return m_followTorso; }
    bool followHeading() const { return m_followHeading; }
    void setFollowHeading(bool on) { m_followHeading = on; }
    float terrainPushSpeed() const { return m_terrainPushSpeed; }
    float maxPitch() const { return m_maxPitch; }
    float minPitch() const { return m_minPitch; }
    float pitchRate() const { return m_pitchRate; }
    void setPitch(float maxPitch, float minPitch, float rate) {
        m_maxPitch = maxPitch;
        m_minPitch = minPitch;
        m_pitchRate = rate;
    }
    float userPitch() const { return m_userPitch; }
    void setUserPitch(float p) { m_userPitch = p; }
    float pullIn() const { return m_pullIn; }
    float pullInTarget() const { return m_pullInTarget; }
    float headingOffset() const { return m_headingOffset; }

protected:
    std::list<Blocker> m_blockers;    // +0x12c
    Vec3 m_focus;                     // +0x130 CameraFocus (F: in the target's frame)
    Vec3 m_lookAt;                    // +0x13c the look-at point (UpdateView's output)
    float m_height = 100.0f;          // +0x148 CameraHeight (UpdateView writes sin(angle) * distance)
    float m_defaultHeading = 0.0f;    // +0x14c CameraHeading
    float m_currentAngle = 0.0f;      // +0x150
    float m_cameraAngle = 45.0f;      // +0x154 CameraAngle
    float m_distance = 0.0f;          // +0x158 from the look-at point
    float m_targetHeading = 0.0f;     // +0x15c
    float m_currentHeading = 0.0f;    // +0x160
    bool m_chasing = true;            // +0x164 (the deadband's hysteresis)
    bool m_followTorso = false;       // +0x165
    bool m_followHeading = true;      // +0x166
    float m_terrainPushSpeed = 30.0f; // +0x168 TerrainPushSpeed
    float m_maxPitch = 50.0f;         // +0x16c CameraMaxPitch
    float m_minPitch = -45.0f;        // +0x170 CameraMinPitch
    float m_pitchRate = 65.0f;        // +0x174 CameraNewMaxPitchRate (degrees a second)
    float m_userPitch = 0.0f;         // +0x178
    float m_pullIn = 0.0f;            // +0x17c
    float m_pullInTarget = 0.0f;      // +0x180
    // +0x184..+0x1a0: the debug inputs (LX, LY, RT, LT, RY, RX, B, the right
    // stick's click, in field order).
    std::array<const input::ChannelState*, 8> m_debugInputs{};
    // +0x1a4..+0x1b8: what B restores (ConfigureForMech). The constructor does
    // not set them (OpenMA: 0).
    float m_resetHeading = 0.0f;  // +0x1a4
    float m_resetAngle = 0.0f;    // +0x1a8
    Vec3 m_resetFocus;            // +0x1ac
    float m_resetDistance = 0.0f; // +0x1b8
    float m_headingOffset = 0.0f; // +0x1bc AddHeadingOffset's sum
};

} // namespace ma::game
