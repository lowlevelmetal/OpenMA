#include "game/subobj/MAModSubObjRotRecoil.h"

#include "core/Scalar.h"
#include "core/Transform.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/render/VectorOps.h"
#include "engine/scene/SceneNode.h"
#include "game/entity/MACorporal.h"
#include "game/subobj/MAModSubObjRecoil.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::SceneNode;
using moe::Variant;

// MA 0x00151e90 MAModSubObjRotRecoil::MAModSubObjRotRecoil
MAModSubObjRotRecoil::MAModSubObjRotRecoil() = default;

// MA 0x00152920 MAModSubObjRotRecoil::Create
std::unique_ptr<MoeEntity> MAModSubObjRotRecoil::create() {
    return std::make_unique<MAModSubObjRotRecoil>();
}

// MA 0x00151f30 (scalar deleting), MA 0x00151a90 (the destructor), the
// listener's MA 0x00151e80
MAModSubObjRotRecoil::~MAModSubObjRotRecoil() = default;

// MA 0x00151b20 (unnamed)
const char* MAModSubObjRotRecoil::typeName() const {
    return "SubObject Recoil Rotation";
}

// MA 0x00152ca0 MAModSubObjRotRecoil::Tick
void MAModSubObjRotRecoil::update(std::uint32_t dtMs) {
    MAModSubObject::update(dtMs); // MA 0x00122570
    if (m_triggered) {
        snapOut();
        return;
    }
    if (shouldRun() || !m_recoiling) // slot 24
        return;
    if (m_snapInstant1) {
        m_current = m_rest;
        m_recoiling = false;
    } else {
        MAModSubObjRecoil::easeToward(m_current, m_rest, m_snapSpeed);
        const Vec3 remaining{static_cast<float>(X87(m_rest.x) - X87(m_current.x)),
                             static_cast<float>(X87(m_rest.y) - X87(m_current.y)),
                             static_cast<float>(X87(m_rest.z) - X87(m_current.z))};
        // Within 5 degrees (MA 0x00037c20 Vector3::Length), or past the rest
        // on an axis (MA 0x00151d60 against -SnapTo).
        if (engine::vec3Length(remaining) < X87(MAModSubObjRecoil::kArrivalRadius) ||
            MAModSubObjRecoil::signCrossed(remaining.x, remaining.y, remaining.z, -m_snapTo.x, -m_snapTo.y,
                                           -m_snapTo.z)) {
            m_current = m_rest;
            m_recoiling = false;
        }
    }
    applyAngles();
}

// MA 0x00151ac0 MAModSubObjRotRecoil::Reset
bool MAModSubObjRotRecoil::activate() {
    return resetAngles(*this, m_rest, m_current);
}

// MA 0x00151dd0 MAModSubObjRotRecoil::CopyFrom. OpenMA: the fields are taken
// from a rotation recoil only (the original asks, ignores the answer and
// reads src's fields whatever src is).
void MAModSubObjRotRecoil::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MAModSubObjRotRecoil"))) {
        const auto& m = static_cast<const MAModSubObjRotRecoil&>(src);
        m_snapTo = m.m_snapTo;
        m_snapSpeed = m.m_snapSpeed;
        m_snapSpeed2 = m.m_snapSpeed2;
        m_snapInstant1 = m.m_snapInstant1;
        m_snapInstant2 = m.m_snapInstant2;
        m_barrelBits = m.m_barrelBits;
        m_enableX = m.m_enableX;
        m_enableY = m.m_enableY;
        m_enableZ = m.m_enableZ;
    }
    MAModSubObject::copyFrom(src, keepIdentity); // MA 0x001225a0
}

// MA 0x00151a80 MAModSubObjRotRecoil::GetClassInfo
const moe::ClassInfo* MAModSubObjRotRecoil::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjRotRecoil");
    return info;
}

// MA 0x00151d50 (unnamed)
const char* MAModSubObjRotRecoil::targetLabel() const {
    return "Recoil Rot - Node";
}

// MA 0x00151db0 MAModSubObjRotRecoil::Update
bool MAModSubObjRotRecoil::isActiveNow() {
    const bool active = MAModSubObject::isActiveNow(); // MA 0x00122590
    if (active)
        m_triggered = true;
    return active;
}

// MA 0x00151cf0 MAModSubObjRotRecoil::ShouldRun
bool MAModSubObjRotRecoil::shouldRun() {
    if (const MACorporal* corporal = asCorporal(target())) { // MA 0x002139d0, IsKindOf 0x387df4
        if ((corporal->weaponBits() & 2u) == 0)
            return false;
        return (m_barrelBits & (1u << (corporal->weaponValue() & 31u))) != 0;
    }
    return MAModSubObject::shouldRun(); // MA 0x00122bf0
}

