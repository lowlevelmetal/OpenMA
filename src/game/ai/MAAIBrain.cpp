#include "game/ai/MAAIBrain.h"

#include "core/Random.h"
#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/ai/MoePathGraph.h"
#include "engine/ai/MoePathNode.h"
#include "engine/bootstrap/StaticObjects.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeEntitySet.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/VectorOps.h"
#include "engine/scene/SceneNode.h"
#include "engine/spatial/SDS.h"
#include "game/ai/AIClassIds.h"
#include "game/ai/G11Pending.h"
#include "game/ai/MAPathDB.h"
#include "game/entity/MACorporal.h"
#include "game/mech/MAMover.h"
#include "game/mission/triggers/TriggerHelpers.h"
#include "game/player/GameOptions.h"
#include "game/world/MAGameState.h"

#include <bit>
#include <cmath>

namespace ma::game {

using engine::MoeEntity;
using engine::MoePathNode;
namespace pending = g11_pending;
namespace ids = ai_class_ids;

namespace {

// The entity flag (MoeEntity +0x04) whose unit neither thinks (unless it is
// a turret) nor fires (meaning not known; no writer found in this unit).
constexpr std::uint32_t kEntityFlag20000 = 0x20000;

double gameTime() {
    return engine::gameTimer().gameTime(); // 0x00364610
}

// The game state's +0x9f0..+0x9f8 as the floats IsAwake reads: the point of
// the last loud impact (unit G09's projectiles write it, MA 0x0012ab70; the
// constructor leaves (10000, 0, 0)). G02 keeps the last two as raw words.
Vec3 loudImpactPoint(const MAGameState& gs) {
    return {gs.unknown9f0(), std::bit_cast<float>(gs.unknown9f4()), std::bit_cast<float>(gs.unknown9f8())};
}

// (dz*dz + dy*dy) + dx*dx of a - b with the differences unrounded, as the
// brains' inline distance tests compute it.
X87 distanceSquaredX87(const Vec3& a, const Vec3& b) {
    const X87 dx = static_cast<X87>(a.x) - b.x;
    const X87 dy = static_cast<X87>(a.y) - b.y;
    const X87 dz = static_cast<X87>(a.z) - b.z;
    return (dz * dz + dy * dy) + dx * dx;
}

MACorporal* corporalOf(MoeEntity* entity) {
    return asCorporal(entity);
}

const Vec3& bodyPosition(MoeEntity* entity) {
    static const Vec3 zero;
    MACorporal* corporal = corporalOf(entity);
    const engine::MoePhysicsBody* body = corporal ? corporal->physicsBody() : nullptr; // MA 0x000e5e30
    return body ? body->state().position : zero;
}

} // namespace

// MA 0x0018a230 MAAIBrain::MAAIBrain
MAAIBrain::MAAIBrain() {
    m_steering = pending::AISteering_create(); // MA 0x0019e450 at +0x2c
}

// MA 0x0018a400 MAAIBrain::ScalarDeletingDtor, MA 0x00189f30
// MAAIBrain::~MAAIBrain
MAAIBrain::~MAAIBrain() {
    pending::AISteering_destroy(m_steering);
}

// MA 0x00189fa0 MAAIBrain::Attach. The original asks IsKindOf(MAMover) of
// the unit and ignores the answer.
bool MAAIBrain::attach(MoeEntity* owner) {
    if (!MoeAIBrainRoot::attach(owner)) // MA 0x0021b390
        return false;
    m_unit = asMover(owner);
    // OpenMA: a unit that is no corporal has no body.
    MACorporal* corporal = corporalOf(owner);
    m_body = corporal ? corporal->physicsBody() : nullptr; // MA 0x000e5e30
    if (!pending::AISteering_attach(m_steering, this))     // MA 0x0019eb20
        return false;
    m_group = owner->findChildOfClass(ids::MAAIGroup()); // MA 0x0006d6f0
    return true;
}

// MA 0x0018bc90 MAAIBrain::Update. The original leaves the AI stopwatch
// running on its early returns. OpenMA: a brain without a unit or body
// does nothing.
void MAAIBrain::update() {
    Stopwatch& stopwatch = engine::statics::aiUpdateStopwatch(); // 0x003893a0
    stopwatch.start(false);
    MAMover* unit = m_unit;
    if (unit == nullptr || unit->physicsBody() == nullptr)
        return;
    if (!unit->physicsBody()->steerToAngle()) // body +0x25c
        return;
    if ((unit->flags() & kEntityFlag20000) != 0 && !unit->isExactly(ids::MATurret()))
        return;
    if (unit->hitPoints() == 0) // +0x88
        m_enabled = false;
    const std::uint32_t corporalFlags = unit->corporalFlags(); // +0x9c
    if ((corporalFlags & corporal_flag::IgnoreCollision) != 0 &&
        (corporalFlags & corporal_flag::IgnoreUntilApart) != 0) {
        driveClear(); // slot 12
        return;
    }
    if (m_group != nullptr && pending::MAAIGroup_changed(m_group)) // +0xa0
        onGroupChanged();
    MAGameState& state = MAGameState::get();                                                 // MA 0x000cbff0
    if (state.shouldUpdateAI({m_owner, &m_updateInterval, &m_nextUpdate, m_scheduleMode})) { // MA 0x00181d30
        refresh();                                                                           // slot 7
        m_awake = isAwake();
        if (m_awake) {
            MoeAIBrainRoot::update(); // MA 0x0021b3a0
            stopwatch.stop();
            return;
        }
        m_body->setKinematic(true); // +0x261
        m_body->setKinematicRotation(true);
    }
    stopwatch.stop();
}

// MA 0x0018a420 (named maybe_MAAIBrain::Refresh)
void MAAIBrain::refresh() {
    refreshTarget();
}

void MAAIBrain::refreshTarget() {
    MoeAIBrainRoot::refresh();                          // MA 0x000117e0
    m_pathDb = MAPathDB::current();                     // 0x00387ae8
    m_target = chooseTarget();                          // slot 11
    m_refreshTimeMs = engine::gameTimer().gameTimeMs(); // 0x00364608
    if (m_target != nullptr)
        m_targetUid = m_target->uid();
}

// MA 0x0018a000 (unnamed; OpenMA: SelectWeaponGroup)
MoeEntity* MAAIBrain::selectWeaponGroup() {
    MoeEntity* loadout = m_unit ? m_unit->weaponLoadout() : nullptr; // +0xbc
    if (loadout == nullptr)
        return nullptr;
    if (pending::MAWeaponLoadout_groupCount(loadout) != 0)
        pending::MAWeaponLoadout_selectGroup(loadout, pending::MAWeaponLoadout_firstGroup(loadout));
    return pending::MAWeaponLoadout_selectedGroup(loadout); // +0x98
}

// MA 0x0018a040 MAAIBrain::FindWaypoint
bool MAAIBrain::findWaypoint() {
    if (m_owner == nullptr)
        return false;
    MoeEntity* source = m_owner;
    if (m_group != nullptr) {
        if (MoeEntity* event = pending::MAAIGroup_event(m_group)) // +0x98
            source = event;
    }
    MoeEntity* group = source->findChildOfClass(ids::MAWaypointGroup()); // MA 0x0006d6f0
    if (group == nullptr) {
        m_waypointGroup = nullptr;
        m_waypoint = nullptr;
        m_waypointSpeed = 0.0f;
        m_pauseEnd = 0.0f;
        return false;
    }
    if (group != m_waypointGroup) {
        m_waypointGroup = group;
        if (MoeEntity* first = pending::MAWaypointGroup_current(group)) { // +0xa4
            m_waypoint = first;
            m_waypointSpeed = pending::MAWaypoint_speed(first); // +0xdc
        }
    }
    return true;
}

// MA 0x0018a130 (unnamed; OpenMA: IsFastWeapon)
bool MAAIBrain::isFastWeapon(MoeEntity* group) {
    return pending::MABarrel_refireMs(pending::MAWpnGrp_barrel(group)) < 500u; // +0x140, unsigned
}

// MA 0x0018a150 (named maybe_MAAIBrain::GetWeaponChargeState). A barrel with
// +0x9d charges up to the threshold (+0xf0, drawn by MAMechAIBrain's weapon
// choice); one with +0xbe waits until +0xcc reaches 0.8 of +0xc8.
std::int32_t MAAIBrain::chargeState(MoeEntity* group) {
    MoeEntity* barrel = pending::MAWpnGrp_barrel(group);
    if (pending::MABarrel_byte(barrel, 0x9d)) {
        const std::int32_t charge = pending::MABarrel_int(pending::MAWpnGrp_barrel(group), 0xa8);
        if (!m_charging) {
            m_charging = true;
            return 0;
        }
        if (static_cast<X87>(charge) < m_chargeThreshold) {
            m_charging = true;
            return 1;
        }
        m_charging = false;
        return 2;
    }
    if (pending::MABarrel_byte(pending::MAWpnGrp_barrel(group), 0xbe)) {
        const float level = pending::MABarrel_float(pending::MAWpnGrp_barrel(group), 0xcc);
        if (!m_charging) {
            m_charging = true;
            return 0;
        }
        const X87 full = static_cast<X87>(pending::MABarrel_float(pending::MAWpnGrp_barrel(group), 0xc8)) *
                         0.8f; // MA 0x002fcba8
        if (full > level) {
            m_charging = true;
            return 1;
        }
        m_charging = false;
        return 2;
    }
    if (m_charging)
        m_charging = false;
    return 3;
}

namespace {

// MA 0x0018a460 and MA 0x0018a570 share this body but for the radius and
// the helper's mode.
bool startNearestRoadNode(MAAIBrain& brain, float radius, std::int32_t helperMode) {
    if (brain.m_pathDb != nullptr) {
        if (brain.m_pathDb->graph(MAPathDB::kRoadMap) != nullptr) { // MA 0x00132be0
            const Vec3 at = brain.m_body->state().position;
            MoePathNode* node =
                brain.m_pathDb->graph(MAPathDB::kRoadMap)->findNearestNode(at, brain.m_nodeType, radius);
            brain.m_previousNode = node;
            brain.m_pathNode = node;
            if (node != nullptr)
                brain.m_moveTarget = node->m_position;
        }
    }
    if (brain.m_pathNode == nullptr)
        return false;
    pending::AISteering_setMode(brain.m_steering, helperMode); // MA 0x0019e440
    return true;
}

} // namespace

// MA 0x0018a460 (named maybe_MAAIBrain::PathToRoadNode50)
bool MAAIBrain::startRoadPath() {
    return startNearestRoadNode(*this, 50.0f, 2);
}

// MA 0x0018a570 (named maybe_MAAIBrain::PathToRoadNode100)
bool MAAIBrain::startRoadNode() {
    return startNearestRoadNode(*this, 100.0f, 0);
}

// MA 0x0018a500 (named maybe_MAAIBrain::StartWaypointRoute)
bool MAAIBrain::startWaypointRoute() {
    if (!findWaypoint() || m_waypoint == nullptr)
        return false;
    m_moveTarget = pending::MAWaypoint_position(m_waypoint); // +0xb0
    pending::AISteering_setMode(m_steering, 2);
    m_routeStarted = true;
    m_lastWaypoint = m_body->state().position;
    return true;
}

// MA 0x0018a610 (named maybe_MAAIBrain::StopIfFlyer)
bool MAAIBrain::stopIfFlyer() {
    if (!m_owner->isExactly(ids::MAFlyer()))
        return false;
    m_body->setThrottlePercent(0, true); // MA 0x00217690
    pending::AISteering_setMode(m_steering, 0);
    m_moveTarget = m_body->state().position;
    return true;
}

// MA 0x0018a660 (named maybe_MAAIBrain::HaltFlyer)
bool MAAIBrain::halt() {
    m_body->setThrottlePercent(0, true);
    if (m_owner->isExactly(ids::MAFlyer())) {
        if (engine::MoePhysicsBody* body = m_unit->physicsBody()) // MA 0x000e5e30
            body->freeState().velocity = Vec3{0.0f, 0.0f, 0.0f};  // +0x1ac
    }
    return true;
}

// MA 0x0018a6d0 MAAIBrain::AdvancePath
void MAAIBrain::advancePath(bool run, bool face, float speed) {
    if (m_pathNode == nullptr)
        return;
    if (!moveTo(m_moveTarget, run, face, speed, false)) // slot 13
        return;
    MoePathNode* previous = m_previousNode;
    m_previousNode = m_pathNode;
    float dot = 0.0f;
    m_pathNode =
        pending::nextNodeAlong(m_pathNode, m_body->state().velocity, &dot, previous); // MA 0x00114160
    if (m_pathNode != nullptr) {
        m_moveTarget = m_pathNode->m_position;
        return;
    }
    m_body->setThrottlePercent(0, true);
}

// MA 0x0018a8f0 (named maybe_MAAIBrain::ClearMoveRequest; OpenMA: MoveTo)
bool MAAIBrain::moveTo(const Vec3& /*point*/, bool /*run*/, bool /*face*/, float /*speed*/, bool /*jump*/) {
    m_body->setTurnRadius(0.0f); // +0x12c
    return true;
}

// MA 0x0018a910 (unnamed; OpenMA: DriveClear)
void MAAIBrain::driveClear() {
    if (!m_owner->isExactly(ids::MAFlyer())) {
        m_body->setThrottlePercent(100, true);
        probeAhead(false); // slot 9
        return;
    }
    if (m_body->speedCap() != 0.0f) { // +0x118
        if (engine::MoePhysicsBody* body = m_unit->physicsBody())
            body->freeState().velocity = Vec3{0.0f, 10.0f, 0.0f};
    }
    probeAhead(false);
}

// MA 0x0018a9a0 MAAIBrain::ComputeAimPoint (x87 reviewed): the squared
// distance from the unrounded z difference times the stored one, plus the
// stored y and x squares; the override test, the shot counter's timeout
// and the accuracy (clamped to 100) at 53 bits; the y offset RandFloatRange
// (-4, 0) and the roll RandRange(0, 100) drawn from the AI stream
// (0x005254c8) before the hit test; a miss turns the offset by an angle
// between atan2(7, d) and max(that, atan2(Max Miss Radius, d)) (each
// rounded), negated for an odd roll, or for an air miss lays a point 7 to
// Max Miss Radius away around the target's heading +-20 degrees.
Vec3 MAAIBrain::computeAimPoint(MoeEntity* target, const Vec3& from, const Vec3& at, bool airMiss) {
    MAMover* unit = m_unit;
    Vec3 d{static_cast<float>(static_cast<X87>(at.x) - from.x),
           static_cast<float>(static_cast<X87>(at.y) - from.y), 0.0f};
    const X87 dzUnrounded = static_cast<X87>(at.z) - from.z;
    d.z = static_cast<float>(dzUnrounded);
    const X87 lengthSquared = (dzUnrounded * d.z + static_cast<X87>(d.y) * d.y) + static_cast<X87>(d.x) * d.x;
    const float storedLengthSquared = static_cast<float>(lengthSquared);
    const X87 overrideRadius = unit->accuracyOverrideRadius(); // +0x19c
    if (lengthSquared < overrideRadius * overrideRadius)
        return at;

    if (static_cast<X87>(unit->accuracyTimeout()) + m_lastShotTime < gameTime()) // +0x194
        m_shotCount = 0.0f;
    float accuracy = static_cast<float>(static_cast<X87>(unit->accuracyBonus()) * m_shotCount +
                                        unit->baseAccuracy()); // +0x190, +0x18c
    if (accuracy > 100.0f)                                     // MA 0x002e95d0
        accuracy = 100.0f;

    MTRandom& random = engine::statics::randomB(); // 0x005254c8
    Vec3 aim = at;
    aim.y = static_cast<float>(random.randFloatRange(-4.0f, 0.0f) + aim.y); // MA 0x001f7110
    const std::int32_t roll = random.randRange(0, 100);                     // MA 0x001f70b0
    if (roll <= ftol32(accuracy))                                           // MA 0x001d0a50
        return aim;

    if (!airMiss) {
        const float distance = static_cast<float>(math::sqrtClamped(storedLengthSquared)); // MA 0x001f5c80
        const float nearAngle = static_cast<float>(math::atan2(7.0f, distance));           // MA 0x001f5ab0
        const X87 farUnrounded = math::atan2(unit->accuracyRadius(), distance);            // +0x198
        float farAngle = static_cast<float>(farUnrounded);
        if (farUnrounded < nearAngle)
            farAngle = nearAngle;
        float yaw = static_cast<float>(random.randFloatRange(nearAngle, farAngle));
        if ((roll & 1) != 0)
            yaw = static_cast<float>(static_cast<X87>(yaw) * -1.0f); // MA 0x002e8dc4
        engine::vec3RotateY(d, yaw, d);                              // MA 0x00037d00
        return {static_cast<float>(static_cast<X87>(d.x) + from.x),
                static_cast<float>(static_cast<X87>(d.y) + from.y),
                static_cast<float>(static_cast<X87>(d.z) + from.z)};
    }

    Vec3 offset{0.0f, 0.0f, static_cast<float>(random.randFloatRange(7.0f, unit->accuracyRadius()))};
    // OpenMA: a target without a body has heading 0.
    MACorporal* corporal = corporalOf(target);
    const float heading =
        corporal && corporal->physicsBody() ? corporal->physicsBody()->state().heading : 0.0f; // body +0x74
    const float angle =
        static_cast<float>((random.randFloatRange(-20.0f, 20.0f) + heading) * 0.017453292f); // MA 0x002ea128
    engine::vec3RotateY(offset, angle, offset);
    return {static_cast<float>(static_cast<X87>(aim.x) + offset.x),
            static_cast<float>(static_cast<X87>(offset.y) + aim.y),
            static_cast<float>(static_cast<X87>(aim.z) + offset.z)};
}

namespace {

// The multiplayer rule NotifyAttacker and OnProjectileHit share: on a map
// from \Multiplay\ (GameOptions +0x84) each hit doubles the unit's
// engagement and disengage radii while the first is below 1000.
void widenRadii(MAMover* unit) {
    if (GameOptions::get().isMultiplayer() && unit != nullptr &&
        unit->engageRadius() < 1000.0f) { // MA 0x002ecebc
        unit->setEngageRadius(
            static_cast<float>(static_cast<X87>(unit->engageRadius()) + unit->engageRadius()));
        unit->setDisengageRadius(
            static_cast<float>(static_cast<X87>(unit->disengageRadius()) + unit->disengageRadius()));
    }
}

} // namespace

// MA 0x0018ac50 MAAIBrain::NotifyAttacker
void MAAIBrain::notifyAttacker(std::uint32_t attackerUid) {
    m_attacked = true;
    const double now = gameTime();
    if (now != static_cast<double>(m_lastAttackTime)) {
        m_prevAttackTime = m_lastAttackTime;
        m_prevAttackerUid = m_lastAttackerUid;
        m_lastAttackerUid = attackerUid;
        m_lastAttackTime = static_cast<float>(now);
        widenRadii(m_unit);
    }
}

// MA 0x0018acf0 MAAIBrain::OnProjectileHit: within one game time only the
// strongest hit counts; a shot that is not guided counts only when it flew
// toward the unit (its velocity against the offset to the unit is positive).
void MAAIBrain::onProjectileHit(MoeEntity* projectile) {
    const double now = gameTime();
    if (now == static_cast<double>(m_hitTime)) {
        const X87 damage = static_cast<X87>(pending::MAProjectile_damage(projectile)); // +0x218, unsigned
        if (damage < m_hitDamage)
            return;
    }
    bool record = true;
    if (!pending::MAProjectile_guided(projectile)) { // +0x1e4
        const Vec3& shot = bodyPosition(projectile);
        const Vec3& self = m_body->state().position;
        const Vec3 offset{static_cast<float>(static_cast<X87>(self.x) - shot.x),
                          static_cast<float>(static_cast<X87>(self.y) - shot.y),
                          static_cast<float>(static_cast<X87>(self.z) - shot.z)};
        MACorporal* corporal = corporalOf(projectile);
        const Vec3 velocity =
            corporal && corporal->physicsBody() ? corporal->physicsBody()->state().velocity : Vec3{};
        const X87 along =
            (static_cast<X87>(offset.z) * velocity.z + static_cast<X87>(offset.y) * velocity.y) +
            static_cast<X87>(offset.x) * velocity.x;
        record = along > 0.0;
    }
    if (record) {
        m_hitAttackerUid = pending::MAProjectile_attackerUid(projectile); // +0x228
        m_hitTime = static_cast<float>(gameTime());
        m_hitDamage = static_cast<float>(static_cast<X87>(pending::MAProjectile_damage(projectile)));
    }
    widenRadii(m_unit);
}

// MA 0x0018ae20 MAAIBrain::IsAwake (ai.md 2.3): forced awake; or, for a unit
// that may wake itself ("Can Activate Self", mover flag 0x2), damage since
// the last call (consumed), a projectile hit less than 1 s ago, a loud
// impact within 60 (the squares at 53 bits against 3600) or a target
// within 60.
bool MAAIBrain::isAwake() {
    if (m_awake)
        return true;
    if (m_owner != nullptr && (m_unit == nullptr || (m_unit->moverFlags() & mover_flag::OverrideEnable) == 0))
        return false;
    if (m_attacked) {
        m_attacked = false;
        return true;
    }
    if (m_hitAttackerUid != 0 && gameTime() - m_hitTime < 1.0) // MA 0x002e8dc0
        return true;
    const MAGameState& state = MAGameState::get();                                      // MA 0x000cbff0
    if (distanceSquaredX87(loudImpactPoint(state), m_body->state().position) < 3600.0f) // MA 0x003117d8
        return true;
    if (m_target != nullptr && distanceSquaredX87(bodyPosition(m_target), m_body->state().position) < 3600.0f)
        return true;
    return false;
}

// MA 0x0018af20 (named maybe_MAAIBrain::ResolveAttackEntity). The lookups go
// through the unit's library (+0x68) by the UID map. The random +-150 is
// drawn from the AI stream for every corporal member of the set.
MoeEntity* MAAIBrain::resolveAttackEntity(MoeEntity* attack) {
    if (pending::MAAttack_setUid(attack) == 0 && pending::MAAttack_entityUid(attack) == 0) // +0x9c, +0x98
        return nullptr;
    engine::MoeEntityLibrary* library = m_owner->library();
    if (library == nullptr) // OpenMA: a unit outside a library resolves nothing.
        return nullptr;
    if (m_attackBehaviourUid == attack->uid()) {
        MoeEntity* kept = library->findByUid(m_attackTargetUid, true); // MA 0x0006bf50
        if (kept != nullptr && kept->isKindOf(ids::MACorporal()))
            return kept;
    } else {
        m_attackTargetUid = 0;
    }
    MoeEntity* result = library->findByUid(pending::MAAttack_entityUid(attack), true);
    if (result != nullptr && result->isKindOf(ids::MACorporal()))
        return result;
    if (pending::MAAttack_setUid(attack) != 0) {
        MoeEntity* set = library->findByUid(pending::MAAttack_setUid(attack), true);
        if (set != nullptr) {
            // The original asks IsKindOf(MoeEntitySet) and ignores the answer.
            float best = 1000000.0f; // 0x49742400
            const Vec3 self = m_body->state().position;
            const auto* members = set->isKindOf(ids::MoeEntitySet())
                                      ? &static_cast<engine::MoeEntitySet*>(set)->members()
                                      : nullptr; // OpenMA: no members for anything else
            if (members != nullptr) {
                for (std::uint32_t uid : *members) {
                    MoeEntity* member = library->findByUid(uid, true);
                    if (member == nullptr || !member->isKindOf(ids::MACorporal()))
                        continue;
                    const float distance = static_cast<float>(math::sqrtClamped(
                        static_cast<float>(distanceSquaredX87(bodyPosition(member), self))));
                    if (engine::statics::randomB().randFloatRange(-150.0f, 150.0f) + distance < best) {
                        best = distance;
                        result = member;
                    }
                }
            }
        }
    }
    if (result == nullptr)
        pending::MAAttack_setSetUid(attack, 0);
    return result;
}

// MA 0x0018b100 MAAIBrain::AllowFire (ai.md 2.3; x87 reviewed): without a
// Fire Delay or while charging, always. When the window (+0xe8) has passed
// a new one starts: now + refire * 0.001 + RandFloatRange(0.5 delay,
// delay), and a fast weapon (refire < 500 ms) adds a burst RandFloatRange
// (0.5 time, time) it may fire in. Inside the window only a fast weapon
// fires, until the burst ends.
bool MAAIBrain::allowFire(MoeEntity* group) {
    const float now = static_cast<float>(gameTime());
    MAMover* unit = m_unit;
    if (unit->fireDelay() == 0.0f || m_charging) // +0x1b0
        return true;
    if (!(now > m_fireWindowEnd)) { // inside the window (or unordered)
        if (pending::MABarrel_refireMs(pending::MAWpnGrp_barrel(group)) >= 500u)
            return false;
        return static_cast<X87>(m_burstLength) + m_burstStart > now;
    }
    const std::uint32_t refireMs = pending::MABarrel_refireMs(pending::MAWpnGrp_barrel(group));
    const float refire = static_cast<float>(static_cast<X87>(refireMs) * 0.001f); // MA 0x002e9b94
    X87 delay = 0.0f;
    if (unit->fireDelay() != 0.0f)
        delay = engine::statics::randomB().randFloatRange(
            static_cast<float>(static_cast<X87>(unit->fireDelay()) * 0.5f),
            unit->fireDelay()); // MA 0x002e9e64
    m_burstStart = now;
    m_fireWindowEnd = static_cast<float>((delay + refire) + now);
    if (pending::MABarrel_refireMs(pending::MAWpnGrp_barrel(group)) < 500u) {
        X87 burst = 0.0f;
        if (unit->fireTime() != 0.0f) // +0x1ac
            burst = engine::statics::randomB().randFloatRange(
                static_cast<float>(static_cast<X87>(unit->fireTime()) * 0.5f), unit->fireTime());
        m_fireWindowEnd = static_cast<float>(burst + m_fireWindowEnd);
        m_burstLength = static_cast<float>(burst);
    }
    return true;
}

// MA 0x0018b280 (named maybe_MAAIBrain::ProbeAhead; x87 reviewed): the time
// to the next update plus the frame (the frame alone when negative) times
// the speed chosen below, stored; nothing at or under 0.005. The probe's
// length is that plus the unit's half length and 5, signed. A moving unit
// (the argument) that is turned to within 1 degree of its target heading
// and whose target speed is above 0.0002 does not probe.
void MAAIBrain::probeAhead(bool moving) {
    m_blocker = nullptr;
    const Timer& timer = engine::gameTimer();
    const X87 untilUpdate = (static_cast<X87>(m_nextUpdate) - timer.gameTime()) + timer.frameDt();
    float span = static_cast<float>(untilUpdate);
    if (untilUpdate < 0.0)
        span = static_cast<float>(timer.frameDt());
    const float current = static_cast<float>(m_body->state().getSpeed()); // MA 0x0021b0b0
    const float target = static_cast<float>(m_body->targetState().getSpeed());
    // The speed the probe covers: when neither is negative the larger
    // (strictly larger current, else the target); otherwise the current one
    // unless both are at most 0 and the target is the smaller or equal.
    float speed;
    if (current >= 0.0f && target >= 0.0f)
        speed = current > target ? current : target;
    else if (current > 0.0f || std::isnan(current))
        speed = current;
    else if (target > 0.0f || std::isnan(target))
        speed = current;
    else
        speed = current < target ? current : target;
    float length = static_cast<float>(static_cast<X87>(speed) * span);
    const X87 magnitude = math::abs(length);       // MA 0x001f5870
    if (magnitude < 0.005f || magnitude == 0.005f) // MA 0x003117dc
        return;
    const float halfLength = pending::AISteering_halfLength(m_steering); // +0x64
    if (length < 0.0f || std::isnan(length))
        length = static_cast<float>(length - (static_cast<X87>(halfLength) + 5.0f)); // MA 0x002e9de8
    else
        length = static_cast<float>((static_cast<X87>(halfLength) + length) + 5.0f);
    if (moving) {
        const float turn =
            static_cast<float>(pending::angleDifference(m_body->state().heading,
                                                        m_body->targetState().heading)); // MA 0x00114070
        if (math::abs(turn) < 1.0f) {                                                    // MA 0x002e8dc0
            const float targetSpeed = static_cast<float>(m_body->targetState().getSpeed());
            if (math::abs(targetSpeed) > 0.0002f) // MA 0x002eba28
                return;
        }
    }
    Vec3 forward;
    m_body->getForward(forward); // MA 0x002191e0
    Vec3 direction = forward;
    direction.normalize(); // MA 0x00037c50
    const Vec3 probe{static_cast<float>(static_cast<X87>(direction.x) * length),
                     static_cast<float>(static_cast<X87>(direction.y) * length),
                     static_cast<float>(static_cast<X87>(direction.z) * length)};
    AIProbeHit hit;
    if (!pending::MAWpnGrp_selectTarget(m_owner, probe, hit, pending::AISteering_halfWidth(m_steering), 1))
        return;
    if (hit.entity == nullptr && (hit.flags & 0x8) == 0)
        return;
    m_body->setKinematic(true);
    m_body->setKinematicRotation(false);
    m_body->setTurnRadius(0.0f);
    m_blocker = hit.entity;
}

// MA 0x0018b4e0 (unnamed; OpenMA: StartPathNodes)
bool MAAIBrain::startPathNodes() {
    m_pathNode = m_path.current();
    if (m_pathNode == nullptr) {
        m_pathDone = true;
        return false;
    }
    m_moveTarget = m_pathNode->m_position;
    pending::AISteering_setMode(m_steering, 2);
    m_pathDone = false;
    return true;
}

namespace {

// The Target Jammer test FireAtTarget and FireDirect share: a target mover
// with its defense on (mover flag 0x8) of type 4 is aimed at by its point.
bool jams(MoeEntity* target) {
    if (target == nullptr || !target->isKindOf(ids::MAMover()))
        return false;
    const auto* mover = static_cast<const MAMover*>(target);
    return (mover->moverFlags() & mover_flag::DefenseOn) != 0 &&
           mover->defenseType() == defense_type::TargetJammer;
}

} // namespace

// MA 0x0018b610 MAAIBrain::FireAtTarget (ai.md 2.3): the lead factor 1, or
// in a quarter of the shots RandFloatRange(0, 100) * 0.01; the aim
// direction from the group (at a jamming target's point); the accuracy's
// aim point; the loadout fires its class. The AI stopwatch is stopped while
// the weapon fires. A shot counts (+0x18c) and is timed (+0x190).
bool MAAIBrain::fireAtTarget(const Vec3& from, const Vec3& at, MoeEntity* group, MoeEntity* target) {
    MAMover* unit = m_unit;
    if ((unit->flags() & kEntityFlag20000) != 0 || !allowFire(group))
        return false;
    float lead = 1.0f;
    const X87 roll = engine::statics::randomB().randFloatRange(0.0f, 100.0f);
    if (roll < 25.0f)                            // MA 0x002fd4d8
        lead = static_cast<float>(roll * 0.01f); // MA 0x002f5c84
    const bool jammed = jams(target);
    const Vec3& own = unit->physicsBody()->state().position;
    const Vec3 direction =
        jammed ? pending::MAWpnGrp_aimAtPoint(unit, own, at, group, lead, 1)       // MA 0x00114f90
               : pending::MAWpnGrp_aimAtEntity(unit, own, target, group, lead, 1); // MA 0x00114c40
    const std::int32_t charge = chargeState(group);
    Stopwatch& stopwatch = engine::statics::aiUpdateStopwatch();
    stopwatch.stop();
    const Vec3 aim = computeAimPoint(target, from, at, pending::MAWpnGrp_byte(group, 0xb9));
    const bool fired =
        pending::MAWeaponLoadout_fireClass(unit->weaponLoadout(), aim, pending::MAWpnGrp_weaponClass(group),
                                           charge, jammed ? nullptr : target, direction, 1.0f, 1);
    stopwatch.start(false);
    if (!fired)
        return false;
    m_shotCount = static_cast<float>(static_cast<X87>(m_shotCount) + 1.0f);
    m_lastShotTime = static_cast<float>(gameTime());
    return true;
}

// MA 0x0018b7f0 (unnamed; OpenMA: FireDirect)
bool MAAIBrain::fireDirect(const Vec3& from, const Vec3& at, MoeEntity* group, MoeEntity* target) {
    MAMover* unit = m_unit;
    if ((unit->flags() & kEntityFlag20000) != 0)
        return false;
    if (pending::MAWpnGrp_byte(group, 0xb8))
        return fireAtTarget(from, at, group, target);
    if (!allowFire(group))
        return false;
    const bool jammed = jams(target);
    const Vec3& own = unit->physicsBody()->state().position;
    const Vec3 direction = jammed ? pending::MAWpnGrp_aimAtPoint(unit, own, at, group, 1.0f, 1)
                                  : pending::MAWpnGrp_aimAtEntity(unit, own, target, group, 1.0f, 1);
    Stopwatch& stopwatch = engine::statics::aiUpdateStopwatch();
    stopwatch.stop();
    const std::int32_t charge = chargeState(group);
    const bool fired =
        pending::MAWeaponLoadout_fireClass(unit->weaponLoadout(), at, pending::MAWpnGrp_weaponClass(group),
                                           charge, jammed ? nullptr : target, direction, 1.0f, 1);
    stopwatch.start(false);
    return fired;
}

// MA 0x0018b990 MAAIBrain::GetScriptedAttackTarget (ai.md 2.3)
MoeEntity* MAAIBrain::scriptedAttackTarget() {
    MoeEntity* attack = m_group ? pending::MAAIGroup_behaviour(m_group) : nullptr; // +0x9c
    if (attack == nullptr || !attack->isExactly(ids::MAAttack()))
        return m_target;
    m_attackBehaviourUid = attack->uid();
    MoeEntity* scripted = resolveAttackEntity(attack);
    if (scripted == nullptr || !scripted->isKindOf(ids::MACorporal()))
        return m_target;
    m_attackTargetUid = scripted->uid();
    const std::int32_t priority = pending::MAAttack_playerPriority(attack); // +0xa4
    if (m_target == nullptr || priority == player_priority::None)
        return scripted;
    if (priority == player_priority::Timeout &&
        pending::MAAttack_playerTimeout(attack) < gameTime() - m_lastAttackTime) // +0xa0
        return scripted;
    const Vec3 offset = bodyPosition(m_target) - m_body->state().position; // MA 0x000300e0
    if (priority != player_priority::Engagement)
        return m_target;
    const X87 radius = m_unit->engageRadius();     // +0x1a0
    if (radius * radius <= offset.lengthSquared()) // MA 0x00053e50
        return scripted;
    return m_target;
}

// MA 0x0018bab0 (named maybe_MAAIBrain::SetMoveMode)
bool MAAIBrain::setMoveMode(std::int32_t mode, std::int32_t nodeType) {
    if (mode == m_moveMode)
        return true;
    if (m_moveMode == move_mode::Waypoints && (mode == move_mode::Point || mode == move_mode::PathNodes) &&
        m_waypointGroup != nullptr && pending::MAWaypointGroup_running(m_waypointGroup)) // +0xa0
        return true;
    m_moveMode = mode;
    m_nodeType = nodeType;
    m_pathNode = nullptr;
    bool started = false;
    switch (mode) {
    case move_mode::RoadPath:
        started = startRoadPath();
        break;
    case move_mode::PathNodes:
        started = startPathNodes();
        break;
    case move_mode::Waypoints:
        started = startWaypointRoute();
        break;
    case move_mode::RoadNode:
        started = startRoadNode();
        break;
    case move_mode::Point:
    case move_mode::Point6:
        pending::AISteering_setMode(m_steering, 0);
        started = true;
        break;
    case move_mode::FlyerPoint:
        started = stopIfFlyer();
        break;
    default:
        break;
    }
    if (!started)
        m_moveMode = move_mode::Halted;
    if (m_moveMode == move_mode::Halted) {
        halt();
        return false;
    }
    return true;
}

// MA 0x0018bba0 (named maybe_MAAIBrain::ApplyLocomotion; its cases lie in
// the chunks MA 0x0018a0d0, 0x0018a100, 0x0018a770 and 0x0018b550)
void MAAIBrain::applyLocomotion(bool run, bool face, float speed) {
    switch (m_moveMode) {
    case move_mode::RoadPath:
        advancePath(run, face, speed);
        return;
    case move_mode::PathNodes:
        if (m_pathNode == nullptr)
            return;
        if (m_pathNode->m_type == 0) {
            m_body->setThrottlePercent(0, true);
            m_pathDone = true;
        }
        if (!moveTo(m_moveTarget, run, face, speed, false))
            return;
        if (m_path.advance()) { // MA 0x0021b2a0
            m_pathNode = m_path.current();
            if (m_pathNode != nullptr && m_pathNode->m_type != 0) {
                m_moveTarget = m_pathNode->m_position;
                return;
            }
        }
        m_body->setThrottlePercent(0, true);
        m_pathDone = true;
        return;
    case move_mode::Waypoints: {
        if (m_waypoint == nullptr)
            return;
        if (gameTime() < m_pauseEnd) {
            m_moveTarget = m_body->state().position;
            m_body->setThrottlePercent(0, true);
            return;
        }
        m_moveTarget = pending::MAWaypoint_steerPoint(m_waypoint); // slot 24 (+0x60)
        if (!moveTo(m_moveTarget, run, face, m_waypointSpeed, pending::MAWaypoint_jump(m_waypoint))) // +0xe0
            return;
        m_pauseEnd =
            static_cast<float>(static_cast<X87>(pending::MAWaypoint_pauseTime(m_waypoint)) + gameTime());
        if (pending::MAWaypoint_speed(m_waypoint) != 0.0f)
            m_waypointSpeed = pending::MAWaypoint_speed(m_waypoint);
        if (!pending::MAWaypointGroup_advance(m_waypointGroup)) { // MA 0x00177110
            m_body->setThrottlePercent(0, true);
            pending::MAWaypointGroup_setRunning(m_waypointGroup, false);
            return;
        }
        MoeEntity* next = pending::MAWaypointGroup_current(m_waypointGroup);
        if (m_waypoint == next) {
            m_body->setThrottlePercent(0, true);
            return;
        }
        m_lastWaypoint = pending::MAWaypoint_position(m_waypoint);
        m_waypoint = next;
        m_moveTarget = pending::MAWaypoint_position(next);
        return;
    }
    case move_mode::RoadNode:
        if (m_pathNode != nullptr)
            moveTo(m_moveTarget, run, face, speed, false);
        return;
    case move_mode::Point:
    case move_mode::FlyerPoint:
        moveTo(m_moveTarget, run, face, speed, false);
        return;
    case move_mode::Point6:
        if (moveTo(m_moveTarget, true, false, 0.0f, false))
            m_body->setThrottlePercent(0, true);
        return;
    default:
        m_moveMode = move_mode::Halted;
        m_body->setThrottlePercent(0, true);
        return;
    }
}

// MA 0x0018bc20 (named maybe_MAAIBrain::OnGroupChanged). The original
// clears the group's flag before it tests the group.
void MAAIBrain::onGroupChanged() {
    if (m_group == nullptr)
        return;
    pending::MAAIGroup_setChanged(m_group, false);
    MoeEntity* behaviour = pending::MAAIGroup_behaviour(m_group);
    if (behaviour == nullptr)
        return;
    if (m_moveMode != move_mode::Halted) {
        m_pathNode = nullptr;
        m_nodeType = 3;
        m_moveMode = move_mode::Halted;
        halt();
    }
    forceSubStateByKey(behaviour->classInfo()->id, this); // slot 20, MA 0x0021b970
}

// MA 0x0018c0d0 MAAIBrain::GatherTargets. A unit of nation 5 (the NPCs)
// takes every tracked mover (the game state's +0x9e4) that is not itself,
// has a scene node and is not a destroyed mech (state 0x16); the others ask
// the world.
void MAAIBrain::gatherTargets(std::vector<MoeEntity*>& out) {
    engine::MoeEntityLibrary* library = m_owner->library(); // +0x68
    if (library == nullptr)
        return;
    MAGameState& state = MAGameState::get();
    if (m_unit->nation() != 5) {
        gatherTargetsWorld(out);
        return;
    }
    const std::vector<std::uint32_t>& tracked = state.tracked();
    const std::size_t count = tracked.size();
    for (std::size_t i = 0; i < count; ++i) {
        MoeEntity* entity = library->findByUid(tracked[i], true);
        if (entity == nullptr || entity == m_owner)
            continue;
        MACorporal* corporal = corporalOf(entity);
        if (corporal == nullptr || corporal->sceneNode() == nullptr) // +0xa8
            continue;
        if (entity->isExactly(ids::MAMech()) && pending::MAMech_state(entity) == 0x16) // +0x4bc
            continue;
        out.push_back(entity); // MA 0x0018bf20
    }
}

// MA 0x0018bf60 (named maybe_MAAIBrain::GatherTargetsWorld): the movers of
// another nation (not 0) whose scene nodes the world's spatial database
// finds within the larger of the engagement and disengage radii.
void MAAIBrain::gatherTargetsWorld(std::vector<MoeEntity*>& out) {
    engine::SDS* sds = triggerSpatialDatabase(); // MA 0x000cb000, 0x00070b30
    if (sds == nullptr)
        return;
    MAMover* unit = m_unit;
    const float radius =
        unit->disengageRadius() < unit->engageRadius() ? unit->engageRadius() : unit->disengageRadius();
    std::vector<void*> nodes;
    if (sds->querySphere(unit->physicsBody()->state().position, radius, nodes) == 0) // slot 5
        return;
    for (void* node : nodes) {
        auto* entity = static_cast<MoeEntity*>(static_cast<engine::SceneNode*>(node)->owner()); // +0x150
        if (entity == nullptr || !entity->isKindOf(ids::MAMover()))
            continue;
        const std::int32_t nation = static_cast<MAMover*>(entity)->nation(); // +0x90
        if (nation != 0 && nation != unit->nation())
            out.push_back(entity);
    }
}

// MA 0x0018c1b0 MAAIBrain::ChooseTarget (ai.md 2.3): a score per candidate
// that executes (flag 0x800) and has hit points: 6 for a mech, 4 for a tank
// or a flyer, 2 for any other corporal; +6 for the attacker of the last hit
// (under the rules on the previous attacker below), else +3 for the current
// target; +6 inside the Engagement Radius; +4 within the selected weapon's
// range, +2 more under 30 and +1 more under 20. The highest wins; a tie
// takes the new one when the AI stream's next number is odd. Nothing while
// the flag 0x00389398 is clear (MAGameState's constructor sets it and no
// code clears it, so the test never fails in the retail game), without a
// state or without a nation.
MoeEntity* MAAIBrain::chooseTarget() {
    if (m_owner == nullptr || m_unit == nullptr)
        return nullptr;
    MAGameState::get(); // MA 0x000cbff0 (never null)
    if (!MAGameState::flag389398() || m_owner->library() == nullptr || currentSubState() == nullptr ||
        m_unit->nation() == 0)
        return nullptr;
    std::vector<MoeEntity*> candidates;
    gatherTargets(candidates);
    if (candidates.size() == 1)
        return candidates.front();
    MAMover* unit = m_unit;
    MoeEntity* best = nullptr;
    std::uint32_t bestScore = 0;
    for (MoeEntity* candidate : candidates) {
        if (!candidate->hasFlag(engine::moe_flag::ExecuteEnabled))
            continue;
        MAEntity* entity = asMAEntity(candidate);
        if (entity == nullptr || entity->hitPoints() == 0) // +0x88
            continue;
        std::uint32_t score;
        if (candidate->isExactly(ids::MAMech()))
            score = 6;
        else if (candidate->isExactly(ids::MATank()))
            score = 4;
        else if (candidate->isExactly(ids::MAFlyer()))
            score = 4;
        else if (candidate->isKindOf(ids::MACorporal()))
            score = 2;
        else
            continue;

        const std::uint32_t uid = candidate->uid();
        std::uint32_t targetUid = 0;
        if (m_targetUid != 0) {
            m_target = m_owner->library()->findByUid(m_targetUid, true); // MA 0x0006bf50
            targetUid = m_target ? m_target->uid() : 0;
        }
        bool attacker = false;
        if (uid == m_lastAttackerUid) {
            if (uid == m_prevAttackerUid)
                attacker = true;
            else if (targetUid != m_lastAttackerUid && targetUid != m_prevAttackerUid)
                attacker = true;
            else if (targetUid != m_lastAttackerUid && targetUid == m_prevAttackerUid &&
                     gameTime() - m_prevAttackTime > 3.0f) // MA 0x002ecd40
                attacker = true;
        }
        if (attacker)
            score += 6;
        else if (candidate == m_target)
            score += 3;

        if (pending::isInsideRadius(candidate, unit, unit->engageRadius(), 0)) // MA 0x00114310
            score += 6;

        MoeEntity* loadout = unit->weaponLoadout(); // +0xbc
        if (loadout != nullptr) {
            if (MoeEntity* group = pending::MAWeaponLoadout_selectedGroup(loadout)) { // +0x98
                const float range = pending::MABarrel_float(pending::MAWpnGrp_barrel(group), 0xf8);
                const Vec3 offset = bodyPosition(candidate) - unit->physicsBody()->state().position;
                const X87 distance = engine::vec3Length(offset); // MA 0x00037c20
                if (range >= distance) {
                    score += 4;
                    if (distance < 30.0f) // MA 0x002e9550
                        score += 2;
                    if (distance < 20.0f) // MA 0x002e9aa8
                        score += 1;
                }
            }
        }

        const bool higher = static_cast<std::int32_t>(score) > static_cast<std::int32_t>(bestScore);
        bool take = higher;
        if (score == bestScore)
            take = (engine::statics::randomB().next() & 1u) != 0; // MA 0x001f6fa0
        if (take) {
            bestScore = score;
            best = candidate;
        }
    }
    return best;
}

} // namespace ma::game
