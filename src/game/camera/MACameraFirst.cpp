#include "game/camera/MACameraFirst.h"

#include "core/Transform.h"
#include "engine/bootstrap/Registry.h"
#include "engine/scene/SceneNode.h"
#include "engine/sound/SoundMgr.h"
#include "game/camera/MACameraNode.h"
#include "game/entity/MACorporal.h"
#include "game/mech/MAMech.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

// MA 0x000e18d0 MACameraFirst::MACameraFirst
MACameraFirst::MACameraFirst() {
    m_flags |= engine::moe_flag::Group;
}

// MA 0x000e1d80 MACameraFirst::Create
std::unique_ptr<MoeEntity> MACameraFirst::create() {
    return std::make_unique<MACameraFirst>();
}

// MA 0x000e1730 MACameraFirst::~MACameraFirst, MA 0x000e1930 (scalar deleting)
MACameraFirst::~MACameraFirst() = default;

// MA 0x000e1720 MACameraFirst::GetClassInfo
const moe::ClassInfo* MACameraFirst::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MACameraFirst");
    return info;
}

// MA 0x000e2300 (MACameraThird::Validate, shared)
bool MACameraFirst::validate(void* context, std::string& error) {
    return MACamera::validate(context, error);
}

// MA 0x000e1860
const char* MACameraFirst::typeName() const {
    return "Camera - First Person";
}

// MA 0x000e1750 MACameraFirst::Activate
bool MACameraFirst::activate() {
    return MACamera::activate(); // MA 0x00140120
}

// MA 0x000e1870 MACameraFirst::CopyFrom. The original asks
// IsKindOf(MACameraFirst) of the source and ignores the answer. OpenMA: the
// fields are copied only from an MACameraFirst.
void MACameraFirst::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MACameraFirst"))) {
        const auto& s = static_cast<const MACameraFirst&>(src);
        m_defaultHeading = s.m_defaultHeading;
        m_cameraAngle = s.m_cameraAngle;
        m_offset = s.m_offset;
    }
    MACamera::copyFrom(src, keepIdentity); // MA 0x0013f3e0
}

// MA 0x000e1ad0 MACameraFirst::UpdateView
void MACameraFirst::updateView(std::uint32_t /*dtMs*/) {
    if (m_node == nullptr)
        return;
    MoeEntity* target = followTarget(); // slot 25
    if (target != nullptr && target->isKindOf(classId("MAMover"))) {
        auto* corporal = static_cast<MACorporal*>(target);
        if (target->isKindOf(classId("MAMech"))) {
            m_targetHeading = static_cast<float>(corporal->heading() + m_defaultHeading); // MA 0x000e7760
            m_targetHeading = static_cast<float>(
                (asMech(target) != nullptr ? asMech(target)->torsoTwist() : X87{0}) + m_targetHeading);
        } else {
            m_targetHeading = static_cast<float>(corporal->heading() + m_defaultHeading);
        }
        if (m_currentHeading != m_targetHeading && !m_holdHeading)
            m_currentHeading = static_cast<float>(rotateToward(m_currentHeading, m_targetHeading));
        if (m_currentPitch != m_cameraAngle)
            m_currentPitch = static_cast<float>(rotateToward(m_currentPitch, m_cameraAngle));
        Vec3 at = rotateY(m_offset, static_cast<float>(static_cast<X87>(m_currentHeading) * kDegToRad));
        const Vec3 base = corporal->position(); // MA 0x000e7700
        at.x = static_cast<float>(static_cast<X87>(at.x) + base.x);
        at.y = static_cast<float>(static_cast<X87>(at.y) + base.y);
        at.z = static_cast<float>(static_cast<X87>(at.z) + base.z);
        m_position = at;
    }
    Transform rotation;
    rotation.setIdentityEuler(); // MA 0x001f56a0
    rotation.setEuler(static_cast<float>(static_cast<X87>(m_currentHeading) * kDegToRad),
                      static_cast<float>(static_cast<X87>(m_currentPitch) * kDegToRad),
                      0.0f);         // MA 0x001f5580
    m_node->setPosition(m_position); // slot 12 (+0x30)
    m_node->setRotation(rotation);   // slot 13 (+0x34)
    if (engine::SoundMgr* sound = World::get().soundMgr()) {
        sound->setListenerPosition(&m_position);           // MA 0x0002de90
        sound->setListenerOrientation(m_node->rotation()); // MA 0x0004c210, MA 0x0002df90
    }
}

// MA 0x000e1d00 MACameraFirst::OnViewBegin
void MACameraFirst::onViewBegin() {
    MACamera::onViewBegin(); // MA 0x00140530
    MoeEntity* target = followTarget();
    if (target != nullptr && target->isKindOf(classId("MACorporal"))) {
        if (engine::SceneNode* model = static_cast<MACorporal*>(target)->sceneNode()) // +0xa8
            model->setVisible(false, 1);                                              // MA 0x0004c180
    }
}

// MA 0x000e1d40 MACameraFirst::OnViewEnd
void MACameraFirst::onViewEnd() {
    MACamera::onViewEnd(); // MA 0x001405b0
    MoeEntity* target = followTarget();
    if (target != nullptr && target->isKindOf(classId("MACorporal"))) {
        if (engine::SceneNode* model = static_cast<MACorporal*>(target)->sceneNode())
            model->setVisible(true, 1);
    }
}

// MA 0x000e1e30 MACameraFirst::SaveProperties
bool MACameraFirst::saveProperties(moe::PropertyBag& bag) {
    bag.set("CameraHeading", Variant::makeFloat(m_defaultHeading));
    bag.set("CameraAngle", Variant::makeFloat(m_cameraAngle));
    bag.set("CameraOffset", Variant::makeVec3(m_offset));
    return MACamera::saveProperties(bag); // MA 0x00140cb0
}

// MA 0x000e2060 MACameraFirst::LoadProperties
bool MACameraFirst::loadProperties(const moe::PropertyBag& bag) {
    m_defaultHeading = bag.get("CameraHeading", Variant::makeFloat(m_defaultHeading)).asFloat();
    m_cameraAngle = bag.get("CameraAngle", Variant::makeFloat(m_cameraAngle)).asFloat();
    m_offset = bag.get("CameraOffset", Variant::makeVec3(m_offset)).asVec3();
    return MACamera::loadProperties(bag); // MA 0x00141780
}

} // namespace ma::game
