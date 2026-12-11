#include "game/camera/MACameraSpiral.h"

#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeMsg.h"
#include "engine/scene/SceneNode.h"
#include "engine/sound/SoundMgr.h"
#include "game/camera/MACameraNode.h"
#include "game/mech/MAMessages.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

// MA 0x000e0830 MACameraSpiral::MACameraSpiral
MACameraSpiral::MACameraSpiral() {
    m_flags |= engine::moe_flag::Group;
}

// MA 0x000e0cf0 MACameraSpiral::Create
std::unique_ptr<MoeEntity> MACameraSpiral::create() {
    return std::make_unique<MACameraSpiral>();
}

// MA 0x000e0590 MACameraSpiral::~MACameraSpiral, MA 0x000e08c0 (scalar deleting)
MACameraSpiral::~MACameraSpiral() = default;

// MA 0x000e0580 MACameraSpiral::GetClassInfo
const moe::ClassInfo* MACameraSpiral::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MACameraSpiral");
    return info;
}

// MA 0x000e2300 (MACameraThird::Validate, shared)
bool MACameraSpiral::validate(void* context, std::string& error) {
    return MACamera::validate(context, error);
}

// MA 0x000e0790
const char* MACameraSpiral::typeName() const {
    return "Camera - Spiral";
}

// MA 0x000e05b0 MACameraSpiral::Activate
bool MACameraSpiral::activate() {
    if (!MACamera::activate()) // MA 0x00140120
        return false;
    targetPosition(&m_target); // MA 0x0013f390
    m_angle = m_startAngle;
    m_position.y = m_height;
    m_currentRadius = m_radius;
    return true;
}

// MA 0x000e0730 MACameraSpiral::StartSequence
void MACameraSpiral::startSequence(std::int32_t slot, const std::vector<std::uint32_t>* list,
                                   std::int32_t index) {
    MACamera::startSequence(slot, list, index); // MA 0x001405c0
    m_position.y = m_height;
    m_currentRadius = m_radius;
    m_angle = m_startAngle;
    targetPosition(&m_target);
}

// MA 0x000e07a0 MACameraSpiral::CopyFrom. The original asks
// IsKindOf(MACameraSpiral) of the source and ignores the answer. OpenMA:
// the fields are copied only from an MACameraSpiral.
void MACameraSpiral::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MACameraSpiral"))) {
        const auto& s = static_cast<const MACameraSpiral&>(src);
        m_height = s.m_height;
        m_heading = s.m_heading;
        m_focus = s.m_focus;
        m_radius = s.m_radius;
        m_radiusSpeed = s.m_radiusSpeed;
        m_angularSpeed = s.m_angularSpeed;
        m_heightSpeed = s.m_heightSpeed;
    }
    MACamera::copyFrom(src, keepIdentity); // MA 0x0013f3e0
}

// MA 0x000e0bb0 MACameraSpiral::UpdateView
void MACameraSpiral::updateView(std::uint32_t /*dtMs*/) {
    if (m_node == nullptr)
        return;
    targetPosition(&m_target); // MA 0x0013f390
    const X87 dt = engine::gameTimer().frameDt();
    m_currentRadius = static_cast<float>(dt * m_radiusSpeed + m_currentRadius);
    // The angle is stored, and turned to radians from the sum before its
    // rounding (FST).
    const X87 angle = dt * m_angularSpeed + m_angle;
    m_angle = static_cast<float>(angle);
    const Vec3 arm = rotateY(Vec3{0.0f, 0.0f, m_currentRadius}, static_cast<float>(angle * kDegToRad));
    m_position.x = static_cast<float>(static_cast<X87>(arm.x) + m_target.x);
    m_position.y = static_cast<float>(dt * m_heightSpeed + m_position.y);
    m_position.z = static_cast<float>(static_cast<X87>(arm.z) + m_target.z);
    m_node->setPosition(m_position); // slot 12 (+0x30)
    const Vec3 lookAt{static_cast<float>(static_cast<X87>(m_focus.x) + m_target.x),
                      static_cast<float>(static_cast<X87>(m_focus.y) + m_target.y),
                      static_cast<float>(static_cast<X87>(m_focus.z) + m_target.z)};
    m_node->lookAt(lookAt); // MA 0x00056850
    if (engine::SoundMgr* sound = World::get().soundMgr()) {
        sound->setListenerPosition(&m_position);           // MA 0x0002de90
        sound->setListenerOrientation(m_node->rotation()); // MA 0x0004c210, MA 0x0002df90
    }
}

// MA 0x000e0b50 MACameraSpiral::HandleMessage
void MACameraSpiral::handleMessage(engine::MoeMsg& msg) {
    MoeEntity::handleMessage(msg); // MA 0x00120500
    if (msg.type() != MADestroyedMsg::kType)
        return;
    MoeEntity* target = followTarget(); // slot 25
    if (target == nullptr || (target->flags() & engine::moe_flag::PendingDelete) == 0)
        return;
    targetPosition(&m_target);
    unlink();                         // MA 0x00070b60
    attachTo(target->parent(), true); // MA 0x00070bc0
}

// MA 0x000e0da0 MACameraSpiral::SaveProperties
bool MACameraSpiral::saveProperties(moe::PropertyBag& bag) {
    bag.set("CameraHeight", Variant::makeFloat(m_height));
    bag.set("CameraHeading", Variant::makeFloat(m_heading));
    bag.set("CameraFocus", Variant::makeVec3(m_focus));
    bag.set("CameraRadius", Variant::makeFloat(m_radius));
    bag.set("CameraRadiusSpeed", Variant::makeFloat(m_radiusSpeed));
    bag.set("CameraAngularSpeed", Variant::makeFloat(m_angularSpeed));
    bag.set("CameraHeightSpeed", Variant::makeFloat(m_heightSpeed));
    return MACamera::saveProperties(bag); // MA 0x00140cb0
}

// MA 0x000e1220 MACameraSpiral::LoadProperties
bool MACameraSpiral::loadProperties(const moe::PropertyBag& bag) {
    m_height = bag.get("CameraHeight", Variant::makeFloat(m_height)).asFloat();
    m_heading = bag.get("CameraHeading", Variant::makeFloat(m_heading)).asFloat();
    m_focus = bag.get("CameraFocus", Variant::makeVec3(m_focus)).asVec3();
    m_radius = bag.get("CameraRadius", Variant::makeFloat(m_radius)).asFloat();
    m_radiusSpeed = bag.get("CameraRadiusSpeed", Variant::makeFloat(m_radiusSpeed)).asFloat();
    m_angularSpeed = bag.get("CameraAngularSpeed", Variant::makeFloat(m_angularSpeed)).asFloat();
    m_heightSpeed = bag.get("CameraHeightSpeed", Variant::makeFloat(m_heightSpeed)).asFloat();
    return MACamera::loadProperties(bag); // MA 0x00141780
}

} // namespace ma::game
