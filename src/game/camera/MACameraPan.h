#pragma once

// MACameraPan, the cut-scene camera (MoeClassInfo 0x0034cd38, 0x240 bytes,
// primary vtable 0x003070d8 with 32 slots, property interface 0x003070d0 at
// +0x20, message receiver 0x003070c8 at +0x24; unit G15,
// local/re/maps/camera.md 5): "Camera - Pan". It travels the waypoints of an
// MAWaypointGroup child, straight from one to the next or along a
// Catmull-Rom spline through them, at Camera Speed units a second measured
// with the frame rate (1 / Timer::GetFPS(10), not the frame time), and turns
// toward its target (plus the focus offset) or, without one, toward where it
// moves. Letterboxed, with one-second fades, by default.
//
// Slots it keeps: MACamera's 7 (MA 0x000e24c0), 21, 25, 27, 28 (MA
// 0x00140630), 29-31. Slots 16-18 (MA 0x0013cac0, 0x0013cc70, 0x0013cda0) are
// the editor's.

#include "core/Matrix.h"
#include "game/camera/MACamera.h"

#include <array>
#include <vector>

namespace ma::input {
struct ChannelState;
} // namespace ma::input

namespace ma::game {

// The cubic of a spline segment (the functions the maps name CatmullRom::*,
// which work on MACameraPan's basis and control points): four control points
// P0..P3, the curve running from P1 (t = 0) to P2 (t = 1).
struct CatmullRomSegment {
    Vec3 p[4]; // MACameraPan +0x190
};

class MACameraPan : public MACamera {
public:
    static constexpr float kSettled = 0.0002f;         // 0x3951b717 (UpdateView: not moving)
    static constexpr float kRadToDeg = 57.295776f;     // MA 0x2f6cc0
    static constexpr float kSegmentTolerance = 0.005f; // 0x3ba3d70a (ArcLength of a whole segment)
    static constexpr float kParamTolerance = 0.05f;    // 0x3d4ccccd (ParamAtLength)

    // MA 0x0013de70 MACameraPan::MACameraPan: MACamera's; angles, speed,
    // positions, focus and fixed point 0; +0x168 set; not destroyed; no
    // waypoint group, no spline; the basis the identity; six debug inputs
    // bound to channel 0 of the any-pad device; flag 0x8; fade in and out 1;
    // the position not editable; letterboxed. (LockTarget, +0x158, and the
    // control points are not set: OpenMA 0.)
    MACameraPan();
    // MA 0x0013e0a0 MACameraPan::Create (0x240 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x0013e150 MACameraPan::ScalarDeletingDtor, MA
    // 0x0013e010 MACameraPan::~MACameraPan (the point list freed through MA
    // 0x000679b0 and 0x00065e10).
    ~MACameraPan() override;
    // slot 2 (+0x08) MA 0x0013e6a0 (named MACameraPan::PostLoad; it is the
    // Validate slot): MAEntity's; then a parent ("MACameraPan must have a
    // parent").
    bool validate(void* context, std::string& error) override;
    // slot 3 (+0x0c) MA 0x0013ca90 (named MAEntityShared_IsValidParent; shared
    // with MAAIGroup): any parent (then MA 0x00070d30, "true").
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x0013cab0: "Camera - Pan".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x0013e170 (named maybe_MACameraPan::Activate):
    // MACamera's; the heading, pitch and position kept as the start; the
    // first MAWaypointGroup child; with Do Spline and a group, the point
    // list (the start, then the waypoints; no spline when that fails or there
    // are only two points) and the basis (twice the Catmull-Rom matrix).
    bool activate() override;
    // slot 10 (+0x28) MA 0x0013ca70 (named MACameraPan::Deactivate): a running
    // sequence moves on (slot 28), then MACamera's OnRemove.
    void onRemove() override;
    // slot 14 (+0x38) MA 0x0013cbe0 MACameraPan::CopyFrom: the heading,
    // pitch, LockTarget, focus, speed and Do Spline; then MACamera's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0013ca60 MACameraPan::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 24 (+0x60) MA 0x0013dba0 MACameraPan::UpdateView (nothing for a
    // step of 0 ms): the position moved (spline or waypoints); with Lock
    // Target the heading and pitch chase the direction to the target plus the
    // focus (a corporal), to the kept point plus the focus (the target was
    // destroyed), or of the motion (when it moved more than 0.0002 on some
    // axis); the render camera and the listener take the position and the
    // Euler angles.
    void updateView(std::uint32_t dtMs) override;
    // slot 26 (+0x68) MA 0x0013d980 MACameraPan::StartSequence: MACamera's;
    // the start heading, pitch and position back; the path restarted at
    // segment 1 (the group's first waypoint; the spline's first segment and
    // its length).
    void startSequence(std::int32_t slot, const std::vector<std::uint32_t>* list,
                       std::int32_t index) override;

