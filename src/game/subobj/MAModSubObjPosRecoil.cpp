#include "game/subobj/MAModSubObjPosRecoil.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/scene/SceneNode.h"
#include "game/entity/MACorporal.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::SceneNode;
using moe::Variant;

// MA 0x00150a60 MAModSubObjPosRecoil::MAModSubObjPosRecoil
MAModSubObjPosRecoil::MAModSubObjPosRecoil() = default;

// MA 0x00151010 MAModSubObjPosRecoil::Create
std::unique_ptr<MoeEntity> MAModSubObjPosRecoil::create() {
    return std::make_unique<MAModSubObjPosRecoil>();
}

// MA 0x00150ae0 (scalar deleting), MA 0x00150780 (the destructor), the
// listener's MA 0x00150a50
MAModSubObjPosRecoil::~MAModSubObjPosRecoil() = default;

// MA 0x00150810 (unnamed)
const char* MAModSubObjPosRecoil::typeName() const {
    return "SubObject Recoil Position";
}

// MA 0x001510c0 MAModSubObjPosRecoil::Tick
void MAModSubObjPosRecoil::update(std::uint32_t dtMs) {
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
        // Back along -SnapTo (each component negated exactly), normalized in
        // place (MA 0x00037c50); x keeps its step unrounded, y and z round it.
        Vec3 dir{-m_snapTo.x, -m_snapTo.y, -m_snapTo.z};
        dir.normalize();
        const X87 k = engine::gameTimer().frameDt() * X87(m_snapSpeed); // 0x364600
        const X87 stepX = X87(dir.x) * k;
        const float stepY = static_cast<float>(X87(dir.y) * k);
        const float stepZ = static_cast<float>(X87(dir.z) * k);
        m_current.x = static_cast<float>(stepX + X87(m_current.x));
        m_current.y = static_cast<float>(X87(stepY) + X87(m_current.y));
        m_current.z = static_cast<float>(X87(stepZ) + X87(m_current.z));
        const bool reached = signCrossed(static_cast<float>(X87(m_current.x) - X87(m_rest.x)),
                                         static_cast<float>(X87(m_current.y) - X87(m_rest.y)),
                                         static_cast<float>(X87(m_current.z) - X87(m_rest.z)), m_snapTo.x,
                                         m_snapTo.y, m_snapTo.z); // MA 0x00150e80
        if (reached) {
            m_current = m_rest;
            m_recoiling = false;
        }
    }
    if (SceneNode* bound = node())     // slot 29
        bound->setPosition(m_current); // slot 12 (+0x30)
}

// MA 0x001507b0 MAModSubObjPosRecoil::Reset
bool MAModSubObjPosRecoil::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    if (SceneNode* bound = node()) {              // slot 29
        const Vec3& position = bound->position(); // MA 0x0004c200
        m_rest = position;
        m_current = position;
    }
    return true;
}

// MA 0x001509c0 (unnamed). OpenMA: the fields are taken from a position
// recoil only (the original asks, ignores the answer and reads src's fields
// whatever src is).
void MAModSubObjPosRecoil::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MAModSubObjPosRecoil"))) {
        const auto& m = static_cast<const MAModSubObjPosRecoil&>(src);
        m_snapTo = m.m_snapTo;
        m_snapSpeed = m.m_snapSpeed;
        m_snapSpeed2 = m.m_snapSpeed2;
        m_snapInstant1 = m.m_snapInstant1;
        m_snapInstant2 = m.m_snapInstant2;
        m_barrelBits = m.m_barrelBits;
    }
    MAModSubObject::copyFrom(src, keepIdentity); // MA 0x001225a0
}

// MA 0x00150770 MAModSubObjPosRecoil::GetClassInfo
const moe::ClassInfo* MAModSubObjPosRecoil::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjPosRecoil");
    return info;
}

// MA 0x00150990 (unnamed)
const char* MAModSubObjPosRecoil::targetLabel() const {
    return "Recoil Pos - Node";
}

// MA 0x001509a0 MAModSubObjPosRecoil::Update
bool MAModSubObjPosRecoil::isActiveNow() {
    const bool active = MAModSubObject::isActiveNow(); // MA 0x00122590
    if (active)
        m_triggered = true;
    return active;
}

