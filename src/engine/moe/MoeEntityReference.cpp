#include "engine/moe/MoeEntityReference.h"

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "moe/PropertyBag.h"

namespace ma::engine {

using moe::Variant;

// MA 0x00214eb0 MoeEntityReference::MoeEntityReference
MoeEntityReference::MoeEntityReference() {
    m_flags = (m_flags & ~moe_flag::Templated) | moe_flag::Flag100;
}

// MA 0x00214fe0 MoeEntityReference::Create
std::unique_ptr<MoeEntity> MoeEntityReference::create() {
    return std::make_unique<MoeEntityReference>();
}

// MA 0x00214ef0 MoeEntityReference::~MoeEntityReference
MoeEntityReference::~MoeEntityReference() = default;

// MA 0x00215210 MoeEntityReference::ResolveTemplate
bool MoeEntityReference::validate(void* context, std::string& error) {
    if (!MoeEntity::validate(context, error))
        return false;
    if (m_referenceUid == 0 || m_library->findByUid(m_referenceUid, true))
        return true;
    error = "Reference entity could not be found";
    return false;
}

// MA 0x00214f70 (unnamed)
const char* MoeEntityReference::typeName() const {
    return "Entity Reference";
}

// MA 0x00214fc0 MoeEntityReference::ReplaceSetMember
void MoeEntityReference::replaceSetMember(std::uint32_t oldUid, std::uint32_t newUid) {
    if (oldUid == m_referenceUid)
        m_referenceUid = newUid;
    MoeEntity::replaceSetMember(oldUid, newUid);
}

// MA 0x00214f80 MoeEntityReference::CopyFrom. OpenMA: the UID is taken from
// a reference only (the original reads src's +0x74 whatever src is).
void MoeEntityReference::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MoeEntityReference")))
        m_referenceUid = static_cast<const MoeEntityReference&>(src).m_referenceUid;
    MoeEntity::copyFrom(src, keepIdentity);
}

// MA 0x00214ea0 MoeEntityReference::GetClassInfo
const moe::ClassInfo* MoeEntityReference::classInfo() const {
    static const moe::ClassInfo* const info = moeClassInfo("MoeEntityReference");
    return info;
}

// MA 0x00215130 MoeEntityReference::SaveProperties
bool MoeEntityReference::saveProperties(moe::PropertyBag& bag) {
    bag.set("ReferenceUID", Variant::makeUInt32(m_referenceUid));
    return MoeEntity::saveProperties(bag);
}

// MA 0x00215340 MoeEntityReference::LoadProperties
bool MoeEntityReference::loadProperties(const moe::PropertyBag& bag) {
    m_referenceUid = bag.get("ReferenceUID", Variant::makeUInt32(m_referenceUid)).asUInt32();
    return MoeEntity::loadProperties(bag);
}

// MA 0x00215270 MoeEntityReference::SetReferenced. The description is read
// through MA 0x0006d9a0 (the folded "+0x3c" getter) and the suffix appended.
void MoeEntityReference::setReferenced(MoeEntity* entity) {
    m_referenced = entity;
    m_referenceUid = entity ? entity->uid() : 0;
    setDescription(entity->description() + "(ref)");
}

} // namespace ma::engine
