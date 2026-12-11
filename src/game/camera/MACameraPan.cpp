#include "game/camera/MACameraPan.h"

#include "core/Scalar.h"
#include "core/Transform.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeMsg.h"
#include "engine/render/VectorOps.h"
#include "engine/scene/SceneNode.h"
#include "engine/sound/SoundMgr.h"
#include "game/ai/MAWaypointGroup.h"
#include "game/camera/MACameraNode.h"
#include "game/entity/MACorporal.h"
#include "game/entity/MADummyObj.h"
#include "game/frontend/MenuInput.h"
#include "game/mech/MAMessages.h"
#include "game/world/World.h"
#include "game/world/terrain/MATerrain.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

namespace {

double frameDt() {
    return engine::gameTimer().frameDt(); // 0x00364600
}

// 1 / Timer::GetFPS(10): the pan camera's time step.
X87 fpsStep() {
    return 1.0 / engine::gameTimer().fps(10); // MA 0x0001eff0
}

// The debug inputs, in field order (+0x220..+0x234).
enum DebugInput { kTurn, kTilt, kRise, kSink, kAlong, kAcross };

// A waypoint's position: its slot 24 (MADummyObj's, MA 0x000d3cb0). OpenMA: a
// stand-in for a class not ported yet has none (the origin).
Vec3 waypointPosition(MoeEntity* waypoint) {
    if (waypoint == nullptr || !waypoint->isKindOf(classId("MADummyObj")))
        return {};
    return static_cast<MADummyObj*>(waypoint)->position();
}

} // namespace

// MA 0x0013de70 MACameraPan::MACameraPan
MACameraPan::MACameraPan() {
    for (const input::ChannelState*& input : m_debugInputs)
        input = menu_input::bind(0, 0); // MA 0x0001c460
    m_flags |= engine::moe_flag::Group;
    m_fadeIn = 1.0f;
    m_fadeOut = 1.0f;
    m_positionEditable = false;
    m_letterBoxed = true;
}

// MA 0x0013e0a0 MACameraPan::Create
std::unique_ptr<MoeEntity> MACameraPan::create() {
    return std::make_unique<MACameraPan>();
}

// MA 0x0013e010 MACameraPan::~MACameraPan, MA 0x0013e150 (scalar deleting)
MACameraPan::~MACameraPan() = default;

// MA 0x0013ca60 MACameraPan::GetClassInfo
const moe::ClassInfo* MACameraPan::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MACameraPan");
    return info;
}

// MA 0x0013e6a0 (named maybe_MACameraPan::PostLoad)
bool MACameraPan::validate(void* context, std::string& error) {
    if (!MAEntity::validate(context, error)) // MA 0x00103f50
        return false;
    if (m_parent != nullptr)
        return true;
    error = "MACameraPan must have a parent";
    return false;
}

// MA 0x0013ca90 (named maybe_MAEntityShared_IsValidParent_13ca90)
bool MACameraPan::isValidParent(MoeEntity* parent) {
    return parent != nullptr; // then MA 0x00070d30 ("true")
}

// MA 0x0013cab0
const char* MACameraPan::typeName() const {
    return "Camera - Pan";
}

// MA 0x0013e170 (named maybe_MACameraPan::Activate)
bool MACameraPan::activate() {
    if (!MACamera::activate()) // MA 0x00140120
        return false;
    m_startHeading = m_heading;
    m_startPitch = m_pitch;
    m_startPosition = m_position;
    m_waypoints = findChildOfClass(classId("MAWaypointGroup")); // MA 0x0006d6f0
    if (m_useSpline && m_waypoints != nullptr) {
        m_points.push_back(m_startPosition);                                               // MA 0x00067c40
        if (!static_cast<const MAWaypointGroup*>(m_waypoints)->collectPositions(m_points)) // MA 0x00177550
            m_useSpline = false;
        if (m_points.size() == 2)
            m_useSpline = false;
        // Twice the Catmull-Rom basis (Evaluate halves the powers of t).
        m_basis.m[0][0] = -1.0f;
        m_basis.m[0][1] = 3.0f;
        m_basis.m[0][2] = -3.0f;
        m_basis.m[0][3] = 1.0f;
        m_basis.m[1][0] = 2.0f;
        m_basis.m[1][1] = -5.0f;
        m_basis.m[1][2] = 4.0f;
        m_basis.m[1][3] = -1.0f;
        m_basis.m[2][0] = -1.0f;
        m_basis.m[2][1] = 0.0f;
        m_basis.m[2][2] = 1.0f;
        m_basis.m[2][3] = 0.0f;
        m_basis.m[3][0] = 0.0f;
        m_basis.m[3][1] = 2.0f;
        m_basis.m[3][2] = 0.0f;
        m_basis.m[3][3] = 0.0f;
    }
    return true;
}

