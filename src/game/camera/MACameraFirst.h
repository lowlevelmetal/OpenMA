#pragma once

// MACameraFirst (MoeClassInfo 0x0034bdd8, 0x150 bytes, primary vtable
// 0x002fbfa8 with 32 slots, property interface 0x002fbf9c at +0x20, message
// receiver 0x002fbf94 at +0x24; unit G15, local/re/maps/camera.md 5): "Camera
// - First Person". It sits at an offset from its target turned by the
// target's heading (with a mech's torso twist), chases that heading and its
// pitch toward the Camera Angle, and hides the target's model while its view
// is drawn. Only a template in retail (Mission01 has one).
//
// Slots it keeps: MACamera's 2 (MA 0x000e2300), 3 (MA 0x000e2320), 7 (MA
// 0x000e24c0), 10 (MA 0x000e22f0), 21, 25-28, 31; its receiver's slot 0 is
// MA 0x000e1840, another copy of MoeEntity's HandleMessage (with the type
// read and dropped). Slots 16-18 (MA 0x000e1760, 0x000e1950, 0x000e1a20) are
// the editor's.

#include "game/camera/MACamera.h"

namespace ma::game {

class MACameraFirst : public MACamera {
public:
    // MA 0x000e18d0 MACameraFirst::MACameraFirst: MACamera's; the offset (0,
    // 10, 0), every angle 0; flag 0x8.
    MACameraFirst();
    // MA 0x000e1d80 MACameraFirst::Create (0x150 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x000e1930 MACameraFirst::ScalarDeletingDtor, MA
    // 0x000e1730 MACameraFirst::~MACameraFirst.
    ~MACameraFirst() override;
    // slot 2 (+0x08) MA 0x000e2300: MACamera's Validate.
    bool validate(void* context, std::string& error) override;
    // slot 4 (+0x10) MA 0x000e1860: "Camera - First Person".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x000e1750 MACameraFirst::Activate: MACamera's.
    bool activate() override;
    // slot 14 (+0x38) MA 0x000e1870 MACameraFirst::CopyFrom: the heading,
    // camera angle and offset; then MACamera's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x000e1720 MACameraFirst::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 24 (+0x60) MA 0x000e1ad0 MACameraFirst::UpdateView: with an MAMover
    // to follow, the target heading is its heading plus the camera's (plus
    // the torso's twist for an MAMech); the heading (unless held) and the
    // pitch chase theirs (RotateToward); the position is the target's plus
    // the offset turned by the heading. The render camera takes the position
    // and the heading and pitch; the listener the position and orientation.
    void updateView(std::uint32_t dtMs) override;
    // slot 29 (+0x74) MA 0x000e1d00 MACameraFirst::OnViewBegin: MACamera's;
    // the target corporal's model hidden.
    void onViewBegin() override;
    // slot 30 (+0x78) MA 0x000e1d40 MACameraFirst::OnViewEnd: MACamera's; the
    // model shown again.
    void onViewEnd() override;

    // --- property interface (+0x20, vtable 0x002fbf9c) -----------------------
    // slot 0 MA 0x000e1e30 MACameraFirst::SaveProperties: CameraHeading,
    // CameraAngle (float), CameraOffset (Vec3), then MACamera's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x000e2060 MACameraFirst::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    const Vec3& offset() const { return m_offset; }
    void setOffset(const Vec3& o) { m_offset = o; }
    float defaultHeading() const { return m_defaultHeading; }
    void setDefaultHeading(float h) { m_defaultHeading = h; }
    float currentPitch() const { return m_currentPitch; }
    float cameraAngle() const { return m_cameraAngle; }
    void setCameraAngle(float a) { m_cameraAngle = a; }
    float targetHeading() const { return m_targetHeading; }
    float currentHeading() const { return m_currentHeading; }

protected:
    Vec3 m_offset{0.0f, 10.0f, 0.0f}; // +0x12c CameraOffset
    float m_defaultHeading = 0.0f;    // +0x138 CameraHeading
    float m_currentPitch = 0.0f;      // +0x13c
    float m_cameraAngle = 0.0f;       // +0x140 CameraAngle (the pitch to chase)
    float m_targetHeading = 0.0f;     // +0x144
    float m_currentHeading = 0.0f;    // +0x148
    float m_unknown14c = 0.0f;        // +0x14c (0; no reader found)
};

} // namespace ma::game
