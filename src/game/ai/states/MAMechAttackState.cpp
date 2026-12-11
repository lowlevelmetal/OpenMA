// MA 0x0019c7a0 MAMechAttackState::OnUpdate (unit G12; local/re/maps/ai.md
// 2.5): the 'Mech's fight, once a frame while the Attack state is current.
#include "core/Geometry.h"
#include "core/Random.h"
#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/ai/MoePath.h"
#include "engine/ai/MoePathGraph.h"
#include "engine/bootstrap/StaticObjects.h"
#include "engine/moe/MoeEntity.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/VectorOps.h"
#include "engine/scene/SceneNode.h"
#include "game/ai/MAAIBrain.h"
#include "game/ai/MAMechAIBrain.h"
#include "game/ai/MAPathDB.h"
#include "game/ai/states/AIStateSupport.h"
#include "game/ai/states/MAMechStates.h"
#include "game/entity/MACorporal.h"
#include "game/mech/MAMech.h"
#include "game/mech/MAMover.h"
#include "game/mech/MAPhysicsBody.h"
#include "game/player/GameOptions.h"
#include "game/weapons/MABarrel.h"
#include "game/weapons/MAWeaponLoadout.h"
#include "game/weapons/MAWpnGrp.h"
#include "game/world/GameClassIds.h"

namespace ma::game {

namespace {

engine::SceneNode* parentOf(engine::SceneNode* node) {
    return node != nullptr ? node->parent() : nullptr; // +0x04
}

Vec3 scaled(const Vec3& v, float s) {
    return {static_cast<float>(static_cast<X87>(v.x) * s), static_cast<float>(static_cast<X87>(v.y) * s),
            static_cast<float>(static_cast<X87>(v.z) * s)};
}

// The jump-jet decisions of the Engage and Strafe modes (the same code
// twice in the original): a dodge when hit in the last half second hard
// enough, by chance, with fuel, not airborne and not too soon after the last
// (else retry in 0.5 s); otherwise a jump over the target by chance (retry in
// 1 s), with fuel, when the brain says it can.
struct JumpDecision {
    bool jump = false;
    bool over = false;
};

JumpDecision decideJump(engine::MoeAIBrainRoot* brain, engine::MoeEntity* owner, engine::MoeEntity* target) {
    JumpDecision d;
    const bool grounded = !asMech(owner)->isJumping() && !asMech(owner)->isThrusting();
    const X87 now = ai_state::gameTime();
    const auto nowf = static_cast<float>(now); // an FST: the first test uses the double
    if (!(now - static_cast<MAAIBrain*>(brain)->m_hitTime > 0.5f) && grounded &&
        static_cast<X87>(asMech(owner)->aiJumpJetPause()) +
                static_cast<MAMechAIBrain*>(brain)->m_lastDodgeTime <
            nowf &&
        nowf > static_cast<MAMechAIBrain*>(brain)->m_dodgeRetryTime) {
        bool retry = true;
        if (asMech(owner)->aiJumpJetDamage() < static_cast<MAAIBrain*>(brain)->m_hitDamage) {
            const float chance = asMech(owner)->aiJumpJetEvade();
            if (engine::statics::randomB().randFloatRange(0.0f, 100.0f) < chance) {
                retry = false;
                if (asMech(owner)->fuel() > 1.0f) {
                    d.jump = true;
                    static_cast<MAMechAIBrain*>(brain)->m_lastDodgeTime =
                        static_cast<float>(ai_state::gameTime());
                }
            }
        }
        if (retry)
            static_cast<MAMechAIBrain*>(brain)->m_dodgeRetryTime =
                static_cast<float>(ai_state::gameTime() + 0.5f);
    }
    if (d.jump || asMech(owner)->isJumping() || asMech(owner)->isThrusting())
        return d;
    const X87 t = ai_state::gameTime();
    if (t > static_cast<X87>(asMech(owner)->aiJumpJetOverPause()) +
                static_cast<MAMechAIBrain*>(brain)->m_lastJumpOverTime &&
        t > static_cast<MAMechAIBrain*>(brain)->m_jumpOverRetryTime) {
        const float chance = asMech(owner)->aiJumpJetOver();
        if (engine::statics::randomB().randFloatRange(0.0f, 100.0f) < chance) {
            if (asMech(owner)->fuel() > 1.0f && static_cast<MAMechAIBrain*>(brain)->canJumpOver(target)) {
                d.jump = true;
                static_cast<MAMechAIBrain*>(brain)->m_lastJumpOverTime =
                    static_cast<float>(ai_state::gameTime());
                d.over = true;
            }
        } else {
            static_cast<MAMechAIBrain*>(brain)->m_jumpOverRetryTime =
                static_cast<float>(ai_state::gameTime() + 1.0f);
        }
    }
    return d;
}

} // namespace

// MA 0x0019c7a0 MAMechAttackState::OnUpdate. x87: every float store checked
// against the listing (the target direction, the fire speed, the reaction
// time, the defensive device's time, the retreat distance, the strafe
// vectors, the leash); Math::Atan2 and SinCos (Vec3::RotateY) are
// ulp-level.
void MAMechAttackState::onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    bool slowToFireHolds = false;
    engine::MoePhysicsBody* const body = static_cast<MAAIBrain*>(brain)->m_body; // +0x24
    if (body == nullptr)
        return;
    // (IsKindOf(MAMech) on the owner, the answer dropped)
    engine::MoeEntity* const owner = brain->m_owner;
    engine::MoeEntity* const target = static_cast<MAAIBrain*>(brain)->m_target;
    if (target == nullptr)
        return;
    MAMover* const mover = ai_state::asMover(owner);
    MACorporal* const targetCorporal = asCorporal(target);
    engine::MoePhysicsBody* const ownBody = ai_state::bodyOf(owner);
    engine::MoePhysicsBody* const targetBody = ai_state::bodyOf(target);
    if (mover == nullptr || targetCorporal == nullptr || ownBody == nullptr || targetBody == nullptr)
        return; // OpenMA: the original has them all
    const X87 now = ai_state::gameTime();

