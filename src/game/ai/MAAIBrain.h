#pragma once

// MAAIBrain, the brain of an AI unit (vtable 0x003117a0, 14 slots, 0x194
// bytes; unit G11, local/re/maps/ai.md 2.1-2.6, vtables.md 7.7): E17's
// MoeAIBrainRoot with what every unit kind shares. Each unit (an MAMover)
// owns one of the six subclasses (MAMech embeds an MAMechAIBrain at +0x5a0,
// the MAFlyer family and the others make theirs) and calls its Update (slot
// 6) from its own Update.
//
// A brain runs its state machine (the states of units G12 and G42) when the
// game state's AI throttle lets it (MAGameState::ShouldUpdateAI) and it is
// awake: forced awake by the script or the unit's "AI Enabled", or woken by
// damage, by a hit in the last second, by a loud impact (the game state's
// +0x9f0, which the projectiles set) or a target within 60. The states move
// the unit through MoveTo (slot 13) and the locomotion modes (+0x100), and
// shoot through FireAtTarget, which applies the unit's accuracy settings
// (ComputeAimPoint) and the burst cadence (AllowFire). The target is chosen
// each refresh (slot 11) by an integer score.
//
// The states read and write the brain's fields directly in the original;
// they are public here for the same reason. Offsets are the original's.
// Parity record: docs/parity/G11-ai-brains.md.

#include "core/Math.h"
#include "engine/ai/MoeAIStateMachine.h"
#include "engine/ai/MoePath.h"
#include "game/ai/states/AISteering.h"

#include <cstdint>
#include <vector>

namespace ma::engine {
class MoeEntity;
class MoePathNode;
class MoePhysicsBody;
} // namespace ma::engine

namespace ma::game {

class MAMover;
class MAPathDB;

// The locomotion modes (+0x100) SetMoveMode switches between and
// ApplyLocomotion runs (meanings from the code; names are OpenMA's).
namespace move_mode {
inline constexpr std::int32_t RoadPath = 0;   // follow the road graph's links (AdvancePath)
inline constexpr std::int32_t PathNodes = 1;  // follow the computed path (MoePath)
inline constexpr std::int32_t Waypoints = 2;  // follow the waypoint group
inline constexpr std::int32_t RoadNode = 3;   // go to the nearest road node
inline constexpr std::int32_t Point = 4;      // go to the move target
inline constexpr std::int32_t FlyerPoint = 5; // a flyer holds or goes to the move target
inline constexpr std::int32_t Point6 = 6;     // go to the move target and stop there
inline constexpr std::int32_t Halted = 7;     // nothing to do
} // namespace move_mode

// The scripted-attack modes of MAAttack's "Player Priority" (+0xa4).
namespace player_priority {
inline constexpr std::int32_t None = 0;
inline constexpr std::int32_t Timeout = 1;    // the player until "Player Timeout" after the last hit
inline constexpr std::int32_t Engagement = 2; // the player while inside the Engagement Radius
} // namespace player_priority

class MAAIBrain : public engine::MoeAIBrainRoot {
public:
    // MA 0x0018a230 MAAIBrain::MAAIBrain: the machine's, then the members as
    // declared (the steering helper constructed, MA 0x0019e450; the path,
    // MA 0x0021b2d0).
    MAAIBrain();
    // slot 0: MA 0x0018a400 MAAIBrain::ScalarDeletingDtor, MA 0x00189f30
    // MAAIBrain::~MAAIBrain (the path freed, the helper's no-op destructor,
    // then the machine's).
    ~MAAIBrain() override;

