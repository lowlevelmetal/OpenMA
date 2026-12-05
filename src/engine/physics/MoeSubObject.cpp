#include "engine/physics/MoeSubObject.h"

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeMsg.h"
#include "moe/PropertyBag.h"

namespace ma::engine {

using moe::Variant;

// MA 0x002165d0 MoeSubObject::MoeSubObject
MoeSubObject::MoeSubObject() {
    m_flags |= moe_flag::Flag100;
}

// MA 0x002166a0 MoeSubObject::Create
std::unique_ptr<MoeEntity> MoeSubObject::create() {
    return std::make_unique<MoeSubObject>();
}

// MA 0x00216640 (unnamed; OpenMA: MoeSubObject::~MoeSubObject)
MoeSubObject::~MoeSubObject() = default;

// MA 0x00216500 (unnamed)
const char* MoeSubObject::typeName() const {
    return "Sub Object";
}

// MA 0x002167d0 (unnamed; OpenMA: MoeSubObject::CopyFrom). OpenMA: the name is
// taken from a sub-object only (the original asks IsKindOf, ignores the
// answer and reads src's +0x74 whatever src is). The string assignment skips
// a copy onto itself, as STLport's does.
void MoeSubObject::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MoeSubObject")))
        m_name = static_cast<const MoeSubObject&>(src).m_name;
    MoeEntity::copyFrom(src, keepIdentity);
}

// MA 0x002164f0 MoeSubObject::GetClassInfo
const moe::ClassInfo* MoeSubObject::classInfo() const {
    static const moe::ClassInfo* const info = moeClassInfo("MoeSubObject");
    return info;
}

// MA 0x00216820 MoeSubObject::SaveProperties
bool MoeSubObject::saveProperties(moe::PropertyBag& bag) {
    bag.set("SubObjectName", Variant::makeString(m_name));
    return MoeEntity::saveProperties(bag);
}

// MA 0x002168d0 MoeSubObject::LoadProperties
bool MoeSubObject::loadProperties(const moe::PropertyBag& bag) {
    m_name = bag.get("SubObjectName", Variant::makeString(m_name)).asString();
    return MoeEntity::loadProperties(bag);
}

// MA 0x00216570 (unnamed; OpenMA: MoeSubObject::HandleMessage)
void MoeSubObject::handleMessage(MoeMsg& msg) {
    MoeEntity::handleMessage(msg);
    (void)msg.type();
}

} // namespace ma::engine