// MA 0x0013ca70 (named MACameraPan::Deactivate)
void MACameraPan::onRemove() {
    if (m_sequenceRunning)
        nextInSequence(); // MA 0x00140630
    MACamera::onRemove(); // MA 0x00140460
}

// MA 0x0013cbe0 MACameraPan::CopyFrom. The original asks
// IsKindOf(MACameraPan) of the source and ignores the answer. OpenMA: the
// fields are copied only from an MACameraPan.
void MACameraPan::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MACameraPan"))) {
        const auto& s = static_cast<const MACameraPan&>(src);
        m_heading = s.m_heading;
        m_pitch = s.m_pitch;
        m_lockTarget = s.m_lockTarget;
        m_focus = s.m_focus;
        m_speed = s.m_speed;
        m_useSpline = s.m_useSpline;
    }
    MACamera::copyFrom(src, keepIdentity); // MA 0x0013f3e0
}

// MA 0x0013d2a0 MACameraPan::HandleMessage
void MACameraPan::handleMessage(engine::MoeMsg& msg) {
    MoeEntity::handleMessage(msg); // MA 0x00120500
    if (msg.type() == MADestroyedMsg::kType)
        onSubjectDestroyed();
    else if (msg.type() == 0x67) // MAInputMsg
        debugCameraInput();
}

// MA 0x0013cec0 MACameraPan::OnSubjectDestroyed
void MACameraPan::onSubjectDestroyed() {
    MoeEntity* target = followTarget(); // slot 25
    if (target == nullptr)
        return;
    const bool gone =
        (target->flags() & engine::moe_flag::PendingDelete) != 0 || target->isKindOf(classId("MABuilding"));
    const MAEntity* unit = asMAEntity(target);
    const bool deadMech = target->isExactly(classId("MAMech")) && unit != nullptr && unit->hitPoints() < 1;
    if (!deadMech && !gone)
        return;
    m_targetDestroyed = true;
    if (target->isKindOf(classId("MACorporal")))
        m_fixedTarget = static_cast<MACorporal*>(target)->position(); // MA 0x000e7700
    unlink();                                                         // MA 0x00070b60
    attachTo(target->parent(), true);                                 // MA 0x00070bc0
}

// MA 0x0013cf70 MACameraPan::DebugCameraInput
void MACameraPan::debugCameraInput() {
    const X87 dt = frameDt();
    // Along and across the heading, 60 units a second: the step's x is
    // rounded once with the position, y and z as products first.
    const auto slide = [this, dt](const Vec3& local) {
        const Vec3 step =
            rotateY(local, static_cast<float>(static_cast<X87>(m_heading) * kDegToRad)); // MA 0x00037d00
        const X87 x = static_cast<X87>(step.x) * dt;
        const float y = static_cast<float>(static_cast<X87>(step.y) * dt);
        const float z = static_cast<float>(static_cast<X87>(step.z) * dt);
        m_position.x = static_cast<float>(x + m_position.x);
        m_position.y = static_cast<float>(static_cast<X87>(y) + m_position.y);
        m_position.z = static_cast<float>(static_cast<X87>(z) + m_position.z);
    };
    if (const float v = m_debugInputs[kAlong]->value; v != 0.0f && math::abs(v) > 0.05f)
        slide(Vec3{0.0f, 0.0f, static_cast<float>(static_cast<X87>(v) * 60.0f)});
    if (const float v = m_debugInputs[kAcross]->value; v != 0.0f && math::abs(v) > 0.05f)
        slide(Vec3{static_cast<float>(static_cast<X87>(v) * 60.0f), 0.0f, 0.0f});
    if (const float v = m_debugInputs[kTurn]->value; v != 0.0f && math::abs(v) > 0.05f)
        m_heading = static_cast<float>(dt * v * 40.0f + m_heading);
    if (const float v = m_debugInputs[kTilt]->value; v != 0.0f && math::abs(v) > 0.05f)
        m_pitch = static_cast<float>(dt * v * 40.0f + m_pitch);
    if (const float v = m_debugInputs[kRise]->value; v != 0.0f && v > 0.05f)
        m_position.y = static_cast<float>(dt * v * 30.0f + m_position.y);
    if (const float v = m_debugInputs[kSink]->value; v != 0.0f && v > 0.05f) {
        const X87 y = m_position.y - static_cast<X87>(v) * dt * 30.0f;
        m_position.y = static_cast<float>(y);
        if (y < 0.0)
            m_position.y = 0.0f;
    }
    const X87 ground = MATerrain::getHeightXZ(m_position.x, m_position.z); // MA 0x000de970
    const X87 low = 5.0f + ground;
    if (m_position.y < low)
        m_position.y = static_cast<float>(low);
    const X87 high = ground + 100.0f;
    if (m_position.y > high)
        m_position.y = static_cast<float>(high);
}