    // slots 1-4: the machine's (E17).
    // slot 5 (+0x14) MA 0x00189fa0 MAAIBrain::Attach(unit): the machine's
    // (the owner kept), the unit's body, the steering helper bound (MA
    // 0x0019eb20), and the unit's first MAAIGroup child as the group (+0x174).
    bool attach(engine::MoeEntity* owner) override;
    // slot 6 (+0x18) MA 0x0018bc90 MAAIBrain::Update, the unit's per-frame
    // call: see the definition.
    void update() override;
    // slot 7 (+0x1c) MA 0x0018a420 (named maybe_MAAIBrain::Refresh): the
    // path database cached, the target chosen (slot 11), the game time (ms)
    // noted and the target's UID kept.
    void refresh() override;
    // slot 8 (+0x20) MA 0x0018a000 (unnamed; OpenMA: SelectWeaponGroup): the
    // loadout's first group selected (when it has groups); answers the
    // selected group (null without a loadout).
    virtual engine::MoeEntity* selectWeaponGroup();
    // slot 9 (+0x24) MA 0x0018b280 (named maybe_MAAIBrain::ProbeAhead)(moving):
    // a probe along the body's heading as long as the stretch it covers until
    // the next update; whatever blocks it stops the body (made kinematic, no
    // turn radius) and is kept as the blocker (+0x170).
    virtual void probeAhead(bool moving);
    // slot 10 (+0x28) MA 0x00105c20 (an ICF "return 0"): the turret's aim
    // state (MATurretAIBrain, MA 0x00190620); 0 for the others.
    virtual std::int32_t aimState() { return 0; }
    // slot 11 (+0x2c) MA 0x0018c1b0 MAAIBrain::ChooseTarget
    virtual engine::MoeEntity* chooseTarget();
    // slot 12 (+0x30) MA 0x0018a910 (unnamed; OpenMA: DriveClear): what
    // Update does while the unit's corporal flags 0x20000 and 0x40000 are
    // both set (it passes through an entity until they are apart; inferred:
    // a unit leaving its carrier): a ground unit drives at full throttle, a
    // flyer with a speed cap climbs at 10, then a probe (slot 9) without
    // the moving test.
    virtual void driveClear();
    // slot 13 (+0x34) MA 0x0018a8f0 (named maybe_MAAIBrain::ClearMoveRequest;
    // OpenMA: MoveTo)(point, run, face, speed, jump): steers the unit to the
    // point and answers whether it arrived. The base clears the body's turn
    // radius and answers true; every unit kind but the turret overrides it.
    virtual bool moveTo(const Vec3& point, bool run, bool face, float speed, bool jump);

