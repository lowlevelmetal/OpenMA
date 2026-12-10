#include "game/mission/triggers/MATrigger.h"

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "game/mission/MissionState.h"
#include "game/mission/actions/MAAction.h"
#include "game/mission/triggers/G28Pending.h"
#include "game/mission/triggers/MAMsg.h"
#include "game/player/GameOptions.h"
#include "game/world/GameClassIds.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

#include <algorithm>

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

// MA 0x00175d20 MATrigger::MATrigger
MATrigger::MATrigger() {
    m_updateChildren = false;
    m_flags &= ~engine::moe_flag::Templated;
}

// MA 0x00175ec0 MATrigger::Create
std::unique_ptr<MoeEntity> MATrigger::create() {
    return std::make_unique<MATrigger>();
}

// MA 0x00175f70 (scalar deleting), MA 0x00175d90 (the destructor)
MATrigger::~MATrigger() = default;

// MA 0x00175df0 MATrigger::IsValidParent (and its copies MA 0x001025d0 and
// 0x001732c0). The original asks MA 0x0006ddb0 (unit E15, not ported: the
// class infos walked by name, compared without case) for "MAGroup", then
// "MARoot"; IsKindOf by class id answers the same for the registered classes.
bool MATrigger::isValidParent(MoeEntity* parent) {
    if (parent == nullptr)
        return false;
    return parent->isKindOf(class_ids::MAGroup()) || parent->isKindOf(class_ids::MARoot());
}

// MA 0x001757a0 (unnamed)
const char* MATrigger::typeName() const {
    return "Trigger (Generic)";
}

// MA 0x00175be0 (named MAEntityShared_RemapEntityUID). OpenMA: when the first
// target is not oldUid the original loops forever on it; the port goes on.
void MATrigger::replaceSetMember(std::uint32_t oldUid, std::uint32_t newUid) {
    if (!m_targets.empty() && m_targets.front() == oldUid)
        m_targets.front() = newUid;
    MoeEntity::replaceSetMember(oldUid, newUid); // MA 0x0006dac0
}

// MA 0x001758e0 MATrigger::CopyFrom. OpenMA: the fields are taken from a
// trigger only (the original asks whether src is one, ignores the answer and
// reads src's fields whatever src is).
void MATrigger::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(class_ids::MATrigger())) {
        const auto& t = static_cast<const MATrigger&>(src);
        m_autoReset = t.m_autoReset;
        m_fired = t.m_fired;
        m_enabled = t.m_enabled;
        m_missionVariable = t.m_missionVariable;
        m_variableState = t.m_variableState;
    }
    MoeEntity::copyFrom(src, keepIdentity); // MA 0x0006e430
}

// MA 0x00175790 MATrigger::GetClassInfo
const moe::ClassInfo* MATrigger::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MATrigger");
    return info;
}

// MA 0x00011b30 (nothing)
void MATrigger::onEnabledChanged(bool /*enabled*/) {}

// MA 0x00175b50 (named MAEntityShared_FireOnTarget). The argument is not
// read: every target the library finds gets a message.
void MATrigger::fireOnTarget(MoeEntity* /*target*/) {
    for (std::size_t i = 0; i < m_targets.size(); ++i) {
        MoeEntity* target = findEntity(m_targets[i]);
        if (target == nullptr)
            continue;
        MATriggerMsg msg(target, this); // MA 0x00195110
        msg.post();                     // MA 0x001951b0
    } // MA 0x00195170 (the message's destructor)
}

// MA 0x00175ff0 MATrigger::SaveProperties
bool MATrigger::saveProperties(moe::PropertyBag& bag) {
    bag.set("TriggerFired", Variant::makeInt32(m_fired ? 1 : 0));
    bag.set("TriggerAutoReset", Variant::makeInt32(m_autoReset ? 1 : 0));
    bag.set("TriggerEnabled", Variant::makeInt32(m_enabled ? 1 : 0));
    bag.set("MissionVariable", Variant::makeInt32(m_missionVariable));
    bag.set("VariableState", Variant::makeInt32(m_variableState ? 1 : 0));
    return MoeEntity::saveProperties(bag); // MA 0x00071750
}