    // The target's direction in the torso's frame (the firing angle) and in
    // the torso's parent's frame (the torso's aim); without a torso, the
    // body's node's.
    const Vec3 toTarget = targetBody->state().position - ownBody->state().position;
    engine::SceneNode* const torsoNode = asMech(owner)->torsoNode(); // +0x4b0
    engine::SceneNode* const frameNode = torsoNode != nullptr ? torsoNode : mover->sceneNode();
    const Vec3 inParent = MAWpnGrp::worldToLocalDirection(toTarget, parentOf(frameNode));
    const Vec3 inFrame = MAWpnGrp::worldToLocalDirection(toTarget, frameNode);
    if (torsoNode != nullptr)
        (void)MAWpnGrp::worldToLocalDirection(toTarget, parentOf(mover->sceneNode())); // computed and dropped

    const bool targetIsMech = target->isKindOf(class_ids::MAMech());
    bool targetIsTank = false;
    bool targetIsPerson = false;
    if (!targetIsMech)
        targetIsTank = target->isKindOf(ai_state::tankClassId());
    if (targetIsMech || !targetIsTank)
        targetIsPerson = target->isKindOf(ai_state::personClassId());
    const bool targetUnarmed = targetCorporal->weaponLoadout() == nullptr; // +0xbc
    Vec3 aim;
    targetCorporal->getTargetPoint(aim); // slot 36

    // Line of fire from 8 above the body to the target's aim point.
    const Vec3& own = body->state().position;
    const Vec3 eye{own.x, static_cast<float>(static_cast<X87>(own.y) + 8.0f), own.z};
    bool canSee = false;
    if (MAWpnGrp::hasLineOfFire(eye, aim, asCorporal(owner), target, 3)) {
        static_cast<MAAIBrain*>(brain)->m_lastSeen = aim;
        canSee = true;
    }
    engine::MoePhysicsBody* const aimer = torsoNode != nullptr ? &asMech(owner)->torsoBody() : ownBody;
    if (aimer != nullptr)
        aimer->setTargetFromDirection(0, inParent, true, 1.0f);

