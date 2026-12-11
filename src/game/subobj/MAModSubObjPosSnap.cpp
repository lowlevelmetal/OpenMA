#include "game/subobj/MAModSubObjPosSnap.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/scene/SceneNode.h"
#include "game/subobj/MAModSubObjRecoil.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::SceneNode;
using moe::Variant;

// MA 0x00153c50 MAModSubObjPosSnap::MAModSubObjPosSnap
MAModSubObjPosSnap::MAModSubObjPosSnap() = default;

// MA 0x00153fc0 MAModSubObjPosSnap::Create
std::unique_ptr<MoeEntity> MAModSubObjPosSnap::create() {
    return std::make_unique<MAModSubObjPosSnap>();
}

// MA 0x00153cb0 (scalar deleting), MA 0x00153ab0 (the destructor), the
// listener's MA 0x00153c40
MAModSubObjPosSnap::~MAModSubObjPosSnap() = default;

// MA 0x00153b20 (unnamed)
const char* MAModSubObjPosSnap::typeName() const {
    return "SubObject Snap Position";
}

// MA 0x00153e30 (unnamed; OpenMA: Tick)
void MAModSubObjPosSnap::update(std::uint32_t dtMs) {
    MAModSubObject::update(dtMs);  // MA 0x00122570
    if (shouldRun() || !m_snapped) // slot 24
        return;
    MAModSubObjRecoil::easeToward(m_current, m_home, m_snapSpeed);
    // The distance left, unrounded differences, (z + y) + x rounded for the
    // by-value argument of MA 0x001f5c80 Math::SqrtClamped; 0.0872665f at
    // 0x3090c8.
    const X87 dx = X87(m_home.x) - X87(m_current.x);
    const X87 dy = X87(m_home.y) - X87(m_current.y);
    const X87 dz = X87(m_home.z) - X87(m_current.z);
    const float squared = static_cast<float>((dz * dz + dy * dy) + dx * dx);
    if (math::sqrtClamped(squared) < X87(MAModSubObjRecoil::kArrivalRadius)) {
        m_current = m_home;
        m_snapped = false;
    }
    if (SceneNode* bound = node())     // slot 29
        bound->setPosition(m_current); // slot 12 (+0x30)
}

// MA 0x00153ae0 (unnamed; OpenMA: Reset)
bool MAModSubObjPosSnap::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    if (SceneNode* bound = node())     // slot 29
        m_current = bound->position(); // MA 0x0004c200
    return true;
}

// MA 0x00153be0 (unnamed). OpenMA: the fields are taken from a position
// snap only (the original asks, ignores the answer and reads src's fields
// whatever src is).
void MAModSubObjPosSnap::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MAModSubObjPosSnap"))) {
        const auto& m = static_cast<const MAModSubObjPosSnap&>(src);
        m_snapTo = m.m_snapTo;
        m_snapSpeed = m.m_snapSpeed;
    }
    MAModSubObject::copyFrom(src, keepIdentity); // MA 0x001225a0
}

// MA 0x00153aa0 MAModSubObjPosSnap::GetClassInfo
const moe::ClassInfo* MAModSubObjPosSnap::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjPosSnap");
    return info;
}

// MA 0x00153bd0 (unnamed)
const char* MAModSubObjPosSnap::targetLabel() const {
    return "Snap Pos - Node";
}

// MA 0x00153f70 (unnamed; OpenMA: Update)
bool MAModSubObjPosSnap::isActiveNow() {
    if (MAModSubObject::isActiveNow()) { // MA 0x00122590
        m_current = m_snapTo;
        if (SceneNode* bound = node()) {   // slot 29
            bound->setPosition(m_current); // slot 12 (+0x30)
            m_snapped = true;
        }
    }
    return true;
}

// MA 0x00154070 MAModSubObjPosSnap::SaveProperties
bool MAModSubObjPosSnap::saveProperties(moe::PropertyBag& bag) {
    bag.set("SnapTo", Variant::makeVec3(m_snapTo));
    bag.set("SnapSpeed", Variant::makeFloat(m_snapSpeed));
    return MAModSubObject::saveProperties(bag); // MA 0x00122dd0
}

// MA 0x00154200 MAModSubObjPosSnap::LoadProperties
bool MAModSubObjPosSnap::loadProperties(const moe::PropertyBag& bag) {
    m_snapTo = bag.get("SnapTo", Variant::makeVec3(m_snapTo)).asVec3();
    m_snapSpeed = bag.get("SnapSpeed", Variant::makeFloat(m_snapSpeed)).asFloat();
    return MAModSubObject::loadProperties(bag); // MA 0x00122fe0
}

} // namespace ma::game
