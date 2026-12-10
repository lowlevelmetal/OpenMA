#include "game/mission/triggers/MATriggerHeight.h"

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityReference.h"
#include "engine/moe/MoeEntitySet.h"
#include "game/entity/MACorporal.h"
#include "game/world/GameClassIds.h"
#include "moe/PropertyBag.h"
#include "game/mission/triggers/MATrigger.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

// MA 0x00171d50 MATriggerHeight::MATriggerHeight
MATriggerHeight::MATriggerHeight() {
    m_flags |= engine::moe_flag::Group;
}

// MA 0x00172070 MATriggerHeight::Create
std::unique_ptr<MoeEntity> MATriggerHeight::create() {
    return std::make_unique<MATriggerHeight>();
}

// MA 0x00171da0 (scalar deleting), MA 0x00171b70 (the destructor)
MATriggerHeight::~MATriggerHeight() = default;

// MA 0x00172ee0 (named MAEntityShared_PostLoad; shared with
// MATriggerDestroyed)
bool MATriggerHeight::validate(void* context, std::string& error) {
    if (!MATrigger::validate(context, error)) // MA 0x00070e90
        return false;
    if (m_heightSet == 0 || findEntity(m_heightSet) != nullptr)
        return true;
    error = "Destroyed set does not exist";
    return false;
}

// MA 0x00171bf0 (unnamed)
const char* MATriggerHeight::typeName() const {
    return "Trigger Height";
}

// MA 0x00171f00 MATriggerHeight::Update (assembly checked: the spawner test
// is on the member's parent)
void MATriggerHeight::update(std::uint32_t dtMs) {
    MATrigger::update(dtMs); // MA 0x00127c00 (nothing)
    if (isIdle())            // MA 0x00175950
        return;
    bool passed = false;
    for (MoeEntity* c = child(); c != nullptr; c = c->sibling()) {
        if (!c->isExactly(class_ids::MoeEntityReference())) // 0x525480
            continue;
        MoeEntity* e = findEntity(static_cast<engine::MoeEntityReference*>(c)->referenceUid());
        if (passes(e)) {
            passed = true;
            if (m_combine == kCombineAny) {
                m_triggeringEntity = e->uid();
                fire(false); // MA 0x00175c10
                return;
            }
        } else if (m_combine == kCombineAll) {
            return;
        }
    }
    if (m_heightSet != 0) {
        MoeEntity* set = findEntity(m_heightSet);
        // The original asks whether the set is a MoeEntitySet, ignores the
        // answer and reads +0x74/+0x78 as its members whatever it is.
        // OpenMA: an entity that is no set is passed over.
        if (set != nullptr && set->isKindOf(class_ids::MoeEntitySet())) {
            const auto& members = static_cast<engine::MoeEntitySet*>(set)->members();
            if (members.empty())
                passed = true;
            for (std::size_t i = 0; i < members.size(); ++i) {
                MoeEntity* e = findEntity(members[i]);
                if (heldBySpawner(e))
                    continue;
                if (passes(e)) {
                    passed = true;
                    if (m_combine == kCombineAny) {
                        m_triggeringEntity = e->uid();
                        fire(false);
                        return;
                    }
                } else if (m_combine == kCombineAll) {
                    return;
                }
            }
        }
    }
    if (m_combine == kCombineAll && passed) {
        m_triggeringEntity = m_heightSet;
        fire(false);
    }
}

// MA 0x00172800 (named MAEntityShared_RemapEntityUID; shared with
// MATriggerDestroyed)
void MATriggerHeight::replaceSetMember(std::uint32_t oldUid, std::uint32_t newUid) {
    if (m_heightSet == oldUid)
        m_heightSet = newUid;
    MATrigger::replaceSetMember(oldUid, newUid); // MA 0x00175be0
}

// MA 0x00171b90 MATriggerHeight::CopyFrom. OpenMA: from this class only (the
// original ignores the answer of its IsKindOf).
void MATriggerHeight::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(engine::classId("MATriggerHeight"))) {
        const auto& t = static_cast<const MATriggerHeight&>(src);
        m_combine = t.m_combine;
        m_heightSet = t.m_heightSet;
        m_height = t.m_height;
        m_below = t.m_below;
    }
    MATrigger::copyFrom(src, keepIdentity); // MA 0x001758e0
}

// MA 0x00171b60 MATriggerHeight::GetClassInfo
const moe::ClassInfo* MATriggerHeight::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MATriggerHeight");
    return info;
}

// MA 0x00172120 MATriggerHeight::SaveProperties
bool MATriggerHeight::saveProperties(moe::PropertyBag& bag) {
    bag.set("CombineMethod", Variant::makeInt32(m_combine));
    bag.set("HeightSet", Variant::makeUInt32(m_heightSet));
    bag.set("TriggerHeight", Variant::makeFloat(m_height));
    bag.set("BelowHeight", Variant::makeBool(m_below));
    return MATrigger::saveProperties(bag); // MA 0x00175ff0
}

// MA 0x001723c0 MATriggerHeight::LoadProperties
bool MATriggerHeight::loadProperties(const moe::PropertyBag& bag) {
    m_combine = bag.get("CombineMethod", Variant::makeInt32(m_combine)).asInt32();
    m_heightSet = bag.get("DestroySet", Variant::makeUInt32(m_heightSet)).asUInt32();
    m_height = bag.get("TriggerHeight", Variant::makeFloat(m_height)).asFloat();
    m_below = bag.get("BelowHeight", Variant::makeBool(m_below)).asBool(); // MA 0x000ace10
    return MATrigger::loadProperties(bag);                                 // MA 0x00176340
}

// MA 0x00171ce0 (unnamed; assembly checked: y < height or y > height, both
// false for NaN)
bool MATriggerHeight::passes(MoeEntity* entity) const {
    if (entity == nullptr || !entity->isKindOf(class_ids::MACorporal())) // 0x387df4
        return false;
    const Vec3 position = static_cast<MACorporal*>(entity)->position(); // MA 0x000e7700
    if (m_below)
        return position.y < m_height;
    return m_height < position.y;
}

} // namespace ma::game