    engine::MoeEntity* group = nullptr;
    if (mover->weaponLoadout() != nullptr)
        group = asWeaponLoadout(mover->weaponLoadout())->cursor(); // +0x98
    float range = 0.0f;
    if (group != nullptr)
        range = asBarrel(asWpnGrp(group)->barrel())->range(); // +0xf8

    // "Slow To Fire": slow means below Max Fire Speed percent of the maximum
    // speed (or nearly stopped); the time it has been so is kept.
    const float fireSpeed = static_cast<float>(static_cast<X87>(ownBody->maxSpeed()) *
                                               (static_cast<X87>(asMech(owner)->aiMaxFireSpeed()) * 0.01f));
    bool tooFast = math::abs(static_cast<float>(ownBody->state().getSpeed())) > fireSpeed;
    if (math::abs(static_cast<float>(ownBody->state().getSpeed())) < 0.0002f)
        tooFast = false;
    if (!static_cast<MAAIBrain*>(brain)->m_wasSlow && !tooFast)
        static_cast<MAAIBrain*>(brain)->m_slowSinceTime = static_cast<float>(now);
    static_cast<MAAIBrain*>(brain)->m_wasSlow = !tooFast;

    // Fire: in 0.9 x range, within 30 degrees of the torso's front, with a
    // clear line from the muzzle, the barrel ready, slow enough, and after
    // the first-shot reaction (0.75-1.5 s).
    bool barrelClear = true;
    if (group != nullptr &&
        MAWpnGrp::inRange(asCorporal(target), asCorporal(owner),
                          static_cast<float>(static_cast<X87>(range) * 0.9f), false) &&
        math::abs(static_cast<float>(math::atan2(inFrame.x, inFrame.z) * 57.295776f)) <= 30.0f) {
        bool proceed = true;
        if (asWpnGrp(group)->updateBayNode() != nullptr) {
            const Vec3 muzzle = asWpnGrp(group)->updateBayNode()->worldPosition(); // MA 0x0004c900
            barrelClear = MAWpnGrp::hasLineOfFire(muzzle, aim, asCorporal(owner), target, 3);
            proceed = barrelClear;
        }
        if (proceed) {
            canSee = true;
            bool fire = asBarrel(asWpnGrp(group)->barrel())
                            ->canFire(true, static_cast<MAAIBrain*>(brain)->m_charging);
            if (fire && asMech(owner)->aiSlowToFire()) {
                slowToFireHolds = true;
                if (!static_cast<MAAIBrain*>(brain)->m_wasSlow ||
                    static_cast<X87>(asMech(owner)->aiAtSpeedTime()) >
                        now - static_cast<MAAIBrain*>(brain)->m_slowSinceTime)
                    fire = false;
            }
            bool reacted = static_cast<MAAIBrain*>(brain)->m_reactionDone;
            if (!reacted) {
                if (static_cast<MAAIBrain*>(brain)->m_reactionTime == 0.0f) {
                    const X87 r = engine::statics::randomB().randFloatRange(50.0f, 100.0f);
                    static_cast<MAAIBrain*>(brain)->m_reactionTime =
                        static_cast<float>((r * 0.01f) * 1.5f + now);
                } else if (now > static_cast<MAAIBrain*>(brain)->m_reactionTime) {
                    static_cast<MAAIBrain*>(brain)->m_reactionDone = true;
                }
                reacted = static_cast<MAAIBrain*>(brain)->m_reactionDone;
            }
            if (reacted && fire)
                static_cast<MAAIBrain*>(brain)->fireAtTarget(eye, aim, group, target);
        }
    }