// MA 0x0013d2e0 MACameraPan::MoveToWaypoint
void MACameraPan::moveToWaypoint() {
    if (m_waypoints == nullptr)
        return;
    MoeEntity* waypoint = static_cast<MAWaypointGroup*>(m_waypoints)->currentWaypoint(); // +0xa4
    if (waypoint == nullptr)
        return;
    const Vec3 to = waypointPosition(waypoint); // slot 24 (+0x60)
    Vec3 dir = to - m_position;
    dir.normalize(); // MA 0x00037c50
    const Vec3 velocity = dir * m_speed;
    const X87 step = fpsStep();
    // x rounded once with the position; y and z as products first.
    const X87 dx = static_cast<X87>(velocity.x) * step;
    const float dy = static_cast<float>(static_cast<X87>(velocity.y) * step);
    const float dz = static_cast<float>(static_cast<X87>(velocity.z) * step);
    m_position.x = static_cast<float>(dx + m_position.x);
    m_position.y = static_cast<float>(static_cast<X87>(dy) + m_position.y);
    m_position.z = static_cast<float>(static_cast<X87>(dz) + m_position.z);
    // Past the waypoint the direction to it points back.
    const X87 rx = static_cast<X87>(to.x) - m_position.x;
    const X87 ry = static_cast<X87>(to.y) - m_position.y;
    const X87 rz = static_cast<X87>(to.z) - m_position.z;
    const X87 along = (dir.z * rz + ry * dir.y) + rx * dir.x;
    if (along < 0.0) {
        m_position = to;
        static_cast<MAWaypointGroup*>(m_waypoints)->nextWaypoint(); // MA 0x00177110
    }
}

// MA 0x0013da50 MACameraPan::MoveAlongSpline
void MACameraPan::moveAlongSpline() {
    const auto count = static_cast<std::uint32_t>(m_points.size());
    if (m_segment >= count || m_waypoints == nullptr)
        return;
    const X87 reached = fpsStep() * m_speed + m_travelled;
    float distance = static_cast<float>(reached); // FST: compared unrounded below
    if (reached > m_segmentLength) {
        ++m_segmentsDone;
        ++m_segment;
        if (m_segment >= static_cast<std::uint32_t>(m_points.size())) {
            m_param = 1.0f;
            m_position = evaluate(m_param, m_control);
            return;
        }
        distance = static_cast<float>(static_cast<X87>(distance) - m_segmentLength);
        splineSegment(m_points, m_segment, &m_control); // MA 0x0013d810
        m_segmentLength = static_cast<float>(arcLength(0.0f, 1.0f, kSegmentTolerance));
    }
    m_param = static_cast<float>(paramAtLength(distance, kParamTolerance, &m_travelled));
    m_position = evaluate(m_param, m_control);
}

// MA 0x0013d810 MACameraPan::GetSplineSegment
void MACameraPan::splineSegment(const std::vector<Vec3>& points, std::uint32_t index,
                                CatmullRomSegment* out) {
    if (index == 0)
        return;
    if (index == 1) {
        out->p[0] = points[1];
        out->p[1] = points[0];
        out->p[2] = points[1];
        out->p[3] = points[2];
        return;
    }
    out->p[0] = points[index - 2];
    out->p[1] = points[index - 1];
    out->p[2] = points[index];
    out->p[3] = index == points.size() - 1 ? points[index - 1] : points[index + 1];
}