// MA 0x00150930 MAModSubObjPosRecoil::ShouldRun
bool MAModSubObjPosRecoil::shouldRun() {
    if (const MACorporal* corporal = asCorporal(target())) { // MA 0x002139d0, IsKindOf 0x387df4
        if ((corporal->weaponBits() & 2u) == 0)
            return false;
        return (m_barrelBits & (1u << (corporal->weaponValue() & 31u))) != 0;
    }
    return MAModSubObject::shouldRun(); // MA 0x00122bf0
}

// MA 0x00151250 MAModSubObjPosRecoil::SaveProperties
bool MAModSubObjPosRecoil::saveProperties(moe::PropertyBag& bag) {
    bag.set("SnapTo", Variant::makeVec3(m_snapTo));
    bag.set("SnapSpeed", Variant::makeFloat(m_snapSpeed));
    bag.set("SnapSpeed2", Variant::makeFloat(m_snapSpeed2));
    bag.set("SnapInstant1", Variant::makeBool(m_snapInstant1));
    bag.set("SnapInstant2", Variant::makeBool(m_snapInstant2));
    bag.set("BarrelBits", Variant::makeUInt32(m_barrelBits));
    return MAModSubObject::saveProperties(bag); // MA 0x00122dd0
}

// MA 0x00151630 MAModSubObjPosRecoil::LoadProperties
bool MAModSubObjPosRecoil::loadProperties(const moe::PropertyBag& bag) {
    m_snapTo = bag.get("SnapTo", Variant::makeVec3(m_snapTo)).asVec3();
    m_snapSpeed = bag.get("SnapSpeed", Variant::makeFloat(m_snapSpeed)).asFloat();
    m_snapSpeed2 = bag.get("SnapSpeed2", Variant::makeFloat(m_snapSpeed2)).asFloat();
    m_snapInstant1 = bag.get("SnapInstant1", Variant::makeBool(m_snapInstant1)).asBool();
    m_snapInstant2 = bag.get("SnapInstant2", Variant::makeBool(m_snapInstant2)).asBool();
    m_barrelBits = bag.get("BarrelBits", Variant::makeUInt32(m_barrelBits)).asUInt32();
    return MAModSubObject::loadProperties(bag); // MA 0x00122fe0
}

// MA 0x00150e80 (named MAModSubObjPosRecoil::SignCrossed)
bool MAModSubObjPosRecoil::signCrossed(float a, float b, float c, float d, float e, float f) {
    const X87 dot = (X87(f) * X87(c) + X87(e) * X87(b)) + X87(d) * X87(a);
    return dot <= 0.0;
}

// MA 0x00150ec0 MAModSubObjPosRecoil::SnapOut
bool MAModSubObjPosRecoil::snapOut() {
    const Vec3 target{static_cast<float>(X87(m_rest.x) + X87(m_snapTo.x)),
                      static_cast<float>(X87(m_snapTo.y) + X87(m_rest.y)),
                      static_cast<float>(X87(m_snapTo.z) + X87(m_rest.z))};
    bool arrived = m_snapInstant2;
    if (!arrived) {
        // Along SnapTo normalized in place (MA 0x00037c50); x keeps its step
        // unrounded, y and z round it.
        Vec3 dir = m_snapTo;
        dir.normalize();
        const X87 k = engine::gameTimer().frameDt() * X87(m_snapSpeed2); // 0x364600
        const X87 stepX = X87(dir.x) * k;
        const float stepY = static_cast<float>(X87(dir.y) * k);
        const float stepZ = static_cast<float>(X87(dir.z) * k);
        m_current.x = static_cast<float>(stepX + X87(m_current.x));
        m_current.y = static_cast<float>(X87(stepY) + X87(m_current.y));
        m_current.z = static_cast<float>(X87(stepZ) + X87(m_current.z));
        // -SnapTo (times -1.0f, 0x2e8dc4) . (current - target), summed z, y,
        // x; there at zero or below (NaN: not there).
        const X87 dx = X87(m_current.x) - X87(target.x);
        const X87 dy = X87(m_current.y) - X87(target.y);
        const X87 dz = X87(m_current.z) - X87(target.z);
        const X87 dot = (X87(m_snapTo.z) * X87(-1.0f) * dz + X87(m_snapTo.y) * X87(-1.0f) * dy) +
                        X87(m_snapTo.x) * X87(-1.0f) * dx;
        arrived = dot <= 0.0;
    }
    if (arrived) {
        m_current = target;
        m_recoiling = true;
        m_triggered = false;
    }
    if (SceneNode* bound = node())     // slot 29
        bound->setPosition(m_current); // slot 12 (+0x30)
    return true;
}

} // namespace ma::game