    // May the 'Mech move towards the target: a clear way the zone allows (or
    // an unarmed target in the line of fire).
    ObstacleHit sweep;
    bool clear = !MAWpnGrp::probeTerrain(asCorporal(owner), aim - ownBody->state().position, sweep);
    if (MAPhysicsBody* zone = ai_state::physicsOf(owner);
        zone != nullptr && !zone->isZoneAllowed(ownBody->state().position))
        clear = false;
    if (targetUnarmed && barrelClear)
        clear = true;

    // Evasion: an Evasion Arc, and when "Evade Only When Shot", a hit or an
    // attack in the last 8 s.
    bool evade = false;
    if (asMech(owner)->aiEvasionArc() > 0.0002f) {
        evade = true;
        if (asMech(owner)->aiEvasionShot() && now - static_cast<MAAIBrain*>(brain)->m_hitTime > 8.0f &&
            now - static_cast<MAAIBrain*>(brain)->m_lastAttackTime > 8.0f)
            evade = false;
    }
    const std::int32_t previous = static_cast<MAMechAIBrain*>(brain)->m_tactic;
    bool retreatAllowed = static_cast<MAAIBrain*>(brain)->m_retreatTime == 0.0f;
    if (previous == Reposition) {
        if (now - static_cast<MAAIBrain*>(brain)->m_retreatTime < 6.0)
            retreatAllowed = true;
    } else if (now > static_cast<MAAIBrain*>(brain)->m_retreatTime) {
        retreatAllowed = true;
    }
    float preferred = mover->preferredRange(); // +0x1a8, 0: the weapon's range
    if (preferred == 0.0f && group != nullptr)
        preferred = static_cast<float>(static_cast<X87>(asBarrel(asWpnGrp(group)->barrel())->range()) * 0.9f);
    const X87 r34 = static_cast<X87>(preferred) * 0.34f;
    const float retreatDistance = 25.0f > r34 ? 25.0f : static_cast<float>(r34);

    // The defensive device when charged (MAMover::DefenseMeter) and due:
    // type 3 fires the loadout's class 4, types other than 4 switch on; then
    // the next use after the recharge time and 20-40 s (1-2 s in the 'Mech
    // states 0x13 and 0x14).
    if (mover->defenseType() != 0 && mover->defenseMeter() == 1.0 &&
        now > static_cast<MAAIBrain*>(brain)->m_nextDefenseTime) {
        if (mover->defenseType() == 3)
            (void)asWeaponLoadout(mover->weaponLoadout())
                ->fireClass(&aim, 4, 0u, target, nullptr, 1.0f, true);
        else if (mover->defenseType() != 4)
            mover->setDefense(true, false); // slot 43
        const std::int32_t state = asMech(owner)->mechType();
        const bool down = state == 0x13 || state == 0x14;
        static_cast<MAAIBrain*>(brain)->m_nextDefenseTime =
            static_cast<float>(static_cast<X87>(mover->defenseRechargeTime()) + now);
        const X87 extra = down ? engine::statics::randomB().randFloatRange(1.0f, 2.0f)
                               : engine::statics::randomB().randFloatRange(20.0f, 40.0f);
        static_cast<MAAIBrain*>(brain)->m_nextDefenseTime =
            static_cast<float>(extra + static_cast<MAAIBrain*>(brain)->m_nextDefenseTime);
    }