// MA 0x0013d440 CatmullRom::Evaluate. The weights w = (t^3/2, t^2/2, t/2,
// 1/2) * basis (Matrix4::TransformVec4, MA 0x001f66d0); the sums keep the
// original's register use: x sums unrounded products, rounding after the
// second and third additions; y rounds only the P0 product and the result;
// z rounds every product and every sum.
Vec3 MACameraPan::evaluate(float t, const CatmullRomSegment& s) const {
    const X87 tt = static_cast<X87>(t) * t;
    const float t3 = static_cast<float>(static_cast<X87>(t) * tt * 0.5f);
    const float t2 = static_cast<float>(tt) * 0.5f;
    const float t1 = static_cast<float>(static_cast<X87>(t) * 0.5f);
    const Vec4 w = m_basis.transform(Vec4{t3, t2, t1, 0.5f});
    const auto mul = [](float a, float b) { return static_cast<X87>(a) * b; };
    // x
    const float x1 = static_cast<float>(mul(w.x, s.p[0].x) + mul(w.y, s.p[1].x));
    const float x2 = static_cast<float>(x1 + mul(w.z, s.p[2].x));
    const float x = static_cast<float>(x2 + mul(w.w, s.p[3].x));
    // y
    const float y0 = static_cast<float>(mul(w.x, s.p[0].y));
    const X87 y2 = (y0 + mul(w.y, s.p[1].y)) + mul(w.z, s.p[2].y);
    const float y = static_cast<float>(y2 + mul(w.w, s.p[3].y));
    // z
    const float z0 = static_cast<float>(mul(w.x, s.p[0].z));
    const float z1 = static_cast<float>(mul(w.y, s.p[1].z));
    const float z2 = static_cast<float>(mul(w.z, s.p[2].z));
    const float z3 = static_cast<float>(mul(w.w, s.p[3].z));
    const float zs1 = static_cast<float>(static_cast<X87>(z0) + z1);
    const float zs2 = static_cast<float>(static_cast<X87>(zs1) + z2);
    const float z = static_cast<float>(static_cast<X87>(zs2) + z3);
    return {x, y, z};
}

// MA 0x0013d580 CatmullRom::SegmentLength
X87 MACameraPan::segmentLength(float from, float to, std::int32_t n) const {
    const std::int32_t steps = n - 1;
    const float step = static_cast<float>((static_cast<X87>(to) - from) / steps);
    float t = from;
    float total = 0.0f;
    Vec3 previous = evaluate(from, m_control);
    for (std::int32_t i = steps; i > 0; --i) {
        t = static_cast<float>(static_cast<X87>(t) + step);
        const Vec3 point = evaluate(t, m_control);
        const X87 dx = static_cast<X87>(point.x) - previous.x;
        const X87 dy = static_cast<X87>(point.y) - previous.y;
        const X87 dz = static_cast<X87>(point.z) - previous.z;
        total =
            static_cast<float>(math::sqrtClamped(static_cast<float>((dz * dz + dy * dy) + dx * dx)) + total);
        previous = point;
    }
    return total;
}

// MA 0x0013d660 CatmullRom::ArcLength
X87 MACameraPan::arcLength(float from, float to, float tolerance) const {
    float previous = 0.0f;
    for (std::int32_t n = 5;; n += 3) {
        const float length = static_cast<float>(segmentLength(from, to, n));
        if (math::abs(static_cast<float>(static_cast<X87>(previous) - length)) < tolerance)
            return length;
        previous = length;
    }
}

// MA 0x0013d6d0 CatmullRom::ParamAtLength
X87 MACameraPan::paramAtLength(float length, float tolerance, float* outLength) const {
    float before = 0.0f; // the arc length up to `low`
    float low = 0.0f;
    float high = 1.0f;
    for (;;) {
        const float mid = static_cast<float>((static_cast<X87>(high) + low) * 0.5f);
        const float found = static_cast<float>(arcLength(low, mid, kParamTolerance) + before);
        if (math::abs(static_cast<float>(static_cast<X87>(length) - found)) < tolerance) {
            if (outLength != nullptr)
                *outLength = found;
            return mid;
        }
        if (length < found) {
            high = mid;
        } else {
            before = found;
            low = mid;
        }
    }
}

