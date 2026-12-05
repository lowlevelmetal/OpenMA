#pragma once

// The base of every Moe entity: the fields of the original's MoeEntity (0x74
// bytes) that the entity stream loader fills. The ported entity classes
// derive from it; until they exist the library creates plain Entities that
// carry their class id.

#include "moe/PropertyBag.h"

#include <cstdint>
#include <string>
#include <vector>

namespace ma::moe {

class EntityLibrary;

// The entity flags word (+0x04) as far as this module uses it.
namespace entity_flag {
inline constexpr std::uint32_t Loading = 0x2;           // set while the stream loads it
inline constexpr std::uint32_t OverrideTemplate = 0x10; // key OverrideTemplate
inline constexpr std::uint32_t ExecuteEnabled = 0x800;  // set by the activation pass
inline constexpr std::uint32_t PendingDelete = 0x8000;  // lookups by UID skip it
// MA 0x0006dbb0 MoeEntity::MoeEntity: flags = (flags & ~0x8) | 0x1a0 over the
// tree node's 0.
inline constexpr std::uint32_t ConstructorDefault = 0x1a0;
} // namespace entity_flag

class Entity {
public:
    // MA 0x0006dbb0 MoeEntity::MoeEntity: UID, template id and creation time
    // 0, visible, children updated (+0x35), not collidable, DrawHelper on.
    explicit Entity(std::uint32_t classId);
    virtual ~Entity();
    Entity(const Entity&) = delete;
    Entity& operator=(const Entity&) = delete;

    // Slot 1 of the serializable interface at +0x20 (LoadProperties), called
    // by the loader after every entity's base properties are in.
    // MoeEntity's own (MA 0x00071750) only returns true.
    virtual bool loadProperties(const PropertyBag& bag);

    // MA 0x0006e570 MoeEntity::LoadBaseProperties(bag, withLinks): the keys
    // every entity carries (Description, OverrideTemplate, TemplateID,
    // CreationTime, VisibleEntity, IsCollidable, SetCount/SetMember%d) and,
    // for a stream load, the tree links parent/child/sibling, given as file
    // UIDs and resolved through the library's file-UID map.
    void loadBaseProperties(const PropertyBag& bag, bool withLinks);

    // MA 0x0006d630 MoeEntity::IsKindOf: this entity's class or one of its
    // ancestors has `classId` (MoeClassInfo registry).
    bool isKindOf(std::uint32_t classId) const;

    // The MoeClassInfo id the entity was created as (GetClassInfo()->id);
    // MoeEntity's for an unregistered stream class.
    std::uint32_t classId() const { return m_classId; }

    std::uint32_t flags() const { return m_flags; }
    void setFlags(std::uint32_t flags) { m_flags = flags; }
    bool hasFlag(std::uint32_t f) const { return (m_flags & f) != 0; }

    // Tree links (MoeTreeNode +0x08 parent, +0x0c next sibling, +0x10 first child).
    Entity* parent() const { return m_parent; }
    Entity* sibling() const { return m_sibling; }
    Entity* child() const { return m_child; }
    void setParent(Entity* e) { m_parent = e; }   // MA 0x00071650 MoeTreeNode::SetParent
    void setSibling(Entity* e) { m_sibling = e; } // MA 0x00071670 MoeTreeNode::SetSibling
    void setChild(Entity* e) { m_child = e; }     // MA 0x00071690 MoeTreeNode::SetChild

    std::uint32_t uid() const { return m_uid; }         // +0x28
    std::uint32_t fileUid() const { return m_fileUid; } // +0x5c, the UID in the stream
    std::uint32_t templateId() const { return m_templateId; }
    std::uint32_t creationTime() const { return m_creationTime; }
    bool visible() const { return m_visible; }
    bool updatesChildren() const { return m_updateChildren; }
    bool collidable() const { return m_collidable; }
    bool drawHelper() const { return m_drawHelper; }
    const std::string& description() const { return m_description; }
    const std::vector<std::uint32_t>& setMembers() const { return m_setMembers; }
    EntityLibrary* library() const { return m_library; }

    void setTemplateId(std::uint32_t id) { m_templateId = id; }
    void setCreationTime(std::uint32_t t) { m_creationTime = t; }
    void setVisible(bool v) { m_visible = v; }
    void setUpdatesChildren(bool v) { m_updateChildren = v; }
    void setCollidable(bool v) { m_collidable = v; }
    void setDescription(std::string d) { m_description = std::move(d); }

private:
    friend class EntityLibrary;

    std::uint32_t m_classId;
    std::uint32_t m_flags = entity_flag::ConstructorDefault;
    Entity* m_parent = nullptr;
    Entity* m_sibling = nullptr;
    Entity* m_child = nullptr;
    std::uint32_t m_uid = 0;
    std::uint32_t m_templateId = 0;
    std::uint32_t m_creationTime = 0;
    bool m_visible = true;        // +0x34
    bool m_updateChildren = true; // +0x35 (0 in MANoIteration, triggers, spawners)
    bool m_collidable = false;    // +0x36
    std::string m_description;    // +0x3c
    std::vector<std::uint32_t> m_setMembers;
    bool m_drawHelper = true; // +0x58
    std::uint32_t m_fileUid = 0;
    EntityLibrary* m_library = nullptr; // +0x68
    std::uint64_t m_serial = 0;         // creation order: the library list's order
};

} // namespace ma::moe
