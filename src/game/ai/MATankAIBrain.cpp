#include "game/ai/MATankAIBrain.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/physics/MoePhysicsBody.h"
#include "game/ai/AIClassIds.h"
#include "game/ai/AIStates.h"
#include "game/ai/MAPathDB.h"
#include "game/ai/states/MATankStates.h"
#include "game/entity/MACorporal.h"
#include "game/mech/MAMover.h"
#include "game/weapons/MABarrel.h"
#include "game/weapons/MAWeaponLoadout.h"
#include "game/weapons/MAWpnGrp.h"

namespace ma::game {

using engine::MoeEntity;
namespace ids = ai_class_ids;

// MA 0x00190940 MATankAIBrain::MATankAIBrain
MATankAIBrain::MATankAIBrain() {
    addState(*this, std::make_unique<MATankPatrolState>(), ids::MAPatrol());
    addState(*this, std::make_unique<MATankDefendState>(), ids::MADefend());
    addState(*this, std::make_unique<MATankFollowState>(), ids::MAFollow());
    addState(*this, std::make_unique<MATankAttackState>(), 0);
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
    if (loadout == nullptr || asWeaponLoadout(loadout)->groupCount() == 0)
        return nullptr;
    if (asWeaponLoadout(const_cast<MoeEntity*>(loadout))->cursor() == nullptr)
        asWeaponLoadout(loadout)->nextGroupCursor();
    std::int32_t bestPriority = 0;
    MoeEntity* byPriority = nullptr;
    MoeEntity* byRange = nullptr;
    float longest = 0.0f;
    for (MoeEntity* group = asWeaponLoadout(loadout)->firstGroup(); group != nullptr;
         group = MAWeaponLoadout::nextGroup(group)) {
        const float range = asBarrel(asWpnGrp(group)->barrel())->range();
        const std::int32_t priority =
            static_cast<std::int32_t>(asBarrel(asWpnGrp(group)->barrel())->damage());
        const bool usable = asWpnGrp(group)->updateBayNode() != nullptr &&
                            asBarrel(asWpnGrp(group)->barrel())->canFire(true, false) &&
                            !asBarrel(asWpnGrp(group)->barrel())->chargeable();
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
        if (asWpnGrp(group)->updateBayNode() != nullptr &&
            asBarrel(asWpnGrp(group)->barrel())->canFire(false, false) &&
            !asBarrel(asWpnGrp(group)->barrel())->chargeable() && range > longest) {
            longest = range;
            byRange = group;
        }
    }
    MoeEntity* chosen = byPriority ? byPriority : byRange;
    if (chosen == nullptr)
        return nullptr;
    (void)asWeaponLoadout(loadout)->setCursor(chosen); // MA 0x000c5150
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
    AISteering::Request params;
    params.speedPercent = throttle;
    params.reverse = face;
    m_steering.setGoal(point); // MA 0x0019e3c0
    Vec3 steered;
    steered = m_steering.steer(params);                                                   // MA 0x0019fbf0
    const bool arrived = MAWpnGrp::withinRangeXZ(m_body->state().position, point, 10.0f); // MA 0x00114120
    probeAhead(true);
    return arrived;
}

} // namespace ma::game
