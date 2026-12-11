#include "game/ai/MADefend.h"

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/sprite/RenderHelper.h"
#include "game/entity/MACorporal.h"
#include "moe/PropertyBag.h"
#include "moe/Variant.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

// MA 0x00124dc0 (the constructor)
MADefend::MADefend() {
    m_flags |= engine::moe_flag::Group;
}

// MA 0x00124f60 MADefend::Create
std::unique_ptr<MoeEntity> MADefend::create() {
    return std::make_unique<MADefend>();
}

// MA 0x00124e00 MADefend::ScalarDeletingDtor, MA 0x00124cb0
MADefend::~MADefend() = default;

// MA 0x00124cd0
const char* MADefend::typeName() const {
    return "AI Behavior - Defend";
}

// MA 0x00124620 (named MAEntityShared_Activate_124620)
bool MADefend::activate() {
    return activateWithTarget(m_defendUid);
}

// MA 0x00124d70 MADefend::CopyFrom. OpenMA: the fields are read only from
// another MADefend (the original's kind test is an assertion whose answer
// is dropped).
void MADefend::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MADefend"))) {
        const auto& d = static_cast<const MADefend&>(src);
        m_radius = d.m_radius;
        m_defendUid = d.m_defendUid;
    }
    MAEntity::copyFrom(src, keepIdentity); // MA 0x00103380
}

// MA 0x00124ef0 (unnamed). OpenMA: a target that is not a corporal (only a
// stand-in of a class not ported yet can be one after Activate) draws
// nothing; the original reads it as one.
void MADefend::drawHelper() {
    engine::RenderHelper* helper = engine::RenderHelper::get(); // MA 0x00011900
    if (m_defendUid == 0)
        return;
    MoeEntity* target =
        m_library != nullptr ? m_library->findByUid(m_defendUid, true) : nullptr; // MA 0x0006bf50
    MACorporal* corporal = asCorporal(target);
    if (corporal == nullptr)
        return;
    helper->drawSphere(corporal->position(), m_radius, 20,
                       {0xff, 0x00, 0x00, 0x40}); // MA 0x000e7700, 0x0004aea0
}

// MA 0x00124ca0 MADefend::GetClassInfo
const moe::ClassInfo* MADefend::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MADefend");
    return info;
}

// MA 0x00125040 MADefend::SaveProperties
bool MADefend::saveProperties(moe::PropertyBag& bag) {
    bag.set("DefendUID", Variant::makeUInt32(m_defendUid));
    bag.set("Radius", Variant::makeFloat(m_radius));
    return MAEntity::saveProperties(bag); // MA 0x00103ae0
}

// MA 0x001251c0 MADefend::LoadProperties: AsFloat's x87 result stored as a
// float.
bool MADefend::loadProperties(const moe::PropertyBag& bag) {
    m_defendUid = bag.get("DefendUID", Variant::makeUInt32(m_defendUid)).asUInt32();
    m_radius = bag.get("Radius", Variant::makeFloat(m_radius)).asFloat();
    return MAEntity::loadProperties(bag); // MA 0x00103ff0
}

} // namespace ma::game
