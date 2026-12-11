#include "game/mission/actions/MAActionAttribute.h"

#include "core/X87.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntitySet.h"
#include "game/entity/MACorporal.h"
#include "game/entity/MAEntity.h"
#include "game/mech/MAMech.h"
#include "game/mech/MAMover.h"
#include "game/mission/actions/ActionClassIds.h"
#include "game/mission/actions/G29Pending.h"
#include "game/mission/actions/MAAction.h"
#include "game/mission/triggers/MATrigger.h"
#include "moe/PropertyBag.h"

#include <bit>

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

namespace {
// The two deltas modifier 6 accepts, compared as bit patterns (0x40000000,
// 0x40400000).
bool isUpgradeLevel(float delta) {
    const std::uint32_t bits = std::bit_cast<std::uint32_t>(delta);
    return bits == 0x40000000u || bits == 0x40400000u;
}
} // namespace

// MA 0x0016e600 (unnamed; the constructor)
MAActionAttribute::MAActionAttribute() {
    markAsSubclass();
}

// MA 0x0016ea10 MAActionAttribute::Create
std::unique_ptr<MoeEntity> MAActionAttribute::create() {
    return std::make_unique<MAActionAttribute>();
}

// MA 0x0016e640 (scalar deleting), MA 0x0016e430 (the destructor)
MAActionAttribute::~MAActionAttribute() = default;

// MA 0x0016ee60 (named maybe_MAActionAttribute::PostLoad)
bool MAActionAttribute::validate(void* context, std::string& error) {
    if (!MoeEntity::validate(context, error)) // MA 0x00070e90
        return false;
    if (m_entityUid != 0 && findInLibrary(m_entityUid) == nullptr) {
        error = "Attribute Entity is not found in current database";
        return false;
    }
    if (m_setUid != 0 && findInLibrary(m_setUid) == nullptr) {
        error = "Attribute set is not found in current database";
        return false;
    }
    if (m_modifier != 6 || isUpgradeLevel(m_delta))
        return true;
    error = "Minimum Weapon Upgrade Level must be set to 2 or 3!";
    return false;
}

// MA 0x0016e4a0
const char* MAActionAttribute::typeName() const {
    return "Action Attribute";
}

// MA 0x00169a00
void MAActionAttribute::replaceSetMember(std::uint32_t oldUid, std::uint32_t newUid) {
    replaceTargetUids(m_setUid, m_entityUid, oldUid, newUid);
}

// MA 0x0016e450 MAActionAttribute::CopyFrom. OpenMA: from an
// MAActionAttribute only (the original reads src's fields unchecked).
void MAActionAttribute::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(engine::classId("MAActionAttribute"))) {
        const auto& s = static_cast<const MAActionAttribute&>(src);
        m_setUid = s.m_setUid;
        m_entityUid = s.m_entityUid;
        m_modifier = s.m_modifier;
        m_delta = s.m_delta;
    }
    MAAction::copyFrom(src, keepIdentity); // MA 0x0016f260
}

// MA 0x0016e420 MAActionAttribute::GetClassInfo
const moe::ClassInfo* MAActionAttribute::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAActionAttribute");
    return info;
}

// MA 0x0016e7a0, modifier 2: the sum is stored to a float local; it is
// floored at 0 (an unordered sum stays), and when the floored value is not
// below the capacity (or unordered) the capacity is the answer, else the
// sum floored at 0 again.
float MAActionAttribute::heatAfter(X87 frameDt, float delta, float heat, float capacity) {
    const float sum = static_cast<float>(frameDt * static_cast<X87>(delta) + static_cast<X87>(heat));
    const float floored = !(sum < 0.0f) ? sum : 0.0f;
    if (!(floored < capacity))
        return capacity;
    return !(sum < 0.0f) ? sum : 0.0f;
}

