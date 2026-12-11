#include "game/ai/MAMechAIBrain.h"

#include "core/Random.h"
#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/bootstrap/StaticObjects.h"
#include "engine/core/GameTimer.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/VectorOps.h"
#include "game/ai/AIClassIds.h"
#include "game/ai/AIStates.h"
#include "game/ai/G11Pending.h"
#include "game/entity/MACorporal.h"
#include "game/mech/MAMover.h"

#include <bit>

namespace ma::game {

using engine::MoeEntity;
namespace pending = g11_pending;
namespace ids = ai_class_ids;

namespace {

double gameTime() {
    return engine::gameTimer().gameTime(); // 0x00364610
}

// The mech state's evasive values (MAMech +0x4bc; ai.md 2.5).
constexpr std::int32_t kMechStateEvade1 = 0x13;
constexpr std::int32_t kMechStateEvade2 = 0x14;

// The mech's jump animations (MA 0x000eeef0's answers) during which no new
// jump starts.
constexpr std::int32_t kJumpAnimation1 = 0x16;
constexpr std::int32_t kJumpAnimation2 = 0x17;

} // namespace

// MA 0x00189220 MAMechAIBrain::MAMechAIBrain
MAMechAIBrain::MAMechAIBrain() {
    addState(*this, pending::MAMechPatrolState_create(), ids::MAPatrol()); // MA 0x0021c140
    addState(*this, pending::MAMechDefendState_create(), ids::MADefend());
    addState(*this, pending::MAMechFollowState_create(), ids::MAFollow());
    addState(*this, pending::MAMechAttackState_create(), 0);
}

// MA 0x001894c0 (scalar deleting), MA 0x001891b0
MAMechAIBrain::~MAMechAIBrain() = default;

// MA 0x001894e0 (named maybe_MAMechAIBrain::Attach)
bool MAMechAIBrain::attach(MoeEntity* owner) {
    if (!MAAIBrain::attach(owner)) // MA 0x00189fa0
        return false;
    if (owner->isKindOf(ids::MAMech()) && m_unit != nullptr) {
        m_radius = m_unit->engageRadius(); // +0x1a0
        m_lastWaypoint = m_unit->physicsBody()->state().position;
        m_jumpReference =
            static_cast<float>(pending::MAMech_computeJumpReference(owner, 10.0f, 0)); // MA 0x000f1110
        m_jumpClimb = pending::MAMech_jumpClimb(owner);                                // +0x524
    }
    return true;
}

// MA 0x00190e80
void MAMechAIBrain::refresh() {
    refreshTarget();
}

// MA 0x00189560 (named maybe_MAMechAIBrain::VSlot8; OpenMA:
// SelectWeaponGroup): the mech keeps its group until Min Weapon Change Time
// has passed since the last change, a charge weapon (+0x9d) for 100 / its
// +0xa0 seconds more, a heat weapon (+0xbe) for its +0xc8 seconds more and a
// fast weapon until its burst ends. Then each group whose range reaches the
// target is a candidate by its class (+0xa8): the selected one always, the
// others when usable (MA 0x00113770 and the barrel's MA 0x0010a330) and of
// class 0-2, or of class 5 while the mech evades (it takes the fourth
// place). One is drawn: from RandRange(0, places) (only for two or more),
// the first filled place onwards. A charge weapon draws its charge
// threshold RandRange(70, 100); a change of class is timed and reported
// (MA 0x000c5f40) and ends the charge.
MoeEntity* MAMechAIBrain::selectWeaponGroup() {
    MoeEntity* mech = m_owner;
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
    const std::int32_t state = pending::MAMech_state(mech); // +0x4bc
    const bool evading = state == kMechStateEvade1 || state == kMechStateEvade2;
    MoeEntity* loadout = m_unit->weaponLoadout(); // +0xbc
    if (loadout == nullptr || pending::MAWeaponLoadout_groupCount(loadout) == 0)
        return nullptr;
    MoeEntity* current = pending::MAWeaponLoadout_selectedGroup(loadout); // +0x98
    MoeEntity* group = current ? current : pending::MAWeaponLoadout_defaultGroup(loadout);

    const double now = gameTime();
    if (m_lastWeaponChange != 0.0f &&
        static_cast<X87>(pending::MAMech_minWeaponChangeTime(mech)) + m_lastWeaponChange > now) // +0x588
        return group;
    if (group != nullptr) {
        MoeEntity* barrel = pending::MAWpnGrp_barrel(group);
        if (pending::MABarrel_byte(barrel, 0x9d)) {
            X87 hold = 0.0f;
            const std::int32_t rate = pending::MABarrel_int(pending::MAWpnGrp_barrel(group), 0xa0);
            if (rate != 0)
                hold = 100.0f / static_cast<X87>(rate);
            if (hold + m_lastWeaponChange > now)
                return group;
        }
        if (pending::MABarrel_byte(pending::MAWpnGrp_barrel(group), 0xbe) &&
            static_cast<X87>(pending::MABarrel_float(pending::MAWpnGrp_barrel(group), 0xc8)) +
                    m_lastWeaponChange >
                now)
            return group;
        if (isFastWeapon(group) && static_cast<X87>(m_burstLength) + m_burstStart > now) // MA 0x0018a130
            return group;
    }

    MoeEntity* places[4] = {};
    std::int32_t count = 0;
    for (MoeEntity* candidate = pending::MAWeaponLoadout_firstGroup(loadout); candidate != nullptr;
         candidate = pending::MAWeaponLoadout_nextGroup(loadout, candidate)) {
        const float range = pending::MABarrel_float(pending::MAWpnGrp_barrel(candidate), 0xf8);
        const std::int32_t weaponClass = pending::MAWpnGrp_weaponClass(candidate); // +0xa8
        const bool heavy = evading && weaponClass == 5;
        if (candidate != current) {
            if (pending::MAWpnGrp_113770(candidate) == nullptr)
                continue;
            if (!pending::MABarrel_10a330(pending::MAWpnGrp_barrel(candidate), 1, m_charging ? 1 : 0))
                continue;
            if (weaponClass >= 3 && !heavy)
                continue;
        }
        if (range < distance || std::isnan(range) || std::isnan(distance))
            continue;
        // OpenMA: a class outside 0-3 (the selected group's; the original
        // writes past its four places then) takes no place.
        const std::int32_t place = heavy ? 3 : weaponClass;
        if (place < 0 || place > 3)
            continue;
        places[place] = candidate;
        ++count;
    }
    if (count == 0)
        return current;

    MTRandom& random = engine::statics::randomB(); // 0x005254c8
    const std::int32_t placeCount = (evading ? 1 : 0) + 3;
    std::int32_t start = 0;
    if (count > 1)
        start = random.randRange(0, placeCount); // MA 0x001f70b0
    MoeEntity* chosen = nullptr;
    for (std::int32_t i = 0; i < placeCount; ++i) {
        chosen = places[(i + start) % placeCount];
        if (chosen != nullptr)
            break;
    }
    pending::MAWeaponLoadout_selectGroup(loadout, chosen); // MA 0x000c5150
    if (pending::MABarrel_byte(pending::MAWpnGrp_barrel(chosen), 0x9d))
        m_chargeThreshold = static_cast<float>(random.randRange(70, 100));
    if (chosen == nullptr || current == nullptr)
        return chosen;
    if (pending::MAWpnGrp_weaponClass(chosen) == pending::MAWpnGrp_weaponClass(current))
        return chosen;
    m_lastWeaponChange = static_cast<float>(gameTime());
    pending::MAWeaponLoadout_c5f40(loadout, 1);
    m_charging = false;
    return chosen;
}

// MA 0x00189cd0 (named maybe_MAMechAIBrain::VSlot13; OpenMA: MoveTo; ftol):
// the throttle percent is the mech's walk percentage less 1 (100 to run)
// without a speed, otherwise the speed over the jump speed (jumping, when
// it has one) or the body's maximum, times 100. A jump does not face the
// point and sets the mech's climb to the one kept at Attach. The helper
// steers; the mech arrived within 10 (7 jumping, or once it passed the point
// as seen from the jump's start), but not while airborne, and a jump ends
// then. Last, the jump jets, the run flag (the walk percentage, truncated,
// below the target speed's percent of the speed cap) and the probe.
bool MAMechAIBrain::moveTo(const Vec3& point, bool run, bool face, float speed, bool jump) {
    if (!MAAIBrain::moveTo(point, run, false, 0.0f, false)) // MA 0x0018a8f0
        return false;
    MoeEntity* mech = m_owner;
    float throttle;
    if (speed == 0.0f) {
        X87 percent = static_cast<X87>(pending::MAMech_walkPercent(mech)) - 1.0f; // +0x7c8, MA 0x002e8dc0
        if (run)
            percent = 100.0f; // MA 0x002e95d0
        throttle = static_cast<float>(percent);
    } else {
        const float jumpSpeed = pending::MAMech_jumpSpeed(mech); // +0x520
        X87 ratio;
        if (jump && jumpSpeed != 0.0f)
            ratio = static_cast<X87>(speed) / jumpSpeed;
        else
            ratio = static_cast<X87>(speed) / m_body->maxSpeed(); // body +0x114
        throttle = static_cast<float>(ratio * 100.0f);
    }
    AISteerParams params;
    params.throttlePercent = throttle;
    params.face = face;
    params.jump = jump;
    if (jump) {
        params.face = false;
        pending::MAMech_setJumpClimb(mech, m_jumpClimb); // +0x524
    }
    setTorsoTurnRate();
    pending::AISteering_setTarget(m_steering, point); // MA 0x0019e3c0
    Vec3 steered;
    pending::AISteering_steer(m_steering, steered, params); // MA 0x0019fbf0
    const Vec3& at = m_body->state().position;
    bool arrived = pending::withinDistance(at, point, 10.0f); // MA 0x00114120
    if (jump) {
        arrived = pending::withinDistance(at, point, 7.0f);
        bool settle = arrived;
        if (!arrived) {
            const X87 a = static_cast<X87>(point.x) - m_lastWaypoint.x;
            const X87 b = static_cast<X87>(point.z) - m_lastWaypoint.z;
            const X87 c = static_cast<X87>(point.x) - at.x;
            const X87 d = static_cast<X87>(point.z) - at.z;
            const X87 passed = d * b + c * a;
            if (passed <= 0.0) {
                arrived = true;
                settle = true;
            }
        }
        if (settle) {
            if (m_body->isAirborne(m_body->state())) // slot 3
                arrived = false;
            stopJumpJet(true);
        }
    }
    updateJumpJet();
    X87 ratio = m_body->targetState().getSpeed(); // MA 0x0021b0b0
    if (m_body->speedCap() != 0.0f)               // +0x118
        ratio = ratio / m_body->speedCap();
    const X87 percent = 100.0f * ratio;
    const std::int32_t walk = ftol32(pending::MAMech_walkPercent(mech));    // MA 0x001d0a50
    pending::MAMech_setRunning(mech, !(static_cast<X87>(walk) >= percent)); // MA 0x000eecd0
    probeAhead(true);                                                       // MA 0x0018b280
    return arrived;
}

// MA 0x001898c0 MAMechAIBrain::StartJumpJet
bool MAMechAIBrain::startJumpJet(const Vec3& direction, float duration, std::int32_t /*unused*/, float side) {
    MoeEntity* mech = m_owner;
    const float fuel = pending::MAMech_jumpFuel(mech); // +0x50c
    bool ready = false;
    if (fuel > 1.0f) {
        const std::int32_t animation = pending::MAMech_animationIndex(mech); // MA 0x000eeef0
        ready = animation != kJumpAnimation1 && pending::MAMech_animationIndex(mech) != kJumpAnimation2;
    }
    if (side == 0.0f)
        side = 1.0f;
    else if (side > 1.0f)
        side = 1.0f;
    else if (side < -1.0f)
        side = -1.0f;
    if (!ready)
        return false;
    if (duration > fuel)
        duration = fuel;
    Vec3 v = direction;
    v.normalize(); // MA 0x00037c50
    m_jumpDirection = v;
    m_jumpDirection.normalize();
    m_jumpEnd = static_cast<float>(gameTime() + duration);
    m_jumping = true;
    m_jumpStart = static_cast<float>(gameTime());
    m_jumpSide = side;
    return true;
}

// MA 0x001899f0 (unnamed; OpenMA: StopJumpJet)
void MAMechAIBrain::stopJumpJet(bool clearVelocity) {
    m_jumping = false;
    if (!clearVelocity)
        return;
    Vec3& velocity = m_body->freeState().velocity; // +0x1ac
    const float down = velocity.y <= 0.0f ? velocity.y : 0.0f;
    velocity = Vec3{0.0f, down, 0.0f};
}

// MA 0x00189a60 MAMechAIBrain::UpdateJumpJet (x87 reviewed): past its end
// the jet stops; a running jet turns (0, 0, side) by the heading plus the
// torso's twist and hands the mech the jet's forward part (its dot with the
// jet's direction, stored) and its side part (the same vector turned a
// further 90 degrees, the SinCos of 1.5707964f rounded and the turned
// components left unrounded).
void MAMechAIBrain::updateJumpJet() {
    MoeEntity* mech = m_owner;
    if (gameTime() > m_jumpEnd)
        m_jumping = false;
    if (!m_jumping) {
        pending::MAMech_jumpJetControl(mech, false, 0.0f, 0.0f); // MA 0x000ef110
        return;
    }
    Vec3 v{0.0f, 0.0f, m_jumpSide};
    const float heading = m_body->state().heading;      // +0x74
    const X87 twist = pending::MAMech_torsoTwist(mech); // MA 0x000f09f0
    engine::vec3RotateY(v, static_cast<float>((twist + heading) * 0.017453292f),
                        v); // MA 0x002ea128, 0x00037d00
    const Vec3& jet = m_jumpDirection;
    const float forward = static_cast<float>((static_cast<X87>(v.z) * jet.z + static_cast<X87>(v.y) * jet.y) +
                                             static_cast<X87>(v.x) * jet.x);
    float s = 0.0f;
    float c = 0.0f;
    math::sinCos(std::bit_cast<float>(0x3fc90fdbu), &s, &c); // MA 0x001f5dc0
    const X87 turnedZ = static_cast<X87>(v.z) * c - static_cast<X87>(s) * v.x;
    const X87 turnedX = static_cast<X87>(v.z) * s + static_cast<X87>(c) * v.x;
    const float side =
        static_cast<float>((turnedZ * jet.z + static_cast<X87>(v.y) * jet.y) + turnedX * jet.x);
    pending::MAMech_jumpJetControl(mech, true, forward, side);
}

// MA 0x00189b80 MAMechAIBrain::CanJumpOver (FastLength3): the obstacle's top
// (its model's top above its body, +0xe0) over the mech's position plus 2,
// at least 0, must be within the mech's jump height, and the flight (the
// FastLength3 distance over the jump speed; 0 without one) within its
// fuel. The flight time is kept (+0x1ec).
bool MAMechAIBrain::canJumpOver(MoeEntity* obstacle) {
    MoeEntity* mech = m_owner;
    MACorporal* corporal = asCorporal(obstacle);
    if (corporal == nullptr || corporal->physicsBody() == nullptr) // OpenMA: nothing to clear
        return false;
    const Vec3& over = corporal->physicsBody()->state().position; // MA 0x000e5e30
    const Vec3& self = m_body->state().position;
    X87 height = ((static_cast<X87>(corporal->modelTop()) + over.y) - self.y) + 2.0f; // MA 0x002eaa64
    if (height < 0.0)
        height = 0.0f;
    if (height > pending::MAMech_maxJumpHeight(mech)) // +0x568
        return false;
    const float dx = static_cast<float>(static_cast<X87>(over.x) - self.x);
    const float dy = static_cast<float>(static_cast<X87>(over.y) - self.y);
    const float dz = static_cast<float>(static_cast<X87>(over.z) - self.z);
    const float distance = static_cast<float>(math::fastLength3(dx, dy, dz)); // MA 0x001f5900
    X87 flight = 0.0f;
    const float jumpSpeed = pending::MAMech_jumpSpeed(mech); // +0x520
    if (jumpSpeed != 0.0f)
        flight = static_cast<X87>(distance) / jumpSpeed;
    if (flight > pending::MAMech_jumpFuel(mech)) // +0x50c
        return false;
    m_jumpTime = static_cast<float>(flight);
    return true;
}

// MA 0x00189c70 (named maybe_MAMechAIBrain::SetTorsoTurnRate)
void MAMechAIBrain::setTorsoTurnRate() {
    const float torso = pending::MAMech_torsoTurnRate(m_owner); // +0x35c
    m_body->setMaxRotationSpeed(
        static_cast<float>(math::abs(m_body->state().yawRate) + torso)); // MA 0x00216f90
    m_body->setMaxRotationAccel(5000.0f);                                // MA 0x00216fb0
}

} // namespace ma::game
