#include "game/subobj/MAModSubObjectRotate.h"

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

// MA 0x00163330 MAModSubObjectRotate::MAModSubObjectRotate
MAModSubObjectRotate::MAModSubObjectRotate() = default;

// MA 0x00163810 MAModSubObjectRotate::Create
std::unique_ptr<MoeEntity> MAModSubObjectRotate::create() {
    return std::make_unique<MAModSubObjectRotate>();
}

// MA 0x001633a0 (scalar deleting), MA 0x00163070 (the destructor), the
// listener's MA 0x00163320
MAModSubObjectRotate::~MAModSubObjectRotate() = default;

// MA 0x001630b0 (unnamed)
const char* MAModSubObjectRotate::typeName() const {
    return "SubObject Rotate";
}

// MA 0x00163260 (unnamed). OpenMA: the fields are taken from a
// MAModSubObjectRotate only (the original asks, ignores the answer and reads
// src's fields whatever src is).
void MAModSubObjectRotate::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MAModSubObjectRotate"))) {
        const auto& m = static_cast<const MAModSubObjectRotate&>(src);
        m_speed = m.m_speed;
        m_arcs = m.m_arcs;
    }
    MAModSubObject::copyFrom(src, keepIdentity); // MA 0x001225a0
}

// MA 0x00163060 MAModSubObjectRotate::GetClassInfo
const moe::ClassInfo* MAModSubObjectRotate::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectRotate");
    return info;
}

// MA 0x00163250 (unnamed)
const char* MAModSubObjectRotate::targetLabel() const {
    return "Rotate Node";
}

// MA 0x001630a0 (unnamed)
const char* MAModSubObjectRotate::helpText() const {
    return "Rotates the sub object over time";
}

// MA 0x001638c0 MAModSubObjectRotate::Update
bool MAModSubObjectRotate::isActiveNow() {
    SceneNode* bound = node(); // slot 29
    if (!bound)
        return true;
    if (!MAModSubObject::isActiveNow()) // MA 0x00122590
        return true;
    Transform rotation = bound->rotation(); // MA 0x0004c210, copied (MA 0x0011d5f0)
    float angles[3] = {0.0f, 0.0f, 0.0f};
    rotation.getEuler(&angles[0], &angles[1], &angles[2]); // MA 0x001f5750
    const float speeds[3] = {m_speed.x, m_speed.y, m_speed.z};
    const X87 dt = engine::gameTimer().frameDt(); // 0x364600 (double)
    for (int i = 0; i < 3; ++i) {
        float& angle = angles[i];
        const float speed = speeds[i];
        Arc& arc = m_arcs[static_cast<std::size_t>(i)];
        if (!arc.enabled) {
            angle = static_cast<float>(dt * X87(speed) + X87(angle));
            continue;
        }
        // MA 0x001f5870 Math::Abs (x87): the arc's magnitude is rounded to
        // float, the axis speed's is not.
        if (arc.speed == 0.0f || !(math::abs(speed) == X87(static_cast<float>(math::abs(arc.speed)))))
            arc.speed = speed;
        const float next = static_cast<float>(dt * X87(arc.speed) + X87(angle));
        angle = next;
        if (next > arc.end) {
            angle = arc.end;
            arc.speed = -speed;
        } else if (next < arc.start) {
            arc.speed = speed;
            angle = arc.start;
        }
    }
    rotation.setEuler(angles[0], angles[1], angles[2]); // MA 0x001f5580
    bound->setRotation(rotation);                       // slot 13 (+0x34)
    return true;
}

// MA 0x00163a30 MAModSubObjectRotate::SaveProperties
bool MAModSubObjectRotate::saveProperties(moe::PropertyBag& bag) {
    static constexpr const char* kKeys[3][3] = {{"ArcXStart", "ArcXEnd", "ArcXEnabled"},
                                                {"ArcYStart", "ArcYEnd", "ArcYEnabled"},
                                                {"ArcZStart", "ArcZEnd", "ArcZEnabled"}};
    bag.set("Rotation Speed", Variant::makeVec3(m_speed));
    for (std::size_t i = 0; i < 3; ++i) {
        bag.set(kKeys[i][0], Variant::makeFloat(m_arcs[i].start));
        bag.set(kKeys[i][1], Variant::makeFloat(m_arcs[i].end));
        bag.set(kKeys[i][2], Variant::makeInt32(m_arcs[i].enabled ? 1 : 0));
    }
    return MAModSubObject::saveProperties(bag); // MA 0x00122dd0
}

// MA 0x00164080 MAModSubObjectRotate::LoadProperties
bool MAModSubObjectRotate::loadProperties(const moe::PropertyBag& bag) {
    static constexpr const char* kKeys[3][3] = {{"ArcXStart", "ArcXEnd", "ArcXEnabled"},
                                                {"ArcYStart", "ArcYEnd", "ArcYEnabled"},
                                                {"ArcZStart", "ArcZEnd", "ArcZEnabled"}};
    m_speed = bag.get("Rotation Speed", Variant::makeVec3(m_speed)).asVec3();
    for (std::size_t i = 0; i < 3; ++i) {
        Arc& a = m_arcs[i];
        a.start = bag.get(kKeys[i][0], Variant::makeFloat(a.start)).asFloat();
        a.end = bag.get(kKeys[i][1], Variant::makeFloat(a.end)).asFloat();
        a.enabled = bag.get(kKeys[i][2], Variant::makeInt32(a.enabled ? 1 : 0)).asInt32() != 0;
    }
    return MAModSubObject::loadProperties(bag); // MA 0x00122fe0
}

} // namespace ma::game