// MA 0x00152ea0 MAModSubObjRotRecoil::SaveProperties
bool MAModSubObjRotRecoil::saveProperties(moe::PropertyBag& bag) {
    bag.set("SnapTo", Variant::makeVec3(m_snapTo));
    bag.set("SnapSpeed", Variant::makeFloat(m_snapSpeed));
    bag.set("SnapSpeed2", Variant::makeFloat(m_snapSpeed2));
    bag.set("BarrelBits", Variant::makeUInt32(m_barrelBits));
    bag.set("SnapInstant1", Variant::makeBool(m_snapInstant1));
    bag.set("SnapInstant2", Variant::makeBool(m_snapInstant2));
    bag.set("EnableX", Variant::makeBool(m_enableX));
    bag.set("EnableY", Variant::makeBool(m_enableY));
    bag.set("EnableZ", Variant::makeBool(m_enableZ));
    return MAModSubObject::saveProperties(bag); // MA 0x00122dd0
}

// MA 0x00153450 MAModSubObjRotRecoil::LoadProperties
bool MAModSubObjRotRecoil::loadProperties(const moe::PropertyBag& bag) {
    m_snapTo = bag.get("SnapTo", Variant::makeVec3(m_snapTo)).asVec3();
    m_snapSpeed = bag.get("SnapSpeed", Variant::makeFloat(m_snapSpeed)).asFloat();
    m_snapSpeed2 = bag.get("SnapSpeed2", Variant::makeFloat(m_snapSpeed2)).asFloat();
    m_snapInstant1 = bag.get("SnapInstant1", Variant::makeBool(m_snapInstant1)).asBool();
    m_snapInstant2 = bag.get("SnapInstant2", Variant::makeBool(m_snapInstant2)).asBool();
    m_enableX = bag.get("EnableX", Variant::makeBool(m_enableX)).asBool();
    m_enableY = bag.get("EnableY", Variant::makeBool(m_enableY)).asBool();
    m_enableZ = bag.get("EnableZ", Variant::makeBool(m_enableZ)).asBool();
    m_barrelBits = bag.get("BarrelBits", Variant::makeUInt32(m_barrelBits)).asUInt32();
    return MAModSubObject::loadProperties(bag); // MA 0x00122fe0
}

// MA 0x00151ac0 MAModSubObjRotRecoil::Reset
bool MAModSubObjRotRecoil::resetAngles(MAModSubObject& modifier, Vec3& rest, Vec3& current) {
    if (!modifier.MAModSubObject::activate()) // MA 0x00122440
        return false;
    if (SceneNode* bound = modifier.node()) {                  // slot 29
        bound->rotation().getEuler(&rest.x, &rest.y, &rest.z); // MA 0x0004c210, MA 0x001f5750
        current = rest;
    }
    return true;
}

// MA 0x001529d0 MAModSubObjRotRecoil::ApplyAngles
bool MAModSubObjRotRecoil::applyAngles() {
    SceneNode* bound = node(); // slot 29
    if (!bound)
        return false;
    Transform rotation = bound->rotation(); // MA 0x0004c210, copied
    float yaw = 0.0f;
    float pitch = 0.0f;
    float roll = 0.0f;
    rotation.getEuler(&yaw, &pitch, &roll); // MA 0x001f5750
    if (m_enableX)
        yaw = static_cast<float>(X87(m_current.x) * X87(kDegToRad));
    if (m_enableY)
        pitch = static_cast<float>(X87(m_current.y) * X87(kDegToRad));
    if (m_enableZ)
        roll = static_cast<float>(X87(m_current.z) * X87(kDegToRad));
    Transform angles;
    angles.setEuler(yaw, pitch, roll); // MA 0x001f56c0 Transform::SetEuler2
    bound->setRotation(angles);        // slot 13 (+0x34)
    return true;
}

// MA 0x00152b10 MAModSubObjRotRecoil::SnapOut
bool MAModSubObjRotRecoil::snapOut() {
    bool arrived = m_snapInstant2;
    if (arrived) {
        m_current = m_snapTo;
    } else {
        MAModSubObjRecoil::easeToward(m_current, m_snapTo, m_snapSpeed2);
        // The distance left: x and y rounded to float, z's difference kept
        // unrounded for one factor of its square; (z + y) + x, rounded for
        // the by-value argument of MA 0x001f5c80 Math::SqrtClamped.
        const float ex = static_cast<float>(X87(m_snapTo.x) - X87(m_current.x));
        const float ey = static_cast<float>(X87(m_snapTo.y) - X87(m_current.y));
        const X87 ezExact = X87(m_snapTo.z) - X87(m_current.z);
        const float ez = static_cast<float>(ezExact);
        const float squared = static_cast<float>((ezExact * X87(ez) + X87(ey) * X87(ey)) + X87(ex) * X87(ex));
        arrived = math::sqrtClamped(squared) < X87(MAModSubObjRecoil::kArrivalRadius) ||
                  MAModSubObjRecoil::signCrossed(ex, ey, ez, m_snapTo.x, m_snapTo.y, m_snapTo.z);
        if (arrived)
            m_current = m_snapTo;
    }
    if (arrived) {
        m_recoiling = true;
        m_triggered = false;
    }
    applyAngles();
    return true;
}

} // namespace ma::game