    // The tactical mode (ai.md 2.5).
    std::int32_t mode = Hold;
    if (!canSee || !clear || (group != nullptr && !barrelClear)) {
        mode = Approach;
    } else if (group != nullptr &&
               !MAWpnGrp::inRange(asCorporal(target), asCorporal(owner), preferred, false)) {
        mode = Engage;
    } else if (slowToFireHolds && asMech(owner)->aiMaxFireSpeed() < 0.0002f) {
        mode = Hold;
    } else if ((group != nullptr && !barrelClear) || targetIsPerson || targetUnarmed) {
        mode = Engage;
    } else if (retreatAllowed &&
               (MAWpnGrp::inRange(asCorporal(target), asCorporal(owner), retreatDistance, false) ||
                previous == Reposition)) {
        mode = Reposition;
    } else if (targetIsMech && evade &&
               MAWpnGrp::inTorsoArc(asCorporal(owner), asCorporal(target), asMech(owner)->aiEvasionArc())) {
        mode = Strafe;
    } else if (targetIsTank && evade &&
               MAWpnGrp::inTurretArc(asCorporal(owner), asCorporal(target), asMech(owner)->aiEvasionArc())) {
        mode = Strafe;
    }
    // (Here the original computes Math::Cos(pi/2), and without a torso
    // Math::Cos(pi/4), and drops both.)
    if (mode == Reposition) {
        if (previous != Reposition)
            static_cast<MAAIBrain*>(brain)->m_retreatTime = static_cast<float>(now);
    } else if (previous == Reposition) {
        static_cast<MAAIBrain*>(brain)->m_retreatTime = static_cast<float>(now + 7.0f);
    }