    // --- property interface (+0x20, vtable 0x003070d0) -----------------------
    // slot 0 MA 0x0013e2b0 MACameraPan::SaveProperties: CameraHeading,
    // CameraPitch, CameraSpeed (float), LockTarget (int32), CameraFocus
    // (Vec3), DoSpline (int32), then MACamera's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x0013e6f0 MACameraPan::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- message receiver (+0x24, vtable 0x003070c8) -------------------------
    // slot 0 MA 0x0013d2a0 MACameraPan::HandleMessage: MoeEntity's (MA
    // 0x00120500); a destroyed message (0x66) to OnSubjectDestroyed, an input
    // message (0x67) to DebugCameraInput.
    void handleMessage(engine::MoeMsg& msg) override;

    // --- non-virtual ---------------------------------------------------------
    // MA 0x0013cec0 MACameraPan::OnSubjectDestroyed: when the target is pending
    // deletion or a building, or is exactly an MAMech without hit points, the
    // camera keeps the target's position (a corporal's) as its fixed point and
    // moves to the end of the target's parent's children.
    void onSubjectDestroyed();
    // MA 0x0013cf70 MACameraPan::DebugCameraInput: six debug inputs move the
    // camera (60 units a second along and across its heading, 30 up and
    // down) and turn it (40 degrees a second), kept between 5 and 100 above
    // the terrain. (Nothing binds the inputs past the constructor.)
    void debugCameraInput();
    // MA 0x0013d2e0 MACameraPan::MoveToWaypoint: toward the group's current
    // waypoint at the speed over the frame rate; past it (the direction now
    // points back), the position is the waypoint and the group moves on.
    void moveToWaypoint();
    // MA 0x0013da50 MACameraPan::MoveAlongSpline: the distance along the
    // segment grows by the speed over the frame rate; past the segment's
    // length the next segment starts (its length measured), at the last the
    // parameter is 1; the position is the curve at the parameter for the
    // distance.
    void moveAlongSpline();
    // MA 0x0013d810 MACameraPan::GetSplineSegment(points, index, out): the
    // control points of segment `index` (from point index - 1 to point
    // index): P0 = point index - 2, P1, P2, P3 = point index + 1; at the
    // first segment P0 = point 1 (P1 point 0, P2 point 1, P3 point 2), at
    // the last P3 = point index - 1. Nothing for segment 0.
    static void splineSegment(const std::vector<Vec3>& points, std::uint32_t index, CatmullRomSegment* out);
    // MA 0x0013d440 CatmullRom::Evaluate(out, t, segment): (t^3/2, t^2/2,
    // t/2, 1/2) times the basis, the weights of P0..P3, summed with the
    // original's roundings (each axis differently).
    Vec3 evaluate(float t, const CatmullRomSegment& segment) const;
    // MA 0x0013d580 CatmullRom::SegmentLength(from, to, n): the polyline
    // through n points of the curve between the two parameters.
    X87 segmentLength(float from, float to, std::int32_t n) const;
    // MA 0x0013d660 CatmullRom::ArcLength(from, to, tolerance): segment
    // lengths with 5, 8, 11, ... points until two differ by less than the
    // tolerance.
    X87 arcLength(float from, float to, float tolerance) const;
    // MA 0x0013d6d0 CatmullRom::ParamAtLength(length, tolerance, outLength):
    // the parameter of the current segment whose arc length from 0 is within
    // the tolerance of `length` (bisection); the length found to *outLength.
    X87 paramAtLength(float length, float tolerance, float* outLength) const;

