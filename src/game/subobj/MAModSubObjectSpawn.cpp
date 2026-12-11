#include "game/subobj/MAModSubObjectSpawn.h"

#include "engine/bootstrap/Registry.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

// MA 0x0014a590 (unnamed; MAModSubObjectSpawn's constructor)
MAModSubObjectSpawn::MAModSubObjectSpawn() = default;

// MA 0x0014a6e0 MAModSubObjectSpawn::Create
std::unique_ptr<MoeEntity> MAModSubObjectSpawn::create() {
    return std::make_unique<MAModSubObjectSpawn>();
}

// MA 0x0014a7c0 (scalar deleting), MA 0x0014a5e0 (the destructor), the
// listener's MA 0x0014a6d0
MAModSubObjectSpawn::~MAModSubObjectSpawn() = default;

// MA 0x0014a610 (unnamed)
const char* MAModSubObjectSpawn::typeName() const {
    return "SubObject Spawn";
}

// MA 0x0014a690 MAModSubObjectSpawn::CopyFrom. OpenMA: the heading is taken
// from a MAModSubObjectSpawn only (the original asks, ignores the answer and
// reads src's +0xe0 whatever src is).
void MAModSubObjectSpawn::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MAModSubObjectSpawn")))
        m_subObjHeading = static_cast<const MAModSubObjectSpawn&>(src).m_subObjHeading;
    MAModSubObject::copyFrom(src, keepIdentity);
}

// MA 0x0014a580 MAModSubObjectSpawn::GetClassInfo
const moe::ClassInfo* MAModSubObjectSpawn::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectSpawn");
    return info;
}

// MA 0x0014a680 (unnamed)
const char* MAModSubObjectSpawn::targetLabel() const {
    return "Spawn - Node";
}

// MA 0x0014a5d0 (unnamed)
const char* MAModSubObjectSpawn::helpText() const {
    return "Identify subobjects as spawning points.";
}

// MA 0x0014a870 MAModSubObjectSpawn::SaveProperties
bool MAModSubObjectSpawn::saveProperties(moe::PropertyBag& bag) {
    bag.set("SubObjHeading", Variant::makeFloat(m_subObjHeading));
    return MAModSubObject::saveProperties(bag);
}

// MA 0x0014a950 MAModSubObjectSpawn::LoadProperties
bool MAModSubObjectSpawn::loadProperties(const moe::PropertyBag& bag) {
    m_subObjHeading = bag.get("SubObjHeading", Variant::makeFloat(m_subObjHeading)).asFloat();
    return MAModSubObject::loadProperties(bag);
}

} // namespace ma::game
