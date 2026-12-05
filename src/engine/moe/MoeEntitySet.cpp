#include "engine/moe/MoeEntitySet.h"

#include "engine/bootstrap/Registry.h"
#include "moe/PropertyBag.h"

#include <algorithm>
#include <format>

namespace ma::engine {

using moe::Variant;

// --- MoeEntitySet ----------------------------------------------------------------

// MA 0x00070fb0 (unnamed; the constructor)
MoeEntitySet::MoeEntitySet() {
    m_flags = (m_flags & ~moe_flag::Templated) | moe_flag::SetLike;
}

// MA 0x00071050 MoeEntitySet::Create
std::unique_ptr<MoeEntity> MoeEntitySet::create() {
    return std::make_unique<MoeEntitySet>();
}

// MA 0x00070ff0 (unnamed; the destructor)
MoeEntitySet::~MoeEntitySet() = default;

// MA 0x00070eb0 (unnamed): IsKindOf(MoeGroupSet), the class id global 0x36877c.
bool MoeEntitySet::isValidParent(MoeEntity* parent) {
    if (!parent)
        return false;
    return parent->isKindOf(classId("MoeGroupSet"));
}

// MA 0x00070ed0 (unnamed)
const char* MoeEntitySet::typeName() const {
    return "Entity Set";
}

// MA 0x00070ee0 (unnamed)
void MoeEntitySet::replaceSetMember(std::uint32_t oldUid, std::uint32_t newUid) {
    const auto it = std::ranges::find(m_members, oldUid);
    if (it != m_members.end())
        *it = newUid;
    MoeEntity::replaceSetMember(oldUid, newUid);
}

// MA 0x00070f70 (unnamed)
void MoeEntitySet::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity) {
        // OpenMA: the original copies src's +0x74 vector whatever src is.
        if (const MoeEntitySet* set = MoeEntitySet::fromEntity(&src); set && set != this)
            m_members = set->m_members;
    }
    MoeEntity::copyFrom(src, keepIdentity);
}

// MA 0x00070e80 MoeEntitySet::GetClassInfo
const moe::ClassInfo* MoeEntitySet::classInfo() const {
    static const moe::ClassInfo* const info = moeClassInfo("MoeEntitySet");
    return info;
}

// MA 0x000711d0 MoeEntitySet::SaveProperties
bool MoeEntitySet::saveProperties(moe::PropertyBag& bag) {
    bag.set("MoeEntitySetCount", Variant::makeInt32(static_cast<std::int32_t>(m_members.size())));
    std::int32_t i = 0;
    for (const std::uint32_t member : m_members) {
        bag.set(std::format("MoeEntitySetMember{}", i), Variant::makeUInt32(member));
        ++i;
    }
    return MoeEntity::saveProperties(bag);
}

// MA 0x000713e0 MoeEntitySet::LoadProperties
bool MoeEntitySet::loadProperties(const moe::PropertyBag& bag) {
    const std::int32_t count = bag.get("MoeEntitySetCount", Variant::makeInt32(0)).asInt32();
    m_members.clear();
    for (std::int32_t i = 0; i < count; ++i) {
        const std::uint32_t member =
            bag.get(std::format("MoeEntitySetMember{}", i), Variant::makeUInt32(0)).asUInt32();
        if (member != 0)
            m_members.push_back(member);
    }
    return MoeEntity::loadProperties(bag);
}

// MA 0x00071160
void MoeEntitySet::addMember(const MoeEntity* entity) {
    if (!entity)
        return;
    if (std::ranges::find(m_members, entity->uid()) != m_members.end())
        return;
    m_members.push_back(entity->uid());
}

// MA 0x00070f20
void MoeEntitySet::removeMember(const MoeEntity* entity) {
    if (!entity)
        return;
    const auto it = std::ranges::find(m_members, entity->uid());
    if (it != m_members.end())
        m_members.erase(it);
}

MoeEntitySet* MoeEntitySet::fromEntity(MoeEntity* entity) {
    if (!entity || !entity->isKindOf(classId("MoeEntitySet")))
        return nullptr;
    return static_cast<MoeEntitySet*>(entity);
}

const MoeEntitySet* MoeEntitySet::fromEntity(const MoeEntity* entity) {
    if (!entity || !entity->isKindOf(classId("MoeEntitySet")))
        return nullptr;
    return static_cast<const MoeEntitySet*>(entity);
}

// --- MoeGroupSet ---------------------------------------------------------------

// MA 0x00070cc0 (unnamed; the constructor)
MoeGroupSet::MoeGroupSet() {
    m_flags = (m_flags & ~(moe_flag::SetLike | moe_flag::Templated)) | moe_flag::Group;
}

// MA 0x00070d80 MoeGroupSet::Create
std::unique_ptr<MoeEntity> MoeGroupSet::create() {
    return std::make_unique<MoeGroupSet>();
}

// MA 0x00070cf0 (unnamed; the destructor)
MoeGroupSet::~MoeGroupSet() = default;

// MA 0x00070d40 (unnamed)
bool MoeGroupSet::isValidParent(MoeEntity* parent) {
    if (!parent)
        return false;
    return parent->parent() == nullptr;
}

// MA 0x00070cb0 MoeGroupSet::GetClassInfo
const moe::ClassInfo* MoeGroupSet::classInfo() const {
    static const moe::ClassInfo* const info = moeClassInfo("MoeGroupSet");
    return info;
}

} // namespace ma::engine