    // The leash's anchor when the defended entity is gone: the original reads
    // a stack slot only the Strafe mode writes (uninitialised otherwise;
    // OpenMA: zero).
    Vec3 anchor{};
    const Vec3& ownPos = ownBody->state().position;
    const Vec3& targetPos = targetBody->state().position;
    switch (mode) {
    case Approach: {
        if (static_cast<MAAIBrain*>(brain)->m_moveMode == 1) {
            const bool done = static_cast<MAAIBrain*>(brain)->m_pathDone;
            static_cast<MAMechAIBrain*>(brain)->m_pathEndTime = static_cast<float>(now);
            if (!done)
                break;
            static_cast<MAAIBrain*>(brain)->setMoveMode(4, 3);
            Vec3 forward;
            ownBody->getForward(forward);
            const Vec3 ahead = scaled(forward, 100.0f);
            Ray ray;
            ray.set(ownPos, ahead);
            static_cast<MAAIBrain*>(brain)->m_moveTarget =
                ray.pointAt(static_cast<float>(engine::vec3Length(ahead) * 0.8f));
            break;
        }
        if (engine::MoeEntity* db =
                static_cast<engine::MoeEntity*>(static_cast<MAAIBrain*>(brain)->m_pathDb)) {
            if (engine::MoePathGraph* graph = static_cast<MAPathDB*>(db)->graph(0)) {
                float scale = 1.0f;
                if (GameOptions::get().missionNumber() == 7) // +0x94
                    scale = 2.0f;
                const auto radius = static_cast<float>(static_cast<X87>(scale) * 30.0f);
                engine::MoePathNode* from = graph->findNearestNode(body->state().position, 0, radius);
                engine::MoePathNode* to = graph->findNearestNode(targetPos, 0, radius);
                static_cast<MAAIBrain*>(brain)->m_path.m_graph = graph;
                if (engine::MoePath* path = &static_cast<MAAIBrain*>(brain)->m_path)
                    path->compute(from, to, static_cast<float>(static_cast<X87>(scale) + scale));
                if (static_cast<MAAIBrain*>(brain)->setMoveMode(1, 3))
                    break;
                static_cast<MAAIBrain*>(brain)->setMoveMode(4, 3);
            }
        }
        const Vec3 seen = static_cast<MAAIBrain*>(brain)->m_lastSeen;
        if (seen.lengthSquared() != 0.0 && engine::vec3Length(body->state().position - seen) > 5.0f) {
            static_cast<MAAIBrain*>(brain)->m_moveTarget = seen;
            break;
        }
        const Vec3 d = targetPos - ownPos;
        Ray ray;
        ray.set(ownPos, d);
        static_cast<MAAIBrain*>(brain)->m_moveTarget =
            ray.pointAt(static_cast<float>(engine::vec3Length(d) * 0.8f));
        break;
    }
    case JumpInPlace:
        (void)static_cast<MAMechAIBrain*>(brain)->startJumpJet(Vec3{}, 10.0f, 0, 0.0f);
        break;
    case Engage: {
        static_cast<MAAIBrain*>(brain)->setMoveMode(4, 3);
        Ray ray;
        ray.set(targetPos, ownPos - targetPos);
        if (!targetIsPerson)
            static_cast<MAAIBrain*>(brain)->m_moveTarget =
                ray.pointAt(static_cast<float>(static_cast<X87>(preferred) * 0.7f));
        else
            static_cast<MAAIBrain*>(brain)->m_moveTarget = ray.pointAt(-15.0f); // over the infantry
        const JumpDecision jump = decideJump(brain, owner, target);
        if (!targetIsMech || !jump.jump)
            break;
        if (jump.over)
            (void)static_cast<MAMechAIBrain*>(brain)->startJumpJet(
                targetPos - ownPos, static_cast<MAMechAIBrain*>(brain)->m_jumpTime, 0, 0.0f);
        else
            (void)static_cast<MAMechAIBrain*>(brain)->startJumpJet(
                static_cast<MAAIBrain*>(brain)->m_moveTarget - ownPos, 1.0f, 0, 0.0f);
        break;
    }
    case Reposition: {
        static_cast<MAAIBrain*>(brain)->setMoveMode(4, 3);
        Vec3 away = ownPos - targetPos;
        away.normalize();
        Vec3 forward;
        ownBody->getForward(forward);
        if ((static_cast<X87>(away.y) * forward.y + static_cast<X87>(forward.z) * away.z) +
                static_cast<X87>(forward.x) * away.x <
            0.0)
            forward = -forward; // (and then overwritten, sic)
        const bool fresh = previous != Reposition;
        // (Not fresh: the original subtracts the position from the move goal
        // and drops the result.)
        ClearDirectionRequest probe;
        probe.corporal = asCorporal(owner);
        probe.dir = away;
        probe.turnPositive = true;
        probe.angleMin = 0.0f;
        probe.angleMax = 45.0f;
        probe.minDistance = 62.0f;
        probe.probeLength = 100.0f;
        if (fresh) {
            probe.randomize = true;
            probe.angleMin = 30.0f;
            probe.angleMax = 55.0f;
        }
        Vec3 dir = away;
        ObstacleHit found;
        if (!MAWpnGrp::findClearDirection(static_cast<MAAIBrain*>(brain)->m_steering.m_halfWidth, probe, dir,
                                          found)) {
            mode = Hold;
            static_cast<MAAIBrain*>(brain)->m_retreatTime = static_cast<float>(now + 7.0f);
            break;
        }
        Ray ray;
        ray.set(ownPos, dir);
        static_cast<MAAIBrain*>(brain)->m_moveTarget = ray.pointAt(300.0f);
        break;
    }
    case Strafe: {
        static_cast<MAAIBrain*>(brain)->setMoveMode(4, 3);
        const JumpDecision jump = decideJump(brain, owner, target);
        if (!ownBody->blocked() && !jump.jump &&
            static_cast<X87>(static_cast<MAAIBrain*>(brain)->m_strafeFlipTime) + 2.0f >= ai_state::gameTime())
            break;
        Vec3 d = targetPos - ownPos;
        d.normalize();
        // The way the target (its torso, for a 'Mech) faces.
        X87 heading = targetBody->state().heading;
        if (asMech(target)->torsoNode() != nullptr)
            if (engine::MoePhysicsBody* torso = &asMech(target)->torsoBody())
                heading = heading + torso->state().heading; // +0x2b0
        Vec3 facing;
        facing = rotateY(Vec3{0.0f, 0.0f, 1.0f}, static_cast<float>(heading * 0.017453292f));
        // (the target body's forward is taken and dropped)
        Vec3 forward;
        ownBody->getForward(forward);
        const float negDz = -d.z;
        // The strafe's side: the forward, reversed on the other side (its z
        // stays the forward's in the stack slot the leash may read).
        const bool side = static_cast<MAMechAIBrain*>(brain)->m_strafeSide;
        anchor = forward;
        X87 sideZ = forward.z;
        if (side) {
            anchor.x = static_cast<float>(static_cast<X87>(forward.x) * -1.0f);
            anchor.y = static_cast<float>(static_cast<X87>(forward.y) * -1.0f);
            sideZ = static_cast<X87>(forward.z) * -1.0f;
        }
        const X87 crossA =
            (static_cast<X87>(d.z) * facing.x + static_cast<X87>(d.x) * -static_cast<X87>(facing.z)) +
            static_cast<X87>(d.y) * 0.0f;
        const X87 crossB = (-static_cast<X87>(facing.z) * anchor.x + static_cast<X87>(facing.x) * sideZ) +
                           static_cast<X87>(anchor.y) * 0.0f;
        // Facing us on the strafe's side: flip sides, at most every 6 s (3 s
        // back).
        const bool exposed = crossA < 0.0 ? crossB < 0.0 : crossB > 0.0;
        bool flipped = false;
        if (exposed) {
            if (!side) {
                if (static_cast<X87>(static_cast<MAAIBrain*>(brain)->m_strafeFlipTime) + 6.0f <
                    ai_state::gameTime()) {
                    static_cast<MAMechAIBrain*>(brain)->m_strafeSide = true;
                    flipped = true;
                    static_cast<MAAIBrain*>(brain)->m_strafeFlipTime =
                        static_cast<float>(ai_state::gameTime());
                }
            } else if (static_cast<X87>(static_cast<MAAIBrain*>(brain)->m_strafeFlipTime) + 3.0f <
                       ai_state::gameTime()) {
                static_cast<MAMechAIBrain*>(brain)->m_strafeSide = false;
                flipped = true;
                static_cast<MAAIBrain*>(brain)->m_strafeFlipTime = static_cast<float>(ai_state::gameTime());
            }
        }
        if (static_cast<X87>(static_cast<MAMechAIBrain*>(brain)->m_pathEndTime) + 2.0f > ai_state::gameTime())
            static_cast<MAMechAIBrain*>(brain)->m_strafeSide = false;
        if (static_cast<MAMechAIBrain*>(brain)->m_strafeSide)
            forward = scaled(forward, -1.0f);
        const X87 crossC = (static_cast<X87>(d.x) * forward.z + static_cast<X87>(forward.x) * negDz) +
                           static_cast<X87>(forward.y) * 0.0f;
        const float sign = crossC > 0.0 ? 1.0f : -1.0f;
        ClearDirectionRequest probe;
        probe.corporal = asCorporal(owner);
        probe.turnPositive = true;
        probe.minDistance = 32.0f;
        probe.probeLength = 65.0f;
        probe.dir = {static_cast<float>(static_cast<X87>(negDz) * sign),
                     static_cast<float>(static_cast<X87>(0.0f) * sign),
                     static_cast<float>(static_cast<X87>(sign) * d.x)};
        probe.tryBackward = false;
        probe.tryExtra = flipped;
        if (flipped)
            probe.extraDir = {-d.x, -d.y, negDz};
        probe.randomize = true;
        probe.angleMin = 35.0f;
        probe.angleMax = 50.0f;
        Vec3 dir = forward;
        ObstacleHit found;
        if (MAWpnGrp::findClearDirection(static_cast<MAAIBrain*>(brain)->m_steering.m_halfWidth, probe, dir,
                                         found)) {
            Ray ray;
            ray.set(ownPos, dir);
            static_cast<MAAIBrain*>(brain)->m_moveTarget =
                ray.pointAt(static_cast<float>(static_cast<X87>(range) * 0.9f));
        } else {
            static_cast<MAAIBrain*>(brain)->m_moveTarget = ownPos;
        }
        // Stay within 0.85 x the preferred range of the target.
        Vec3 off = static_cast<MAAIBrain*>(brain)->m_moveTarget - targetPos;
        if (math::fastLength3(off.x, off.y, off.z) > preferred) { // MA 0x00030110 Vec3::FastLength
            off.normalize();
            const auto oz = static_cast<float>(static_cast<X87>(preferred) * off.z);
            const auto sx = static_cast<float>((static_cast<X87>(off.x) * preferred) * 0.85f);
            const auto sy = static_cast<float>((static_cast<X87>(preferred) * off.y) * 0.85f);
            const auto sz = static_cast<float>(static_cast<X87>(oz) * 0.85f);
            anchor = {static_cast<float>(static_cast<X87>(sx) + targetPos.x),
                      static_cast<float>(static_cast<X87>(sy) + targetPos.y),
                      static_cast<float>(static_cast<X87>(sz) + targetPos.z)};
            static_cast<MAAIBrain*>(brain)->m_moveTarget = anchor;
        }
        if (!jump.jump)
            break;
        if (jump.over)
            (void)static_cast<MAMechAIBrain*>(brain)->startJumpJet(
                targetPos - ownPos, static_cast<MAMechAIBrain*>(brain)->m_jumpTime, 0, 0.0f);
        else
            (void)static_cast<MAMechAIBrain*>(brain)->startJumpJet(dir, 1.0f, 0, 0.0f);
        break;
    }
    case Hold:
        static_cast<MAAIBrain*>(brain)->setMoveMode(4, 3);
        static_cast<MAAIBrain*>(brain)->m_moveTarget = ownPos;
        break;
    default:
        break;
    }