    // --- non-virtual -------------------------------------------------------------
    // MA 0x0018a040 MAAIBrain::FindWaypoint: the waypoint group under the AI
    // group's active event (or under the unit), its first waypoint and speed
    // when it is a new group; without one the route is cleared. Answers
    // whether there is a group.
    bool findWaypoint();
    // MA 0x0018a130 (unnamed; OpenMA: IsFastWeapon)(group): the group's
    // barrel refires in less than 500 ms.
    static bool isFastWeapon(engine::MoeEntity* group);
    // MA 0x0018a150 (named maybe_MAAIBrain::GetWeaponChargeState; OpenMA:
    // ChargeState)(group): 0 starting a charge, 1 charging, 2 charged, 3 no
    // charge weapon (see the definition).
    std::int32_t chargeState(engine::MoeEntity* group);
    // MA 0x0018a460 (named maybe_MAAIBrain::PathToRoadNode50) and MA
    // 0x0018a570 (named maybe_MAAIBrain::PathToRoadNode100): the road map's
    // node nearest the body within 50 (mode RoadPath) or 100 (mode
    // RoadNode) becomes the target node and the move target, with the
    // helper's mode 2 or 0. False without one.
    bool startRoadPath();
    bool startRoadNode();
    // MA 0x0018a500 (named maybe_MAAIBrain::StartWaypointRoute): the current
    // waypoint (FindWaypoint) as the move target, the helper's mode 2, the
    // route started and the body's position as the last waypoint.
    bool startWaypointRoute();
    // MA 0x0018a610 (named maybe_MAAIBrain::StopIfFlyer): for a flyer
    // (exactly), the throttle 0, the helper's mode 0 and the body's
    // position as the move target. False for any other unit.
    bool stopIfFlyer();
    // MA 0x0018a660 (named maybe_MAAIBrain::HaltFlyer): the throttle 0; a
    // flyer (exactly) also loses its free velocity. True.
    bool halt();
    // MA 0x0018a6d0 MAAIBrain::AdvancePath(run, face, speed): toward the
    // target node; on arrival the linked node most nearly along the velocity
    // (not back to the previous one) is next, or the throttle drops.
    void advancePath(bool run, bool face, float speed);
    // MA 0x0018a9a0 MAAIBrain::ComputeAimPoint(target, from, at, airMiss):
    // the point to shoot at for the unit's accuracy (ai.md 2.3).
    Vec3 computeAimPoint(engine::MoeEntity* target, const Vec3& from, const Vec3& at, bool airMiss);
    // MA 0x0018ac50 MAAIBrain::NotifyAttacker(uid): damage taken from `uid`.
    void notifyAttacker(std::uint32_t attackerUid);
    // MA 0x0018acf0 MAAIBrain::OnProjectileHit(projectile)
    void onProjectileHit(engine::MoeEntity* projectile);
    // MA 0x0018ae20 MAAIBrain::IsAwake
    bool isAwake();
    // MA 0x0018af20 (named maybe_MAAIBrain::ResolveAttackEntity)(attack): the
    // corporal an MAAttack behaviour names (its entity, or the set member
    // nearest after a random +-150), remembered across calls.
    engine::MoeEntity* resolveAttackEntity(engine::MoeEntity* attack);
    // MA 0x0018b100 MAAIBrain::AllowFire(group): the burst cadence of Fire
    // Time and Fire Delay.
    bool allowFire(engine::MoeEntity* group);
    // MA 0x0018b4e0 (unnamed; OpenMA: StartPathNodes): the computed path's
    // current node as the target node and move target, the helper's mode 2.
    bool startPathNodes();
    // MA 0x0018b610 MAAIBrain::FireAtTarget(from, at, group, target)
    bool fireAtTarget(const Vec3& from, const Vec3& at, engine::MoeEntity* group, engine::MoeEntity* target);
    // MA 0x0018b7f0 (unnamed; OpenMA: FireDirect)(from, at, group, target):
    // FireAtTarget for a group with its direct flag (+0xb8), else a shot
    // straight at the point without the accuracy rules.
    bool fireDirect(const Vec3& from, const Vec3& at, engine::MoeEntity* group, engine::MoeEntity* target);
    // MA 0x0018b990 MAAIBrain::GetScriptedAttackTarget
    engine::MoeEntity* scriptedAttackTarget();
    // MA 0x0018bab0 (named maybe_MAAIBrain::SetMoveMode)(mode, nodeType)
    bool setMoveMode(std::int32_t mode, std::int32_t nodeType);
    // MA 0x0018bba0 (named maybe_MAAIBrain::ApplyLocomotion)(run, face,
    // speed): one step of the current mode.
    void applyLocomotion(bool run, bool face, float speed);
    // MA 0x0018bc20 (named maybe_MAAIBrain::OnGroupChanged): the AI group's
    // new behaviour taken up (its state forced by the behaviour's class id).
    void onGroupChanged();
    // MA 0x0018c0d0 MAAIBrain::GatherTargets(out) and MA 0x0018bf60 (named
    // maybe_MAAIBrain::GatherTargetsWorld)(out): the candidate targets (the
    // vector's push_back, MA 0x0018bf20, is std::vector's).
    void gatherTargets(std::vector<engine::MoeEntity*>& out);
    void gatherTargetsWorld(std::vector<engine::MoeEntity*>& out);

    // The unit (MAAIBrain's owner is always an MAMover; null before Attach).
    MAMover* mover() const { return m_unit; }
    engine::MoePhysicsBody* body() const { return m_body; }

