#include "moe/Entity.h"

#include "moe/ClassRegistry.h"
#include "moe/EntityLibrary.h"

#include <format>

namespace ma::moe {

Entity::Entity(std::uint32_t classId) : m_classId(classId) {}

Entity::~Entity() = default;

bool Entity::loadProperties(const PropertyBag& /*bag*/) {
    return true;
}

// MA 0x0006e570 MoeEntity::LoadBaseProperties. Each key is read with a
// default of the field's type; where the default is the current field the
// constructor's value survives a missing key, except VisibleEntity, whose
// default is 1 whatever the field holds.
void Entity::loadBaseProperties(const PropertyBag& bag, bool withLinks) {
    m_description = bag.get("Description", Variant::makeString("")).asString();

    if (bag.get("OverrideTemplate", Variant::makeInt32(0)).asInt32() != 0)
        m_flags |= entity_flag::OverrideTemplate;
    else
        m_flags &= ~entity_flag::OverrideTemplate;

    m_templateId = bag.get("TemplateID", Variant::makeUInt32(m_templateId)).asUInt32();
    m_creationTime = bag.get("CreationTime", Variant::makeUInt32(m_creationTime)).asUInt32();
    m_visible = bag.get("VisibleEntity", Variant::makeInt32(1)).asInt32() != 0;
    m_collidable = bag.get("IsCollidable", Variant::makeInt32(m_collidable ? 1 : 0)).asInt32() != 0;

    // The member list is emptied first; zero UIDs are skipped. A negative
    // count reads nothing.
    const std::int32_t setCount = bag.get("SetCount", Variant::makeInt32(0)).asInt32();
    m_setMembers.clear();
    for (std::int32_t i = 0; i < setCount; ++i) {
        const std::uint32_t member =
            bag.get(std::format("SetMember{}", i), Variant::makeUInt32(0)).asUInt32();
        if (member != 0)
            m_setMembers.push_back(member);
    }

    if (!withLinks)
        return;
    // The links name file UIDs. A missing key reads as 0, which resolves to
    // null unless an entity of the stream has file UID 0.
    const auto link = [&](std::string_view key) -> Entity* {
        const std::uint32_t fileUid = bag.get(key, Variant::makeInt32(0)).asUInt32();
        return m_library ? m_library->findByFileUid(fileUid) : nullptr;
    };
    setParent(link("parent"));
    setChild(link("child"));
    setSibling(link("sibling"));
}

bool Entity::isKindOf(std::uint32_t classId) const {
    return moe::isKindOf(ClassFamily::Moe, m_classId, classId);
}

} // namespace ma::moe