// MA 0x00176340 MATrigger::LoadProperties
bool MATrigger::loadProperties(const moe::PropertyBag& bag) {
    m_fired = bag.get("TriggerFired", Variant::makeInt32(m_fired ? 1 : 0)).asInt32() != 0;
    m_autoReset = bag.get("TriggerAutoReset", Variant::makeInt32(m_autoReset ? 1 : 0)).asInt32() != 0;
    m_enabled = bag.get("TriggerEnabled", Variant::makeInt32(m_enabled ? 1 : 0)).asInt32() != 0;
    m_missionVariable = bag.get("MissionVariable", Variant::makeInt32(m_missionVariable)).asInt32();
    m_variableState = bag.get("VariableState", Variant::makeInt32(m_variableState ? 1 : 0)).asInt32() != 0;
    return MoeEntity::loadProperties(bag); // MA 0x00071750
}

// MA 0x00175950 MATrigger::IsIdle
bool MATrigger::isIdle() const {
    if (!m_enabled)
        return true;
    return m_fired;
}

// MA 0x00175980 MATrigger::GetTriggeringEntity
MoeEntity* MATrigger::triggeringEntity() const {
    if (m_triggeringEntity == 0)
        return nullptr;
    return findEntity(m_triggeringEntity);
}

// MA 0x001759a0 MATrigger::SetEnabled
void MATrigger::setEnabled(bool enabled) {
    if (m_enabled != enabled)
        onEnabledChanged(enabled); // slot 21
    m_enabled = enabled;
}

// MA 0x00175c10 MATrigger::Fire
void MATrigger::fire(bool force) {
    if (!force) {
        if (m_fired)
            return;
        World& world = World::get(); // MA 0x000cb000
        if (GameOptions::get().isMultiplayer()) {
            if (!world.netIsHost()) // MA 0x000c7260
                return;
            world.netSendTriggerFired(this); // MA 0x000c7270
            if (!m_autoReset)
                m_fired = true;
            return;
        }
        if (hasMissionVariable() && !missionVariableMatches())
            return;
    }
    if (!m_autoReset)
        m_fired = true;
    // Dead targets leave the list (a memmove over the rest); the live ones go
    // to slot 22 in order.
    for (std::size_t i = 0; i < m_targets.size();) {
        MoeEntity* target = findEntity(m_targets[i]);
        if (target == nullptr) {
            m_targets.erase(m_targets.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        fireOnTarget(target); // slot 22
        ++i;
    }
    static const std::uint32_t actionId = engine::classId("MAAction"); // 0x38919c
    for (MoeEntity* c = child(); c != nullptr; c = c->sibling()) {
        if (c->isKindOf(actionId))
            static_cast<MAAction*>(c)->perform(this); // slot 21 // slot 21
    }
}

// MA 0x00175f90 (unnamed)
void MATrigger::addTarget(const MoeEntity& entity) {
    if (std::ranges::find(m_targets, entity.uid()) != m_targets.end())
        return;
    m_targets.push_back(entity.uid());
}

bool MATrigger::hasMissionVariable() const {
    return m_missionVariable > 0 && m_missionVariable < kMissionVariableCount;
}

bool MATrigger::missionVariableMatches() const {
    return MissionState::get().variable(m_missionVariable) == static_cast<std::uint8_t>(m_variableState);
}

MoeEntity* MATrigger::findEntity(std::uint32_t uid) const {
    if (m_library == nullptr)
        return nullptr;
    return m_library->findByUid(uid, true); // MA 0x0006bf50
}

bool MATrigger::heldBySpawner(const MoeEntity* member) {
    if (member == nullptr || member->parent() == nullptr)
        return false;
    return member->parent()->isKindOf(class_ids::MASpawner()); // 0x388bf4
}

MATrigger* asTrigger(MoeEntity* entity) {
    return entity != nullptr && entity->isKindOf(class_ids::MATrigger()) ? static_cast<MATrigger*>(entity)
                                                                         : nullptr;
}

} // namespace ma::game
