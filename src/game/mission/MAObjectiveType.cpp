#include "game/mission/MAObjectiveType.h"

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

#include <algorithm>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

// MA 0x00177b20 (the constructor)
MAObjectiveType::MAObjectiveType() {
    m_flags = (m_flags & ~ma_flag::Flag400) | 0x108u;
}

// MA 0x00177d80 MAObjectiveType::Create
std::unique_ptr<MoeEntity> MAObjectiveType::create() {
    return std::make_unique<MAObjectiveType>();
}

// MA 0x00177b60 MAObjectiveType::ScalarDeletingDtor, MA 0x001779f0
MAObjectiveType::~MAObjectiveType() = default;

std::vector<std::uint32_t>& MAObjectiveType::activeList() {
    static std::vector<std::uint32_t> list; // 0x00389238, StaticInit 0x002363b0
    return list;
}

// MA 0x00177a20 MAObjectiveType::IsValidParent
bool MAObjectiveType::isValidParent(MoeEntity* parent) {
    if (parent == nullptr)
        return false;
    return parent->isKindOf(classId("MAGroup")) || parent->isKindOf(classId("MACorporal")) ||
           parent->isKindOf(classId("MADummyObj"));
}

// MA 0x00177a10
const char* MAObjectiveType::typeName() const {
    return "Objective Type";
}

// MA 0x00177ed0 (named maybe_MAObjectiveType::Activate)
bool MAObjectiveType::activate() {
    if (!MAEntity::activate()) // MA 0x00103500
        return false;
    activeList().push_back(m_uid);
    return true;
}

// MA 0x00177e70 (named maybe_MAObjectiveType::Deactivate)
void MAObjectiveType::onRemove() {
    auto& list = activeList();
    const auto it = std::find(list.begin(), list.end(), m_uid);
    if (it != list.end())
        list.erase(it);
    MAEntity::onRemove(); // MA 0x00070d20
}

// MA 0x00177ad0 MAObjectiveType::CopyFrom. The original asks
// IsKindOf(MAObjectiveType) and ignores the answer. OpenMA: copied only from
// an MAObjectiveType.
void MAObjectiveType::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAObjectiveType"))) {
        const auto& o = static_cast<const MAObjectiveType&>(src);
        m_objectiveType = o.m_objectiveType;
        m_objectiveNumber = o.m_objectiveNumber;
    }
    MAEntity::copyFrom(src, keepIdentity); // MA 0x00103380
}

// MA 0x001779e0 MAObjectiveType::GetClassInfo
const moe::ClassInfo* MAObjectiveType::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAObjectiveType");
    return info;
}

// MA 0x00177f40 MAObjectiveType::SaveProperties
bool MAObjectiveType::saveProperties(moe::PropertyBag& bag) {
    bag.set("ObjectiveType", Variant::makeInt32(m_objectiveType));
    bag.set("ObjectiveNumber", Variant::makeInt32(m_objectiveNumber));
    return MAEntity::saveProperties(bag); // MA 0x00103ae0
}

// MA 0x001780c0 MAObjectiveType::LoadProperties
bool MAObjectiveType::loadProperties(const moe::PropertyBag& bag) {
    m_objectiveType = bag.get("ObjectiveType", Variant::makeInt32(m_objectiveType)).asInt32();
    m_objectiveNumber = bag.get("ObjectiveNumber", Variant::makeInt32(m_objectiveNumber)).asInt32();
    return MAEntity::loadProperties(bag); // MA 0x00103ff0
}

// MA 0x00177d00 (unnamed)
std::int32_t MAObjectiveType::countForNation(std::int32_t nation) {
    engine::MoeEntityLibrary* lib = World::get().levelLibrary();
    if (lib == nullptr)
        return 0;
    std::int32_t count = 0;
    for (std::uint32_t uid : activeList()) {
        MoeEntity* e = lib->findByUid(uid, true);
        if (e != nullptr && e->isExactly(classId("MAObjectiveType")) &&
            static_cast<MAObjectiveType*>(e)->nation() == nation)
            ++count;
    }
    return count;
}

} // namespace ma::game