// MA 0x0013dba0 MACameraPan::UpdateView
void MACameraPan::updateView(std::uint32_t dtMs) {
    if (m_node == nullptr || dtMs == 0)
        return;
    m_previousPosition = m_position;
    if (m_useSpline)
        moveAlongSpline();
    else
        moveToWaypoint();
    MoeEntity* target = followTarget(); // slot 25
    bool turn = true;
    float dx = 0.0f;
    float dy = 0.0f;
    float dz = 0.0f;
    if (m_lockTarget && target != nullptr && target->isKindOf(classId("MACorporal"))) {
        const Vec3 at = static_cast<MACorporal*>(target)->position(); // MA 0x000e7700
        const Vec3 d = engine::vec3Add(at, m_focus) - m_position;     // MA 0x00037bf0, 0x000300e0
        dx = d.x;
        dy = d.y;
        dz = d.z;
    } else if (!m_lockTarget) {
        turn = false;
    } else if (m_targetDestroyed) {
        // The sums are kept unrounded for x and y, rounded for z.
        const X87 sx = static_cast<X87>(m_focus.x) + m_fixedTarget.x;
        const X87 sy = static_cast<X87>(m_focus.y) + m_fixedTarget.y;
        const float sz = static_cast<float>(static_cast<X87>(m_focus.z) + m_fixedTarget.z);
        dx = static_cast<float>(sx - m_position.x);
        dy = static_cast<float>(sy - m_position.y);
        dz = static_cast<float>(static_cast<X87>(sz) - m_position.z);
    } else if (m_position.nearlyEqual(m_previousPosition, kSettled)) { // MA 0x0013d790 Vec3::NearlyEqual
        turn = false;
    } else {
        dx = m_position.x - m_previousPosition.x;
        dy = m_position.y - m_previousPosition.y;
        dz = m_position.z - m_previousPosition.z;
    }
    if (turn) {
        const float yaw = static_cast<float>(math::atan2(dx, dz) * kRadToDeg); // MA 0x001f5ab0
        const float up = -dy;
        const float run = static_cast<float>(
            math::sqrtClamped(static_cast<float>(static_cast<X87>(dz) * dz + static_cast<X87>(dx) * dx)));
        const float pitch = static_cast<float>(math::atan2(up, run) * kRadToDeg);
        if (m_heading != yaw)
            m_heading = static_cast<float>(rotateToward(m_heading, yaw));
        if (m_pitch != pitch)
            m_pitch = static_cast<float>(rotateToward(m_pitch, pitch));
    }
    Transform rotation;
    rotation.setIdentityEuler(); // MA 0x001f56a0
    rotation.setEuler(static_cast<float>(static_cast<X87>(m_heading) * kDegToRad),
                      static_cast<float>(static_cast<X87>(m_pitch) * kDegToRad), 0.0f); // MA 0x001f5580
    m_node->setPosition(m_position);                                                    // slot 12 (+0x30)
    m_node->setRotation(rotation);                                                      // slot 13 (+0x34)
    if (engine::SoundMgr* sound = World::get().soundMgr()) {
        sound->setListenerPosition(&m_position);           // MA 0x0002de90
        sound->setListenerOrientation(m_node->rotation()); // MA 0x0004c210, MA 0x0002df90
    }
}

// MA 0x0013d980 MACameraPan::StartSequence
void MACameraPan::startSequence(std::int32_t slot, const std::vector<std::uint32_t>* list,
                                std::int32_t index) {
    MACamera::startSequence(slot, list, index); // MA 0x001405c0
    m_heading = m_startHeading;
    m_pitch = m_startPitch;
    m_position = m_startPosition;
    m_param = 0.0f;
    m_segmentsDone = 0;
    m_segment = 1;
    m_travelled = 0.0f;
    if (m_waypoints == nullptr)
        return;
    static_cast<MAWaypointGroup*>(m_waypoints)->startRoute(); // MA 0x00177200
    if (m_useSpline) {
        splineSegment(m_points, m_segment, &m_control);
        m_segmentLength = static_cast<float>(arcLength(0.0f, 1.0f, kSegmentTolerance));
    }
}

// MA 0x0013e2b0 MACameraPan::SaveProperties
bool MACameraPan::saveProperties(moe::PropertyBag& bag) {
    bag.set("CameraHeading", Variant::makeFloat(m_heading));
    bag.set("CameraPitch", Variant::makeFloat(m_pitch));
    bag.set("CameraSpeed", Variant::makeFloat(m_speed));
    bag.set("LockTarget", Variant::makeInt32(m_lockTarget ? 1 : 0));
    bag.set("CameraFocus", Variant::makeVec3(m_focus));
    bag.set("DoSpline", Variant::makeInt32(m_useSpline ? 1 : 0));
    return MACamera::saveProperties(bag); // MA 0x00140cb0
}

// MA 0x0013e6f0 MACameraPan::LoadProperties
bool MACameraPan::loadProperties(const moe::PropertyBag& bag) {
    m_heading = bag.get("CameraHeading", Variant::makeFloat(m_heading)).asFloat();
    m_pitch = bag.get("CameraPitch", Variant::makeFloat(m_pitch)).asFloat();
    m_speed = bag.get("CameraSpeed", Variant::makeFloat(m_speed)).asFloat();
    m_lockTarget = bag.get("LockTarget", Variant::makeInt32(m_lockTarget ? 1 : 0)).asInt32() != 0;
    m_focus = bag.get("CameraFocus", Variant::makeVec3(m_focus)).asVec3();
    m_useSpline = bag.get("DoSpline", Variant::makeInt32(m_useSpline ? 1 : 0)).asInt32() != 0;
    return MACamera::loadProperties(bag); // MA 0x00141780
}

} // namespace ma::game