    // The Defend leash: keep the goal within the leash radius of the
    // defended entity.
    if (static_cast<MAAIBrain*>(brain)->m_defending) {
        engine::MoeEntity* defended = ai_state::findByUid(owner, static_cast<MAAIBrain*>(brain)->m_defendUid);
        if (defended == nullptr)
            static_cast<MAAIBrain*>(brain)->m_defending = false;
        else if (engine::MoePhysicsBody* db = ai_state::bodyOf(defended))
            anchor = db->state().position;
        const Vec3 goal = static_cast<MAAIBrain*>(brain)->m_moveTarget;
        const X87 dx = static_cast<X87>(goal.x) - anchor.x;
        const X87 dy = static_cast<X87>(goal.y) - anchor.y;
        const X87 dz = static_cast<X87>(goal.z) - anchor.z;
        const float leash = static_cast<MAAIBrain*>(brain)->m_defendRadius;
        if (math::sqrtClamped(static_cast<float>((dx * dx + dz * dz) + dy * dy)) > leash) {
            Ray ray;
            ray.set(anchor, Vec3{static_cast<float>(dx), static_cast<float>(dy), static_cast<float>(dz)});
            static_cast<MAAIBrain*>(brain)->m_moveTarget = ray.pointAt(leash);
        }
    }

    // Locomotion: walk (not run) while evading when "Walk While Evading",
    // never while slow to fire below 56 percent; face the target while
    // strafing, and while approaching within 70; at the fire speed while
    // "Slow To Fire" holds.
    bool run = !asMech(owner)->aiEvasionRun();
    if (asMech(owner)->aiSlowToFire() && asMech(owner)->aiMaxFireSpeed() <= 56.0f)
        run = false;
    static_cast<MAMechAIBrain*>(brain)->m_tactic = mode;
    const float speed = slowToFireHolds ? fireSpeed : 0.0f;
    switch (mode) {
    case Strafe:
    case 6:
        static_cast<MAAIBrain*>(brain)->applyLocomotion(run, true, speed);
        break;
    case Approach:
        static_cast<MAAIBrain*>(brain)->applyLocomotion(
            true, MAWpnGrp::inRange(asCorporal(target), asCorporal(owner), 70.0f, false), speed);
        break;
    default:
        static_cast<MAAIBrain*>(brain)->applyLocomotion(true, false, speed);
        break;
    }
}

} // namespace ma::game