    // --- fields ------------------------------------------------------------------
    float heading() const { return m_heading; }
    void setHeading(float h) { m_heading = h; }
    float pitch() const { return m_pitch; }
    void setPitch(float p) { m_pitch = p; }
    float speed() const { return m_speed; }
    void setSpeed(float s) { m_speed = s; }
    bool lockTarget() const { return m_lockTarget; }
    void setLockTarget(bool on) { m_lockTarget = on; }
    const Vec3& focus() const { return m_focus; }
    void setFocus(const Vec3& f) { m_focus = f; }
    bool targetDestroyed() const { return m_targetDestroyed; }
    const Vec3& fixedTarget() const { return m_fixedTarget; }
    engine::MoeEntity* waypointGroup() const { return m_waypoints; }
    bool useSpline() const { return m_useSpline; }
    void setUseSpline(bool on) { m_useSpline = on; }
    float splineParam() const { return m_param; }
    float segmentLengthMeasured() const { return m_segmentLength; }
    float travelled() const { return m_travelled; }
    const CatmullRomSegment& segment() const { return m_control; }
    std::uint32_t segmentIndex() const { return m_segment; }
    const std::vector<Vec3>& points() const { return m_points; }
    std::vector<Vec3>& points() { return m_points; }
    const Mat44& basis() const { return m_basis; }
    const Vec3& previousPosition() const { return m_previousPosition; }

protected:
    float m_heading = 0.0f;                   // +0x12c CameraHeading (degrees)
    float m_pitch = 0.0f;                     // +0x130 CameraPitch
    float m_speed = 0.0f;                     // +0x134 CameraSpeed (units a second)
    float m_startHeading = 0.0f;              // +0x138
    float m_startPitch = 0.0f;                // +0x13c
    Vec3 m_startPosition;                     // +0x140
    Vec3 m_previousPosition;                  // +0x14c
    bool m_lockTarget = false;                // +0x158 LockTarget (not set by the constructor)
    Vec3 m_focus;                             // +0x15c CameraFocus
    bool m_byte168 = true;                    // +0x168 (set by the constructor; no reader found)
    bool m_targetDestroyed = false;           // +0x169
    Vec3 m_fixedTarget;                       // +0x16c the destroyed target's position
    bool m_byte178 = false;                   // +0x178 (no reader found)
    engine::MoeEntity* m_waypoints = nullptr; // +0x17c the MAWaypointGroup
    bool m_useSpline = false;                 // +0x180 DoSpline
    float m_param = 0.0f;                     // +0x184 the curve's parameter
    float m_segmentLength = 0.0f;             // +0x188 the current segment's arc length
    float m_travelled = 0.0f;                 // +0x18c the distance along it
    CatmullRomSegment m_control;              // +0x190 (not set by the constructor)
    std::int32_t m_segmentsDone = 0;          // +0x1c0
    std::uint32_t m_segment = 0;              // +0x1c4
    std::vector<Vec3> m_points;               // +0x1c8
    Mat44 m_basis;                            // +0x1e0 (the identity until Activate)
    // +0x220..+0x234: the debug inputs (heading, pitch, up, down, along,
    // across).
    std::array<const input::ChannelState*, 6> m_debugInputs{};
};

} // namespace ma::game
