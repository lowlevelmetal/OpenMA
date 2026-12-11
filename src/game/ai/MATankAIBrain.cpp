#include "game/ai/MATankAIBrain.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/physics/MoePhysicsBody.h"
#include "game/ai/AIClassIds.h"
#include "game/ai/AIStates.h"
#include "game/ai/G11Pending.h"
#include "game/ai/MAPathDB.h"
#include "game/entity/MACorporal.h"
#include "game/mech/MAMover.h"

namespace ma::game {

using engine::MoeEntity;
namespace pending = g11_pending;
namespace ids = ai_class_ids;

// MA 0x00190940 MATankAIBrain::MATankAIBrain
MATankAIBrain::MATankAIBrain() {
    addState(*this, pending::MATankPatrolState_create(), ids::MAPatrol());
    addState(*this, pending::MATankDefendState_create(), ids::MADefend());
    addState(*this, pending::MATankFollowState_create(), ids::MAFollow());
    addState(*this, pending::MATankAttackState_create(), 0);
}

// MA 0x00190b80 (scalar deleting), MA 0x001908d0
MATankAIBrain::~MATankAIBrain() = default;

// MA 0x001908e0 (unnamed; OpenMA: Attach)
bool MATankAIBrain::attach(MoeEntity* owner) {
    if (!MAAIBrain::attach(owner)) // MA 0x00189fa0
        return false;
    if (owner->isKindOf(ids::MATank()) && m_unit != nullptr)
        m_radius = m_unit->engageRadius(); // +0x1a0
    return true;
}

// MA 0x00190920 (unnamed)
void MATankAIBrain::refresh() {
    refreshTarget();                // MA 0x0018a420
    m_pathDb = MAPathDB::current(); // 0x00387ae8
}

// MA 0x00190c60 (unnamed; OpenMA: SelectWeaponGroup): among the usable
// groups (MA 0x00113770 and the barrel's MA 0x0010a330(1, 0)) that do not
// charge (+0x9d), the one of the highest priority (the barrel's +0x114,
// the later on ties) whose range reaches the target; failing that the one of
// the longest range among the rest of those and the groups usable in the
// other mode (MA 0x0010a330(0, 0)). The choice is selected. A loadout
// without a selection makes its default one first (MA 0x000c6440, the
// answer unused).
MoeEntity* MATankAIBrain::selectWeaponGroup() {
    float distance = 0.0f;
    if (m_target != nullptr) {
        MACorporal* target = asCorporal(m_target);
        const Vec3 at = target && target->physicsBody() ? target->physicsBody()->state().position : Vec3{};
        const Vec3& self = m_unit->physicsBody()->state().position;
        const X87 dx = static_cast<X87>(at.x) - self.x;
        const X87 dy = static_cast<X87>(at.y) - self.y;
        const X87 dz = static_cast<X87>(at.z) - self.z;
        distance = static_cast<float>(math::sqrtClamped(static_cast<float>((dz * dz + dy * dy) + dx * dx)));
    }
    MoeEntity* loadout = m_unit->weaponLoadout(); // +0xbc
    if (loadout == nullptr || pending::MAWeaponLoadout_groupCount(loadout) == 0)
        return nullptr;
    if (pending::MAWeaponLoadout_selectedGroup(loadout) == nullptr)
        pending::MAWeaponLoadout_defaultGroup(loadout);
    std::int32_t bestPriority = 0;
    MoeEntity* byPriority = nullptr;
    MoeEntity* byRange = nullptr;
    float longest = 0.0f;
    for (MoeEntity* group = pending::MAWeaponLoadout_firstGroup(loadout); group != nullptr;
         group = pending::MAWeaponLoadout_nextGroup(loadout, group)) {
        const float range = pending::MABarrel_float(pending::MAWpnGrp_barrel(group), 0xf8);
        const std::int32_t priority = pending::MABarrel_int(pending::MAWpnGrp_barrel(group), 0x114);
        const bool usable = pending::MAWpnGrp_113770(group) != nullptr &&
                            pending::MABarrel_10a330(pending::MAWpnGrp_barrel(group), 1, 0) &&
                            !pending::MABarrel_byte(pending::MAWpnGrp_barrel(group), 0x9d);
        if (usable) {
            if (range >= distance && priority >= bestPriority) {
                bestPriority = priority;
                byPriority = group;
            } else if (range > longest) {
                longest = range;
                byRange = group;
            }
            continue;
        }
        if (pending::MAWpnGrp_113770(group) != nullptr &&
            pending::MABarrel_10a330(pending::MAWpnGrp_barrel(group), 0, 0) &&
            !pending::MABarrel_byte(pending::MAWpnGrp_barrel(group), 0x9d) && range > longest) {
            longest = range;
            byRange = group;
        }
    }
    MoeEntity* chosen = byPriority ? byPriority : byRange;
    if (chosen == nullptr)
        return nullptr;
    pending::MAWeaponLoadout_selectGroup(loadout, chosen); // MA 0x000c5150
    return chosen;
}

// MA 0x00190ba0 (unnamed; OpenMA: MoveTo)
bool MATankAIBrain::moveTo(const Vec3& point, bool run, bool face, float speed, bool /*jump*/) {
    if (!MAAIBrain::moveTo(point, run, false, 0.0f, false)) // MA 0x0018a8f0
        return false;
    float throttle;
    if (speed == 0.0f)
        throttle = run ? 100.0f : 30.0f;
    else
        throttle = static_cast<float>((static_cast<X87>(speed) / m_body->maxSpeed()) * 100.0f);
    AISteerParams params;
    params.throttlePercent = throttle;
    params.face = face;
    pending::AISteering_setTarget(m_steering, point); // MA 0x0019e3c0
    Vec3 steered;
    pending::AISteering_steer(m_steering, steered, params);                               // MA 0x0019fbf0
    const bool arrived = pending::withinDistance(m_body->state().position, point, 10.0f); // MA 0x00114120
    probeAhead(true);
    return arrived;
}

} // namespace ma::game