    // --- fields (offsets of the original) -----------------------------------------------
    engine::MoePhysicsBody* m_body = nullptr; // +0x24 the unit's body
    std::uint32_t m_refreshTimeMs = 0;        // +0x28 the game time (ms) of the last refresh
    AISteering m_steering;                    // +0x2c the steering helper (0x58 bytes, unit G12)
    bool m_awake = true;                      // +0x84 awake (sticky; the unit's AI Enabled sets it)
    engine::MoeEntity* m_target = nullptr;    // +0x88
    std::uint32_t m_targetUid = 0;            // +0x8c
    bool m_attacked = false;                  // +0x90 damaged since the last IsAwake
    Vec3 m_lastSeen;                // +0x94 where the target or the followed unit was last seen (the states')
    bool m_defending = false;       // +0xa0 a Defend behaviour applies (the states'; ai.md 2.3)
    std::uint32_t m_defendUid = 0;  // +0xa4 the entity defended (the states')
    float m_defendRadius = 0.0f;    // +0xa8 the leash around it
    float m_strafeFlipTime = 0.0f;  // +0xac the 'Mech attack's strafe flip, game seconds
    float m_retreatTime = 0.0f;     // +0xb0 its retreat, game seconds
    float m_nextDefenseTime = 0.0f; // +0xb4 when the defensive device may next be used
    float m_slowSinceTime = 0.0f;   // +0xb8 when the unit last came down to firing speed
    bool m_wasSlow = false;         // +0xbc at or below firing speed (the states')
    std::uint32_t m_attackBehaviourUid = 0; // +0xc0 the MAAttack behaviour last resolved
    std::uint32_t m_attackTargetUid = 0;    // +0xc4 its resolved target
    std::uint32_t m_lastAttackerUid = 0;    // +0xc8
    std::uint32_t m_prevAttackerUid = 0;    // +0xcc
    float m_lastAttackTime = 0.0f;          // +0xd0 game seconds
    float m_prevAttackTime = 0.0f;          // +0xd4
    std::uint32_t m_hitAttackerUid = 0; // +0xd8 the last projectile's attacker (not set by the constructor)
    float m_hitTime = 0.0f;             // +0xdc (not set by the constructor)
    float m_hitDamage = 0.0f;           // +0xe0
    float m_burstStart = 0.0f;          // +0xe4
    float m_fireWindowEnd = 0.0f;       // +0xe8
    float m_burstLength = 0.0f;         // +0xec
    float m_chargeThreshold = 0.0f;     // +0xf0 the charge a charged shot waits for
    bool m_charging = false;            // +0xf4
    float m_reactionTime = 0.0f;   // +0xf8 the first shot's earliest time, seconds (0: not set; the states')
    bool m_reactionDone = false;   // +0xfc the first-shot delay is over (the states')
    std::int32_t m_moveMode = 0;   // +0x100 (move_mode)
    Vec3 m_moveTarget;             // +0x104
    bool m_following = false;      // +0x110 a Follow behaviour applies (the states'; ai.md 2.3)
    std::uint32_t m_followUid = 0; // +0x114 the entity followed (the states')
    float m_followRadius = 0.0f;   // +0x118
    MAPathDB* m_pathDb = nullptr;  // +0x11c
    engine::MoePath m_path;        // +0x120 (0x20 bytes)
    engine::MoeEntity* m_waypoint = nullptr;       // +0x140 the current MAWaypoint
    engine::MoeEntity* m_waypointGroup = nullptr;  // +0x144 its MAWaypointGroup
    bool m_routeStarted = true;                    // +0x148
    engine::MoePathNode* m_previousNode = nullptr; // +0x14c
    engine::MoePathNode* m_pathNode = nullptr;     // +0x150 the node steered to
    std::int32_t m_nodeType = 3;                   // +0x154 the node type FindNearestNode wants
    bool m_pathDone = false;                       // +0x158 (not set by the constructor)
    float m_waypointSpeed = 0.0f;                  // +0x15c
    float m_pauseEnd = 0.0f;                       // +0x160 game seconds
    Vec3 m_lastWaypoint;                           // +0x164 (the mech's jump reference too)
    engine::MoeEntity* m_blocker = nullptr;        // +0x170 what the last probe met
    engine::MoeEntity* m_group = nullptr;          // +0x174 the unit's MAAIGroup
    float m_updateInterval = 0.2f;                 // +0x178 (MAGameState's AI throttle)
    float m_nextUpdate = 0.0f;                     // +0x17c
    std::int32_t m_scheduleMode = 2;               // +0x180
    bool m_byte184 = false;                        // +0x184 (no reader in this unit)
    float m_radius = 0.0f;                         // +0x188 the unit's engagement radius (subclasses' Attach)
    float m_shotCount = 0.0f;                      // +0x18c consecutive shots
    float m_lastShotTime = 0.0f;                   // +0x190

protected:
    // Refresh's body (MA 0x0018a420 and its copy MA 0x00190e80).
    void refreshTarget();

    // OpenMA: the owner (+0x20) as an MAMover, kept by Attach.
    MAMover* m_unit = nullptr;
};

} // namespace ma::game
