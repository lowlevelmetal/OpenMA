#include "engine/moe/MoeEntity.h"

#include "core/Log.h"
#include "core/StringUtil.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeEntitySet.h"
#include "engine/moe/MoeMsg.h"
#include "moe/ClassRegistry.h"
#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"

#include <algorithm>
#include <format>

namespace ma::engine {

using moe::Variant;

const moe::ClassInfo* moeClassInfo(std::string_view name) {
    const moe::ClassInfo* info = moe::findClassByName(moe::ClassFamily::Moe, name);
    if (!info)
        log::error("moe: no registered class {}", name);
    return info;
}

// MA 0x0006dbb0 MoeEntity::MoeEntity. The members' initialisers hold the
// constructor's values; the owner and the flags are set last, as there.
MoeEntity::MoeEntity() {
    setOwner(this); // MA 0x00070b20 MoeTreeNode::SetOwner(this)
    m_flags = (m_flags & ~moe_flag::Group) | moe_flag::ConstructorDefault;
}

// MA 0x0006dcd0 MoeEntity::~MoeEntity: the memberships emptied, the owned
// stream reader (if any) freed, then the members and bases.
MoeEntity::~MoeEntity() {
    m_setMemberships.clear();
}

// MA 0x0006dfc0 MoeEntity::Create
std::unique_ptr<MoeEntity> MoeEntity::create() {
    return std::make_unique<MoeEntity>();
}

// The class name an entity is compared by: its class's (slot 20), or, for a
// stand-in, the name of the class it stands in for (OpenMA: until that class
// is ported, a stand-in answers GetClassInfo as a MoeEntity, and every
// stand-in would match every other).
namespace {
std::string_view comparedClassName(const MoeEntity& e) {
    if (e.standInFor() != 0) {
        if (const moe::ClassInfo* info = moe::findClass(moe::ClassFamily::Moe, e.standInFor()))
            return info->name;
    }
    return e.classInfo()->name;
}
} // namespace

// MA 0x0006e300 MoeEntity::ResolveTemplate (slot 2)
bool MoeEntity::validate(void* /*context*/, std::string& error) {
    MoeEntityLibrary* templates = m_library ? m_library->templateLibrary() : nullptr;
    if (templates && m_templateId != 0) {
        const MoeEntity* tpl = templates->findByUid(m_templateId, true);
        if (!tpl) {
            error = "Entity has a missing template (check global library)";
            return false;
        }
        const std::string mine(comparedClassName(*this));
        if (!str::iequals(comparedClassName(*tpl), mine)) {
            error = "Entity template does not match class";
            return false;
        }
    }
    return true;
}

// MA 0x00071750 (the shared "return true" stub), slot 3
bool MoeEntity::isValidParent(MoeEntity* /*parent*/) {
    return true;
}

// MA 0x0006d690 MoeEntity::GetClassName
const char* MoeEntity::typeName() const {
    return classInfo()->name.data();
}

// MA 0x0006d820 MoeEntity::SetCollidable
void MoeEntity::setCollidable(bool collidable) {
    m_collidable = collidable;
}

// MA 0x0006d830 MoeEntity::IsCollidable
bool MoeEntity::isCollidable() const {
    return m_collidable;
}

// MA 0x00011b30 (no-op), slot 7
void MoeEntity::update(std::uint32_t /*dtMs*/) {}

// MA 0x00011b30 (no-op), slot 8
void MoeEntity::execute(std::uint32_t /*dtMs*/) {}

// MA 0x0006daf0 MoeEntity::ResolveSetMembers (slot 9): each recorded set UID
// that the owner library's UID map resolves makes that set list this entity;
// a UID that resolves to nothing is erased (and the next one is then at the
// same place). Answers true.
bool MoeEntity::activate() {
    std::size_t i = 0;
    while (i < m_setMemberships.size()) {
        MoeEntity* set = m_library->findByUid(m_setMemberships[i], true);
        if (!set) {
            m_setMemberships.erase(m_setMemberships.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        (void)set->classInfo(); // read and ignored by the original
        if (MoeEntitySet* s = MoeEntitySet::fromEntity(set)) {
            s->addMember(this);
        } else {
            // OpenMA: the original treats any entity named here as a set and
            // would write into its fields; retail data names only sets.
            log::warn("moe: entity {:#x} names {:#x}, which is not a MoeEntitySet, as its set", m_uid,
                      m_setMemberships[i]);
        }
        ++i;
    }
    return true;
}

// MA 0x000117e0 (no-op), slot 10
void MoeEntity::onRemove() {}

// MA 0x00011690 (true), slot 11
bool MoeEntity::preActivate() {
    return true;
}

// MA 0x0006dac0 MoeEntity::ReplaceSetMember
void MoeEntity::replaceSetMember(std::uint32_t oldUid, std::uint32_t newUid) {
    const auto it = std::ranges::find(m_setMemberships, oldUid);
    if (it != m_setMemberships.end())
        *it = newUid;
}

// MA 0x0006e430 MoeEntity::CopyFrom
void MoeEntity::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity) {
        m_templateId = src.m_templateId;
        m_drawHelper = src.m_drawHelper;
        m_creationTime = src.m_creationTime;
        m_setMemberships = src.m_setMemberships;
        if (&src != this)
            m_description = src.m_description;
    }
    m_collidable = src.m_collidable;
    m_visible = src.m_visible;
}

// MA 0x0006dcb0 MoeEntity::SetVisible
void MoeEntity::setVisible(bool visible) {
    m_visible = visible;
}

// MA 0x000117e0 (no-op), slot 19
void MoeEntity::drawHelper() {}

// MA 0x0006d430 MoeEntity::GetClassInfo
const moe::ClassInfo* MoeEntity::classInfo() const {
    static const moe::ClassInfo* const info = moeClassInfo("MoeEntity");
    return info;
}

// MA 0x0006d990: MA 0x00071640 reads the message's +8 (its type); the
// answer is dropped.
void MoeEntity::handleMessage(MoeMsg& msg) {
    (void)msg.type();
}

// MA 0x0006dcc0 MoeEntity::IsExecuteEnabled_adj
bool MoeEntity::isExecuteEnabled() const {
    return hasFlag(moe_flag::ExecuteEnabled);
}

// MA 0x0006e410 (unnamed)
void MoeEntity::setDescription(const std::string& description) {
    if (&description != &m_description)
        m_description = description;
}

// MA 0x0006d630 MoeEntity::IsKindOf: the class infos are walked through their
// parents (the original resolves each parent pointer on first use with MA
// 0x0006c770 MoeClassInfo::FindById; MoeEntity's parent id names no class).
bool MoeEntity::isKindOf(std::uint32_t classId) const {
    for (const moe::ClassInfo* info = classInfo(); info;
         info = moe::findClass(moe::ClassFamily::Moe, info->parentId)) {
        if (info->id == classId)
            return true;
    }
    return false;
}

// MA 0x0006d670 MoeEntity::IsExactly
bool MoeEntity::isExactly(std::uint32_t classId) const {
    return classInfo()->id == classId;
}

// MA 0x0006d6a0 MoeEntity::SetPendingDelete
void MoeEntity::setPendingDelete(bool pending) {
    if (hasFlag(moe_flag::PendingDelete) == pending)
        return;
    if (!pending) {
        m_flags &= ~moe_flag::PendingDelete;
        m_library->unqueueDelete(*this);
        return;
    }
    m_flags |= moe_flag::PendingDelete;
    m_library->queueDelete(*this);
}

// MA 0x0006d6f0: the original inlines IsKindOf over each child's class
// chain, then confirms with IsKindOf on the child.
MoeEntity* MoeEntity::findChildOfClass(std::uint32_t classId) const {
    for (MoeEntity* c = m_child; c; c = c->sibling()) {
        if (c->isKindOf(classId))
            return c;
    }
    return nullptr;
}

// MA 0x0006d760
MoeEntity* MoeEntity::findNextSiblingOfClass(std::uint32_t classId) const {
    for (MoeEntity* c = m_sibling; c; c = c->sibling()) {
        if (c->isKindOf(classId))
            return c;
    }
    return nullptr;
}

// MA 0x0006d7d0
MoeEntity* MoeEntity::findPrevSiblingOfClass(std::uint32_t classId) const {
    if (!m_parent || m_parent->child() == m_owner)
        return nullptr;
    MoeEntity* found = nullptr;
    for (MoeEntity* c = m_parent->child(); c && c != m_owner; c = c->sibling()) {
        if (c->isKindOf(classId))
            found = c;
    }
    return found;
}

// MA 0x0006bd70
MoeEntity* MoeEntity::findChildExactly(std::uint32_t classId) const {
    for (MoeEntity* c = m_child; c; c = c->sibling()) {
        if (c->classInfo()->id == classId)
            return c;
    }
    return nullptr;
}

// MA 0x0006bdf0 (the CRT's _stricmp)
MoeEntity* MoeEntity::findChildByClassName(std::string_view name) const {
    for (MoeEntity* c = m_child; c; c = c->sibling()) {
        if (str::iequals(c->classInfo()->name, name))
            return c;
    }
    return nullptr;
}

// MA 0x0006d940: each child's subtree counted post-order (the callback MA
// 0x001aa040 adds one and goes on; it never stops a walk, so the original's
// "count - 1" for a stopped walk cannot happen).
int MoeEntity::countDescendants() const {
    int count = 0;
    for (MoeEntity* c = m_child; c;) {
        MoeEntity* next = c->sibling();
        const bool done = traversePostOrder(*c, [&count](MoeEntity&) {
            ++count;
            return true;
        });
        if (!done)
            return count - 1;
        c = next;
    }
    return count;
}

// MA 0x0006bbe0 MoeEntity::CountTree
int MoeEntity::countTree() const {
    return countDescendants() + 1;
}

// MA 0x0006e570 MoeEntity::LoadBaseProperties. Each key is read with a
// default of the field's type; where the default holds the current field the
// constructor's value survives a missing key. VisibleEntity's default is 1
// whatever the field holds; OverrideTemplate's and SetCount's are 0.
bool MoeEntity::loadBaseProperties(const moe::PropertyBag& bag, bool withLinks) {
    // MA 0x0006e490 turns the value into a string (ConvertFrom when it is not
    // one); the default is the empty string.
    m_description = bag.get("Description", Variant::makeString("")).asString();

    if (bag.get("OverrideTemplate", Variant::makeInt32(0)).asInt32() == 0)
        m_flags &= ~moe_flag::OverrideTemplate;
    else
        m_flags |= moe_flag::OverrideTemplate;

    m_templateId = bag.get("TemplateID", Variant::makeUInt32(m_templateId)).asUInt32();
    m_creationTime = bag.get("CreationTime", Variant::makeUInt32(m_creationTime)).asUInt32();
    m_visible = bag.get("VisibleEntity", Variant::makeInt32(1)).asInt32() != 0;
    m_collidable = bag.get("IsCollidable", Variant::makeInt32(m_collidable ? 1 : 0)).asInt32() != 0;

    const std::int32_t setCount = bag.get("SetCount", Variant::makeInt32(0)).asInt32();
    m_setMemberships.clear();
    for (std::int32_t i = 0; i < setCount; ++i) {
        const std::uint32_t set = bag.get(std::format("SetMember{}", i), Variant::makeUInt32(0)).asUInt32();
        if (set != 0)
            m_setMemberships.push_back(set);
    }

    if (withLinks) {
        // File UIDs (int32 0 when missing) through the library's file-UID map.
        const auto link = [&](std::string_view key) -> MoeEntity* {
            const std::uint32_t fileUid = bag.get(key, Variant::makeInt32(0)).asUInt32();
            return m_library ? m_library->findByFileUid(fileUid) : nullptr;
        };
        setParent(link("parent"));
        setChild(link("child"));
        setSibling(link("sibling"));
    }
    return true;
}

// MA 0x0006e090
void MoeEntity::addSetMembership(MoeEntitySet* set) {
    if (!set)
        return;
    if (std::ranges::find(m_setMemberships, set->uid()) != m_setMemberships.end())
        return;
    set->addMember(this);
    m_setMemberships.push_back(set->uid());
}

// MA 0x0006db50
void MoeEntity::removeSetMembership(MoeEntity* set, bool notify) {
    if (!set)
        return;
    const auto it = std::ranges::find(m_setMemberships, set->uid());
    if (it == m_setMemberships.end())
        return;
    if (notify) {
        if (MoeEntitySet* s = MoeEntitySet::fromEntity(set))
            s->removeMember(this);
    }
    m_setMemberships.erase(it);
}

// MA 0x00071750: MoePropertyInterface's own slots answer true.
bool MoePropertyInterface::saveProperties(moe::PropertyBag& /*bag*/) {
    return true;
}

bool MoePropertyInterface::loadProperties(const moe::PropertyBag& /*bag*/) {
    return true;
}

} // namespace ma::engine