// MA 0x0016e7a0 (unnamed; OpenMA: Apply). The float compares keep the
// original's polarity: an unordered (NaN) heat counts as not below zero and
// not below the capacity; a NaN delta counts as non-zero.
void MAActionAttribute::apply(MoeEntity* entity) {
    if (entity == nullptr)
        return;
    switch (m_modifier) {
    case 0: // Accuracy: MA 0x00105bd0 with float(+0x18c + delta)
        if (entity->isKindOf(action_ids::MAMover())) {
            auto* mover = static_cast<MAMover*>(entity);
            const float accuracy =
                static_cast<float>(static_cast<X87>(mover->baseAccuracy()) + static_cast<X87>(m_delta));
            mover->setBaseAccuracy(accuracy); // MA 0x00105bd0
        }
        return;
    case 1: // Engage Radius: +0x1a0 = delta
        if (entity->isKindOf(action_ids::MAMover()))
            static_cast<MAMover*>(entity)->setEngageRadius(m_delta);
        return;
    case 2: // Heat: (frame step * delta + heat), stored as a float, clamped
        if (entity->isKindOf(action_ids::MAMech())) {
            MAMech* mech = static_cast<MAMech*>(entity);
            const float heat =
                heatAfter(engine::gameTimer().frameDt(), m_delta, mech->heat(), mech->heatMax());
            mech->setHeat(heat); // MA 0x000ef050
        }
        return;
    case 3: // Invulnerable: MAEntity +0x94
        if (entity->isKindOf(action_ids::MAEntity())) {
            // OpenMA: a stand-in of an MAEntity subclass is no MAEntity here.
            if (MAEntity* e = asMAEntity(entity))
                e->setIndestructible(m_delta != 0.0f);
        }
        return;
    case 4: // JumpJet: MAMech slot 47 (+0xbc)
        if (entity->isKindOf(action_ids::MAMech()))
            static_cast<MAMech*>(entity)->setJumpRecharge(m_delta != 0.0f); // slot 47
        return;
    case 5: // Defense: MAMover slot 43 (+0xac)
        if (entity->isKindOf(action_ids::MAMover()))
            static_cast<MAMover*>(entity)->setDefense(m_delta != 0.0f, false);
        return;
    case 6: // Loadout upgrade level: MA 0x000e96d0 with ftol(delta - 1)
        if (entity->isKindOf(action_ids::MACorporal()) && isUpgradeLevel(m_delta)) {
            if (MACorporal* c = asCorporal(entity))
                c->refillWeaponGroups(ftolU32(static_cast<X87>(m_delta) - 1.0f)); // MA 0x001d0a50 _ftol2
        }
        return;
    case 7: // Infinite ammo: MA 0x000e62d0
        if (entity->isKindOf(action_ids::MACorporal())) {
            if (MACorporal* c = asCorporal(entity))
                c->resetWeaponGroups();
        }
        return;
    default:
        return;
    }
}

// MA 0x0016eb00 MAActionAttribute::Execute
void MAActionAttribute::perform(MoeEntity* source) {
    MoeEntity* entity = m_entityUid != 0 ? findInLibrary(m_entityUid) : nullptr;
    MoeEntity* setEntity = m_setUid != 0 ? findInLibrary(m_setUid) : nullptr;
    if (entity != nullptr) {
        apply(entity);
    } else if (setEntity == nullptr) {
        if (source == nullptr || !source->isKindOf(action_ids::MATrigger()))
            return;
        MoeEntity* triggering = static_cast<MATrigger*>(source)->triggeringEntity(); // MA 0x00175980
        if (triggering == nullptr)
            return;
        if (triggering->isKindOf(action_ids::MoeEntitySet()))
            setEntity = triggering;
        else
            apply(triggering);
    }
    engine::MoeEntitySet* set = asSet(setEntity);
    if (set == nullptr)
        return;
    const std::vector<std::uint32_t>& members = set->members();
    for (std::size_t i = 0; i < members.size(); ++i) {
        if (MoeEntity* member = findInLibrary(members[i]))
            apply(member);
    }
}

// MA 0x0016ebc0 MAActionAttribute::SaveProperties
bool MAActionAttribute::saveProperties(moe::PropertyBag& bag) {
    bag.set("ActionSet", Variant::makeUInt32(m_setUid));
    bag.set("ActionEntity", Variant::makeUInt32(m_entityUid));
    bag.set("Modifier", Variant::makeUInt32(m_modifier));
    bag.set("ModifierDelta", Variant::makeFloat(m_delta));
    return MAAction::saveProperties(bag); // MA 0x00070d30
}

// MA 0x0016ef40 MAActionAttribute::LoadProperties
bool MAActionAttribute::loadProperties(const moe::PropertyBag& bag) {
    m_setUid = bag.get("ActionSet", Variant::makeUInt32(m_setUid)).asUInt32();
    m_entityUid = bag.get("ActionEntity", Variant::makeUInt32(m_entityUid)).asUInt32();
    m_modifier = bag.get("Modifier", Variant::makeUInt32(m_modifier)).asUInt32();
    m_delta = bag.get("ModifierDelta", Variant::makeFloat(m_delta)).asFloat();
    return MAAction::loadProperties(bag); // MA 0x00070d30
}

} // namespace ma::game
