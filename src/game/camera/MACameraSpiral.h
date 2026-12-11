#pragma once

// MACameraSpiral (MoeClassInfo 0x0034bdb0, 0x168 bytes, primary vtable
// 0x002fbd38 with 32 slots, property interface 0x002fbd30 at +0x20, message
// receiver 0x002fbd28 at +0x24; unit G15, local/re/maps/camera.md 5): "Camera
// - Spiral", a cut-scene camera that circles its target: the radius, the
// angle and the height grow at their speeds every frame, and it looks at the
// target plus the focus offset. When the target is destroyed the camera
// moves to the target's parent and keeps circling where it was.
//
// Slots it keeps: MACamera's 2 (MA 0x000e2300), 3 (MA 0x000e2320), 7 (MA
// 0x000e24c0), 10 (MA 0x000e22f0), 21, 25, 27, 29-31; slot 28 is MA
// 0x000e0780, a copy of MACamera::NextInSequence. Slots 16-18 (MA 0x000e0600,
// 0x000e08e0, 0x000e0a20) are the editor's.

#include "game/camera/MACamera.h"

namespace ma::game {

class MACameraSpiral : public MACamera {
public:
    // MA 0x000e0830 MACameraSpiral::MACameraSpiral: MACamera's; focus 0,
    // height 5, heading and angle 0, radius 10 (and the current radius 10),
    // angular speed 90, radius speed 10, height speed 5; flag 0x8. (The target
    // position +0x15c is not set; OpenMA: 0.)
    MACameraSpiral();
    // MA 0x000e0cf0 MACameraSpiral::Create (0x168 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x000e08c0 MACameraSpiral::ScalarDeletingDtor, MA
    // 0x000e0590 MACameraSpiral::~MACameraSpiral.
    ~MACameraSpiral() override;
    // slot 2 (+0x08) MA 0x000e2300: MACamera's Validate.
    bool validate(void* context, std::string& error) override;
    // slot 4 (+0x10) MA 0x000e0790: "Camera - Spiral".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x000e05b0 MACameraSpiral::Activate: MACamera's; the
    // target's position; the angle the start angle (+0x140), the height and
    // the radius as loaded.
    bool activate() override;
    // slot 14 (+0x38) MA 0x000e07a0 MACameraSpiral::CopyFrom: the height,
    // heading, focus, radius and the three speeds; then MACamera's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x000e0580 MACameraSpiral::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 24 (+0x60) MA 0x000e0bb0 MACameraSpiral::UpdateView: the target's
    // position; radius += frame time * radius speed; angle += frame time *
    // angular speed; the camera at the target plus (0, 0, radius) turned by
    // the angle, its height += frame time * height speed; it looks at the
    // target plus the focus. The listener takes the position and the render
    // camera's orientation.
    void updateView(std::uint32_t dtMs) override;
    // slot 26 (+0x68) MA 0x000e0730 MACameraSpiral::StartSequence: MACamera's,
    // then the height, radius and angle reset and the target's position.
    void startSequence(std::int32_t slot, const std::vector<std::uint32_t>* list,
                       std::int32_t index) override;

    // --- property interface (+0x20, vtable 0x002fbd30) -----------------------
    // slot 0 MA 0x000e0da0 MACameraSpiral::SaveProperties: CameraHeight,
    // CameraHeading (float), CameraFocus (Vec3), CameraRadius,
    // CameraRadiusSpeed, CameraAngularSpeed, CameraHeightSpeed (float), then
    // MACamera's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x000e1220 MACameraSpiral::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- message receiver (+0x24, vtable 0x002fbd28) -------------------------
    // slot 0 MA 0x000e0b50 MACameraSpiral::HandleMessage: MoeEntity's (MA
    // 0x00120500); on a destroyed message (0x66), when the target is pending
    // deletion, its last position is kept and the camera moves to the end of
    // the target's parent's children.
    void handleMessage(engine::MoeMsg& msg) override;

    const Vec3& focus() const { return m_focus; }
    void setFocus(const Vec3& f) { m_focus = f; }
    float height() const { return m_height; }
    void setHeight(float h) { m_height = h; }
    float heading() const { return m_heading; }
    float startAngle() const { return m_startAngle; }
    float angle() const { return m_angle; }
    float radius() const { return m_radius; }
    void setRadius(float r) { m_radius = r; }
    float currentRadius() const { return m_currentRadius; }
    float angularSpeed() const { return m_angularSpeed; }
    float radiusSpeed() const { return m_radiusSpeed; }
    float heightSpeed() const { return m_heightSpeed; }
    void setSpeeds(float angular, float radius, float height) {
        m_angularSpeed = angular;
        m_radiusSpeed = radius;
        m_heightSpeed = height;
    }
    const Vec3& targetPositionKept() const { return m_target; }

protected:
    Vec3 m_focus;                  // +0x12c CameraFocus
    float m_height = 5.0f;         // +0x138 CameraHeight
    float m_heading = 0.0f;        // +0x13c CameraHeading (loaded and copied; not read)
    float m_startAngle = 0.0f;     // +0x140 (no writer: the angle always starts at 0)
    float m_angle = 0.0f;          // +0x144 degrees
    float m_radius = 10.0f;        // +0x148 CameraRadius
    float m_currentRadius = 10.0f; // +0x14c
    float m_angularSpeed = 90.0f;  // +0x150 CameraAngularSpeed (degrees a second)
    float m_radiusSpeed = 10.0f;   // +0x154 CameraRadiusSpeed
    float m_heightSpeed = 5.0f;    // +0x158 CameraHeightSpeed
    Vec3 m_target;                 // +0x15c the target's position
};

} // namespace ma::game
