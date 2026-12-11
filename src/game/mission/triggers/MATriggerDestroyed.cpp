#include "game/mission/triggers/MATriggerDestroyed.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityReference.h"
#include "engine/moe/MoeEntitySet.h"
#include "game/entity/MAEntity.h"
#include "game/mech/MAMech.h"
#include "game/mech/MechArmor.h"
#include "game/mission/triggers/MATrigger.h"
#include "game/world/GameClassIds.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

// MA 0x00172830 (unnamed; the constructor)
MATriggerDestroyed::MATriggerDestroyed() {
    m_flags |= engine::moe_flag::Group;
}

// MA 0x00172a80 MATriggerDestroyed::Create
std::unique_ptr<MoeEntity> MATriggerDestroyed::create() {
    return std::make_unique<MATriggerDestroyed>();
}

// MA 0x00172870 (scalar deleting), MA 0x001726a0 (the destructor)
MATriggerDestroyed::~MATriggerDestroyed() = default;

// MA 0x00172ee0 (named MAEntityShared_PostLoad; shared with MATriggerHeight)
bool MATriggerDestroyed::validate(void* context, std::string& error) {
    if (!MATrigger::validate(context, error)) // MA 0x00070e90
        return false;
    if (m_destroySet == 0 || findEntity(m_destroySet) != nullptr)
        return true;
    error = "Destroyed set does not exist";
    return false;
}

// MA 0x00172720 (unnamed)
const char* MATriggerDestroyed::typeName() const {
    return "Trigger Destroyed";
}

// MA 0x00172b70 MATriggerDestroyed::Update (assembly checked: the spawner
// test is on the member's parent; a set without members fires at once when
// combining any)
void MATriggerDestroyed::update(std::uint32_t dtMs) {
    MATrigger::update(dtMs); // MA 0x00127c00 (nothing)
    if (isIdle())            // MA 0x00175950
        return;
    bool destroyed = false;
    for (MoeEntity* c = child(); c != nullptr; c = c->sibling()) {
        if (!c->isExactly(class_ids::MoeEntityReference())) // 0x525480
            continue;
        if (isDestroyed(findEntity(static_cast<engine::MoeEntityReference*>(c)->referenceUid()))) {
            destroyed = true;
            if (m_combine == kCombineAny) {
                fire(false); // MA 0x00175c10
                return;
            }
        } else if (m_combine == kCombineAll) {
            return;
        }
    }
    if (m_destroySet != 0) {
        MoeEntity* set = findEntity(m_destroySet);
        if (set != nullptr) {
            if (!set->isKindOf(class_ids::MoeEntitySet())) { // 0x368788
                (void)set->typeName();                       // slot 4, the answer dropped
                return;
            }
            const auto& members = static_cast<engine::MoeEntitySet*>(set)->members();
            if (members.empty()) {
                destroyed = true;
                if (m_combine == kCombineAny) {
                    fire(false);
                    return;
                }
            }
            for (std::size_t i = 0; i < members.size(); ++i) {
                MoeEntity* e = findEntity(members[i]);
                if (heldBySpawner(e))
                    continue;
                if (isDestroyed(e)) {
                    destroyed = true;
                    if (m_combine == kCombineAny) {
                        fire(false);
                        return;
                    }
                } else if (m_combine == kCombineAll) {
                    return;
                }
            }
        }
    }
    if (m_combine == kCombineAll && destroyed)
        fire(false);
}

// MA 0x00172800 (named MAEntityShared_RemapEntityUID; shared with
// MATriggerHeight)
void MATriggerDestroyed::replaceSetMember(std::uint32_t oldUid, std::uint32_t newUid) {
    if (m_destroySet == oldUid)
        m_destroySet = newUid;
    MATrigger::replaceSetMember(oldUid, newUid); // MA 0x00175be0
}

// MA 0x001726c0 MATriggerDestroyed::CopyFrom. OpenMA: from this class only
// (the original ignores the answer of its IsKindOf).
void MATriggerDestroyed::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(engine::classId("MATriggerDestroyed"))) {
        const auto& t = static_cast<const MATriggerDestroyed&>(src);
        m_combine = t.m_combine;
        m_destroySet = t.m_destroySet;
        m_damageLevel = t.m_damageLevel;
    }
    MATrigger::copyFrom(src, keepIdentity); // MA 0x001758e0
}

// MA 0x00172690 MATriggerDestroyed::GetClassInfo
const moe::ClassInfo* MATriggerDestroyed::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MATriggerDestroyed");
    return info;
}

// MA 0x00172cd0 MATriggerDestroyed::SaveProperties
bool MATriggerDestroyed::saveProperties(moe::PropertyBag& bag) {
    bag.set("CombineMethod", Variant::makeInt32(m_combine));
    bag.set("DestroySet", Variant::makeUInt32(m_destroySet));
    bag.set("DamageLevel", Variant::makeUInt32(m_damageLevel));
    return MATrigger::saveProperties(bag); // MA 0x00175ff0
}

// MA 0x00172f50 MATriggerDestroyed::LoadProperties
bool MATriggerDestroyed::loadProperties(const moe::PropertyBag& bag) {
    m_combine = bag.get("CombineMethod", Variant::makeInt32(m_combine)).asInt32();
    m_destroySet = bag.get("DestroySet", Variant::makeUInt32(m_destroySet)).asUInt32();
    m_damageLevel = bag.get("DamageLevel", Variant::makeUInt32(m_damageLevel)).asUInt32();
    return MATrigger::loadProperties(bag); // MA 0x00176340
}

// MA 0x001729a0 (named maybe_MATriggerDestroyed::IsDestroyed; assembly
// checked: a 'Mech's current hit points are rounded to a float before the
// division, the other quotients stay in the x87's precision; the damage
// level is read as a signed int and 2^32 added when negative; destroyed
// when the level is not below health * 100, false for NaN)
bool MATriggerDestroyed::isDestroyed(MoeEntity* entity) const {
    if (entity == nullptr)
        return true;
    if (!entity->isKindOf(class_ids::MAEntity())) // 0x388b08
        return false;
    if (entity->hasFlag(ma_flag::NoDamage)) // flag 0x100
        return false;
    X87 health = 0.0;
    if (entity->isExactly(class_ids::MAMech())) {                       // 0x387e8c
        if (MechArmor* armor = static_cast<MAMech*>(entity)->armor()) { // +0x1e4
            const auto current = static_cast<float>(armor->hitPoints(0));
            health = static_cast<X87>(current) / static_cast<X87>(armor->maxHitPoints(0));
        }
    } else {
        const auto* e = static_cast<const MAEntity*>(entity);
        health = static_cast<X87>(e->hitPoints()) / static_cast<X87>(e->maxHitPoints());
    }
    const X87 scaled = static_cast<X87>(kPercent) * health;
    X87 level = static_cast<X87>(static_cast<std::int32_t>(m_damageLevel));
    if (static_cast<std::int32_t>(m_damageLevel) < 0)
        level += static_cast<X87>(kTwoPow32);
    return scaled <= level;
}

} // namespace ma::game
