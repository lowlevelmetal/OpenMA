#include "game/subobj/MAModSubObjRotSnap.h"

#include "core/Scalar.h"
#include "core/Transform.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/scene/SceneNode.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::SceneNode;
using moe::Variant;

// MA 0x0014c4f0 MAModSubObjRotSnap::MAModSubObjRotSnap
MAModSubObjRotSnap::MAModSubObjRotSnap() = default;

// MA 0x0014c860 MAModSubObjRotSnap::Create
std::unique_ptr<MoeEntity> MAModSubObjRotSnap::create() {
    return std::make_unique<MAModSubObjRotSnap>();
}

// MA 0x0014c550 (scalar deleting), MA 0x0014c310 (the destructor), the
// listener's MA 0x0014c4e0
MAModSubObjRotSnap::~MAModSubObjRotSnap() = default;

// MA 0x0014c340 (unnamed)
const char* MAModSubObjRotSnap::typeName() const {
    return "SubObject Snap Rotation";
}

// MA 0x0014c6d0 (unnamed). The easing keeps the original's x87 rounding
// points: the x step rounds (rest - current) * speed and then that times
// frameDt to float, the y step rounds only the product with frameDt, the z
// step rounds the difference first and nothing after.
void MAModSubObjRotSnap::update(std::uint32_t dtMs) {
    MAModSubObject::update(dtMs); // MA 0x00122570
    if (shouldRun() || !m_snapped) // slot 24 (+0x60)
        return;
    const X87 speed = m_snapSpeed;
    const X87 dt = engine::gameTimer().frameDt(); // the double at 0x00364600
    const X87 dx = X87(m_restAngles.x) - X87(m_current.x);
    const X87 dy = X87(m_restAngles.y) - X87(m_current.y);
    const float dz = static_cast<float>(X87(m_restAngles.z) - X87(m_current.z));
    const float stepX = static_cast<float>(X87(static_cast<float>(dx * speed)) * dt);
    const float stepY = static_cast<float>(dy * speed * dt);
    const X87 stepZ = X87(dz) * speed * dt;
    m_current.x = static_cast<float>(X87(stepX) + X87(m_current.x));
    m_current.y = static_cast<float>(X87(stepY) + X87(m_current.y));
    m_current.z = static_cast<float>(stepZ + X87(m_current.z));
    const X87 ex = X87(m_restAngles.x) - X87(m_current.x);
    const X87 ey = X87(m_restAngles.y) - X87(m_current.y);
    const X87 ez = X87(m_restAngles.z) - X87(m_current.z);
    const float lengthSquared = static_cast<float>((ez * ez + ey * ey) + ex * ex);
    if (math::sqrtClamped(lengthSquared) < X87(kSnapHome)) { // MA 0x001f5c80
        m_current = m_restAngles;
        m_snapped = false;
    }
    applyRotation();
}

// MA 0x00151ac0 MAModSubObjRotRecoil::Reset (the shared body)
bool MAModSubObjRotSnap::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    if (SceneNode* bound = node()) { // slot 29
        // MA 0x0004c210 SceneNode::GetTransform (the node's own), MA
        // 0x001f5750 Transform::GetEuler
        bound->rotation().getEuler(&m_restAngles.x, &m_restAngles.y, &m_restAngles.z);
        m_current = m_restAngles;
    }
    return true;
}

// MA 0x0014c480 (unnamed). OpenMA: the fields are taken from a
// MAModSubObjRotSnap only (the original asks, ignores the answer and reads
// src's fields whatever src is).
void MAModSubObjRotSnap::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MAModSubObjRotSnap"))) {
        const auto& m = static_cast<const MAModSubObjRotSnap&>(src);
        m_snapTo = m.m_snapTo;
        m_snapSpeed = m.m_snapSpeed;
    }
    MAModSubObject::copyFrom(src, keepIdentity);
}

// MA 0x0014c300 MAModSubObjRotSnap::GetClassInfo
const moe::ClassInfo* MAModSubObjRotSnap::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjRotSnap");
    return info;
}

// MA 0x0014c3f0 (unnamed)
const char* MAModSubObjRotSnap::targetLabel() const {
    return "Snap Rot - Node";
}

// MA 0x0014c820 (unnamed)
bool MAModSubObjRotSnap::isActiveNow() {
    if (MAModSubObject::isActiveNow()) { // MA 0x00122590
        m_current = m_snapTo;
        if (applyRotation())
            m_snapped = true;
    }
    return true;
}

// MA 0x0014c910 MAModSubObjRotSnap::SaveProperties
bool MAModSubObjRotSnap::saveProperties(moe::PropertyBag& bag) {
    bag.set("SnapTo", Variant::makeVec3(m_snapTo));
    bag.set("SnapSpeed", Variant::makeFloat(m_snapSpeed));
    return MAModSubObject::saveProperties(bag);
}

// MA 0x0014caa0 MAModSubObjRotSnap::LoadProperties
bool MAModSubObjRotSnap::loadProperties(const moe::PropertyBag& bag) {
    m_snapTo = bag.get("SnapTo", Variant::makeVec3(m_snapTo)).asVec3();
    m_snapSpeed = bag.get("SnapSpeed", Variant::makeFloat(m_snapSpeed)).asFloat();
    return MAModSubObject::loadProperties(bag);
}

// MA 0x0014c400 (unnamed)
bool MAModSubObjRotSnap::applyRotation() {
    SceneNode* bound = node(); // slot 29
    if (!bound)
        return false;
    const float yaw = static_cast<float>(X87(m_current.x) * X87(kDegToRad));
    const float pitch = static_cast<float>(X87(m_current.y) * X87(kDegToRad));
    const float roll = static_cast<float>(X87(m_current.z) * X87(kDegToRad));
    Transform rotation;
    rotation.setEuler(yaw, pitch, roll); // MA 0x001f56c0
    bound->setRotation(rotation);        // slot 13 (+0x34)
    return true;
}

} // namespace ma::game
