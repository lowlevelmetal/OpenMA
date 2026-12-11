#include "game/ai/states/G12Pending.h"

#include "core/Pending.h"

namespace ma::game::g12_pending {

// --- G11: MAAIBrain's members ----------------------------------------------------------------------

engine::MoePhysicsBody* MAAIBrain_body(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x24 (body)");
    return nullptr;
}

engine::MoeEntity* MAAIBrain_target(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x88 (target)");
    return nullptr;
}

void MAAIBrain_setTarget(engine::MoeAIBrainRoot* /*brain*/, engine::MoeEntity* /*target*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x88 (set target)");
}

Vec3 MAAIBrain_lastSeen(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x94 (last seen)");
    return Vec3{};
}

void MAAIBrain_setLastSeen(engine::MoeAIBrainRoot* /*brain*/, const Vec3& /*p*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x94 (set last seen)");
}

bool MAAIBrain_defending(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0xa0 (defending)");
    return false;
}

void MAAIBrain_setDefending(engine::MoeAIBrainRoot* /*brain*/, bool /*on*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0xa0 (set defending)");
}

std::uint32_t MAAIBrain_defendUid(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0xa4 (defend UID)");
    return 0;
}

float MAAIBrain_defendRadius(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0xa8 (defend radius)");
    return 0.0f;
}

float MAAIBrain_strafeFlipTime(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0xac (strafe flip time)");
    return 0.0f;
}

void MAAIBrain_setStrafeFlipTime(engine::MoeAIBrainRoot* /*brain*/, float /*t*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0xac (set strafe flip time)");
}

float MAAIBrain_retreatTime(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0xb0 (retreat time)");
    return 0.0f;
}

void MAAIBrain_setRetreatTime(engine::MoeAIBrainRoot* /*brain*/, float /*t*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0xb0 (set retreat time)");
}

float MAAIBrain_nextDefenseTime(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0xb4 (next defense time)");
    return 0.0f;
}

void MAAIBrain_setNextDefenseTime(engine::MoeAIBrainRoot* /*brain*/, float /*t*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0xb4 (set next defense time)");
}

float MAAIBrain_slowSinceTime(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0xb8 (slow since)");
    return 0.0f;
}

void MAAIBrain_setSlowSinceTime(engine::MoeAIBrainRoot* /*brain*/, float /*t*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0xb8 (set slow since)");
}

bool MAAIBrain_wasSlow(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0xbc (was slow)");
    return false;
}

void MAAIBrain_setWasSlow(engine::MoeAIBrainRoot* /*brain*/, bool /*on*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0xbc (set was slow)");
}

float MAAIBrain_attackedTime(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0xd0 (attacked time)");
    return 0.0f;
}

float MAAIBrain_lastHitTime(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0xdc (last hit time)");
    return 0.0f;
}

float MAAIBrain_lastHitDamage(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0xe0 (last hit damage)");
    return 0.0f;
}

bool MAAIBrain_fireCheckFlag(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0xf4 (fire check flag)");
    return false;
}

float MAAIBrain_reactionTime(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0xf8 (reaction time)");
    return 0.0f;
}

void MAAIBrain_setReactionTime(engine::MoeAIBrainRoot* /*brain*/, float /*t*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0xf8 (set reaction time)");
}

bool MAAIBrain_reactionDone(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0xfc (reaction done)");
    return false;
}

void MAAIBrain_setReactionDone(engine::MoeAIBrainRoot* /*brain*/, bool /*on*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0xfc (set reaction done)");
}

std::int32_t MAAIBrain_moveMode(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x100 (move mode)");
    return 0;
}

Vec3 MAAIBrain_moveGoal(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x104 (move goal)");
    return Vec3{};
}

void MAAIBrain_setMoveGoal(engine::MoeAIBrainRoot* /*brain*/, const Vec3& /*p*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x104 (set move goal)");
}

bool MAAIBrain_following(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x110 (following)");
    return false;
}

void MAAIBrain_setFollowing(engine::MoeAIBrainRoot* /*brain*/, bool /*on*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x110 (set following)");
}

std::uint32_t MAAIBrain_followUid(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x114 (follow UID)");
    return 0;
}

float MAAIBrain_followRadius(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x118 (follow radius)");
    return 0.0f;
}

engine::MoeEntity* MAAIBrain_pathDB(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x11c (path database)");
    return nullptr;
}

engine::MoePath* MAAIBrain_path(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x120 (path)");
    return nullptr;
}

void MAAIBrain_setPathGraph(engine::MoeAIBrainRoot* /*brain*/, engine::MoePathGraph* /*graph*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x13c (set path graph)");
}

engine::MoePathNode* MAAIBrain_roadNode(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x14c (road node)");
    return nullptr;
}

void MAAIBrain_setRoadNode(engine::MoeAIBrainRoot* /*brain*/, engine::MoePathNode* /*node*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x14c (set road node)");
}

void MAAIBrain_setRoadNode150(engine::MoeAIBrainRoot* /*brain*/, engine::MoePathNode* /*node*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x150 (set road node copy)");
}

bool MAAIBrain_pathDone(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x158 (path done)");
    return false;
}

engine::MoeEntity* MAAIBrain_group(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x174 (group)");
    return nullptr;
}

void MAAIBrain_setFireState(engine::MoeAIBrainRoot* /*brain*/, std::int32_t /*state*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x180 (set fire state)");
}

// --- G11: MAAIBrain's functions --------------------------------------------------------------------

bool MAAIBrain_setMoveMode(engine::MoeAIBrainRoot* /*brain*/, std::int32_t /*mode*/, std::int32_t /*arg*/) {
    MA_PENDING(0x0018bab0, "MAAIBrain::SetMoveMode");
    return false;
}

void MAAIBrain_applyLocomotion(engine::MoeAIBrainRoot* /*brain*/, bool /*run*/, bool /*face*/, float /*speed*/) {
    MA_PENDING(0x0018bba0, "MAAIBrain::ApplyLocomotion");
}

bool MAAIBrain_fireAtTarget(engine::MoeAIBrainRoot* /*brain*/, const Vec3& /*from*/, const Vec3& /*aim*/, engine::MoeEntity* /*group*/,
                            engine::MoeEntity* /*target*/) {
    MA_PENDING(0x0018b610, "MAAIBrain::FireAtTarget");
    return false;
}

engine::MoeEntity* MAAIBrain_getScriptedAttackTarget(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018b990, "MAAIBrain::GetScriptedAttackTarget");
    return nullptr;
}

engine::MoeEntity* MAAIBrain_selectFirstWeaponGroup(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018a000, "MAAIBrain slot 8 (select the first weapon group)");
    return nullptr;
}

// --- G11: MAMechAIBrain ----------------------------------------------------------------------------

bool MAMechAIBrain_strafeSide(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x00189220, "MAMechAIBrain +0x1a9 (strafe side)");
    return false;
}

void MAMechAIBrain_setStrafeSide(engine::MoeAIBrainRoot* /*brain*/, bool /*on*/) {
    MA_PENDING(0x00189220, "MAMechAIBrain +0x1a9 (set strafe side)");
}

float MAMechAIBrain_pathEndTime(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x00189220, "MAMechAIBrain +0x1b0 (path end time)");
    return 0.0f;
}

void MAMechAIBrain_setPathEndTime(engine::MoeAIBrainRoot* /*brain*/, float /*t*/) {
    MA_PENDING(0x00189220, "MAMechAIBrain +0x1b0 (set path end time)");
}

std::int32_t MAMechAIBrain_attackMode(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x00189220, "MAMechAIBrain +0x1b4 (attack mode)");
    return 0;
}

void MAMechAIBrain_setAttackMode(engine::MoeAIBrainRoot* /*brain*/, std::int32_t /*mode*/) {
    MA_PENDING(0x00189220, "MAMechAIBrain +0x1b4 (set attack mode)");
}

void MAMechAIBrain_setJumpSteerTime(engine::MoeAIBrainRoot* /*brain*/, float /*t*/) {
    MA_PENDING(0x00189220, "MAMechAIBrain +0x1c8 (set jump steer time)");
}

float MAMechAIBrain_lastDodgeTime(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x00189220, "MAMechAIBrain +0x1dc (last dodge)");
    return 0.0f;
}

void MAMechAIBrain_setLastDodgeTime(engine::MoeAIBrainRoot* /*brain*/, float /*t*/) {
    MA_PENDING(0x00189220, "MAMechAIBrain +0x1dc (set last dodge)");
}

float MAMechAIBrain_dodgeRetryTime(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x00189220, "MAMechAIBrain +0x1e0 (dodge retry)");
    return 0.0f;
}

void MAMechAIBrain_setDodgeRetryTime(engine::MoeAIBrainRoot* /*brain*/, float /*t*/) {
    MA_PENDING(0x00189220, "MAMechAIBrain +0x1e0 (set dodge retry)");
}

float MAMechAIBrain_lastJumpOverTime(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x00189220, "MAMechAIBrain +0x1e4 (last jump over)");
    return 0.0f;
}

void MAMechAIBrain_setLastJumpOverTime(engine::MoeAIBrainRoot* /*brain*/, float /*t*/) {
    MA_PENDING(0x00189220, "MAMechAIBrain +0x1e4 (set last jump over)");
}

float MAMechAIBrain_jumpOverRetryTime(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x00189220, "MAMechAIBrain +0x1e8 (jump over retry)");
    return 0.0f;
}

void MAMechAIBrain_setJumpOverRetryTime(engine::MoeAIBrainRoot* /*brain*/, float /*t*/) {
    MA_PENDING(0x00189220, "MAMechAIBrain +0x1e8 (set jump over retry)");
}

float MAMechAIBrain_jumpOverArg(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x00189220, "MAMechAIBrain +0x1ec (jump over argument)");
    return 0.0f;
}

void MAMechAIBrain_startJumpJet(engine::MoeAIBrainRoot* /*brain*/, const Vec3& /*direction*/, float /*a*/, float /*b*/,
                                float /*c*/) {
    MA_PENDING(0x001898c0, "MAMechAIBrain::StartJumpJet");
}

bool MAMechAIBrain_canJumpOver(engine::MoeAIBrainRoot* /*brain*/, engine::MoeEntity* /*target*/) {
    MA_PENDING(0x00189b80, "MAMechAIBrain::CanJumpOver");
    return false;
}

// --- G11: MAPersonAIBrain --------------------------------------------------------------------------

void MAPersonAIBrain_setFired(engine::MoeAIBrainRoot* /*brain*/, bool /*on*/) {
    MA_PENDING(0x0018c4e0, "MAPersonAIBrain +0x194 (set fired)");
}

Vec3 MAPersonAIBrain_fleeFrom(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018c4e0, "MAPersonAIBrain +0x198 (flee from)");
    return Vec3{};
}

void MAPersonAIBrain_setFleeFrom(engine::MoeAIBrainRoot* /*brain*/, const Vec3& /*p*/) {
    MA_PENDING(0x0018c4e0, "MAPersonAIBrain +0x198 (set flee from)");
}

engine::MoeEntity* MAPersonAIBrain_threat(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018c4e0, "MAPersonAIBrain +0x1a4 (threat)");
    return nullptr;
}

std::uint32_t MAPersonAIBrain_fleeUntilMs(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018c4e0, "MAPersonAIBrain +0x1a8 (flee until)");
    return 0;
}

void MAPersonAIBrain_setFleeUntilMs(engine::MoeAIBrainRoot* /*brain*/, std::uint32_t /*ms*/) {
    MA_PENDING(0x0018c4e0, "MAPersonAIBrain +0x1a8 (set flee until)");
}

float MAPersonAIBrain_nextShotTime(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018c4e0, "MAPersonAIBrain +0x1ac (next shot time)");
    return 0.0f;
}

void MAPersonAIBrain_setNextShotTime(engine::MoeAIBrainRoot* /*brain*/, float /*t*/) {
    MA_PENDING(0x0018c4e0, "MAPersonAIBrain +0x1ac (set next shot time)");
}

std::int32_t MAPersonAIBrain_spread(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018c4e0, "MAPersonAIBrain +0x1b0 (spread)");
    return 0;
}

void MAPersonAIBrain_setSpread(engine::MoeAIBrainRoot* /*brain*/, std::int32_t /*n*/) {
    MA_PENDING(0x0018c4e0, "MAPersonAIBrain +0x1b0 (set spread)");
}

float MAPersonAIBrain_startHeading(engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x0018c4e0, "MAPersonAIBrain +0x1b4 (start heading)");
    return 0.0f;
}

void MAPersonAIBrain_setStartHeading(engine::MoeAIBrainRoot* /*brain*/, float /*heading*/) {
    MA_PENDING(0x0018c4e0, "MAPersonAIBrain +0x1b4 (set start heading)");
}

// --- G11: MAPathDB ---------------------------------------------------------------------------------

engine::MoePathGraph* MAPathDB_getGraph(engine::MoeEntity* /*pathDB*/, std::int32_t /*index*/) {
    MA_PENDING(0x00132be0, "MAPathDB::GetGraph");
    return nullptr;
}

// --- G13: MAAIGroup --------------------------------------------------------------------------------

engine::MoeEntity* MAAIGroup_activeBehavior(engine::MoeEntity* /*group*/) {
    MA_PENDING(0x00126980, "MAAIGroup +0x9c (active behaviour)");
    return nullptr;
}

// --- G05: MAMech -----------------------------------------------------------------------------------

engine::MoePhysicsBody* MAMech_torsoBody(engine::MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x23c (torso body)");
    return nullptr;
}

engine::SceneNode* MAMech_torsoNode(engine::MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x4b0 (torso node)");
    return nullptr;
}

std::int32_t MAMech_state(engine::MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x4bc (state)");
    return 0;
}

float MAMech_jumpFuel(engine::MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x50c (jump fuel)");
    return 0.0f;
}

void MAMech_refillJumpFuel(engine::MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x50c = +0x514 (refill jump fuel)");
}

void MAMech_clear524(engine::MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x524 (clear)");
}

float MAMech_jumpEvadeChance(engine::MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x570 (JumpJet Evade Chance)");
    return 0.0f;
}

float MAMech_minJumpWait(engine::MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x574 (Min JumpJet Wait)");
    return 0.0f;
}

float MAMech_minJumpDamage(engine::MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x578 (Min JumpJet Damage)");
    return 0.0f;
}

float MAMech_jumpOverChance(engine::MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x57c (JumpJet Over Chance)");
    return 0.0f;
}

float MAMech_minJumpOverWait(engine::MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x580 (Min JumpJet Over Wait)");
    return 0.0f;
}

bool MAMech_slowToFire(engine::MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x790 (Slow To Fire)");
    return false;
}

float MAMech_maxFireSpeed(engine::MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x794 (Max Fire Speed)");
    return 0.0f;
}

float MAMech_minTimeAtFireSpeed(engine::MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x798 (Min Time At Fire Speed)");
    return 0.0f;
}

float MAMech_evasionArc(engine::MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x79c (Evasion Arc)");
    return 0.0f;
}

bool MAMech_evadeOnlyWhenShot(engine::MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x7a0 (Evade Only When Shot)");
    return false;
}

bool MAMech_walkWhileEvading(engine::MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x7a1 (Walk While Evading)");
    return false;
}

bool MAMech_slot57(engine::MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech slot 57 (+0xe4)");
    return false;
}

bool MAMech_slot58(engine::MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech slot 58 (+0xe8)");
    return false;
}

// --- G10: MAFlyer, MAPerson ------------------------------------------------------------------------

bool MAFlyer_isHelicopter(engine::MoeEntity* /*flyer*/) {
    MA_PENDING(0x001115f0, "MAFlyer +0x3ac (Is Helicopter)");
    return false;
}

bool MAFlyer_isPlane(engine::MoeEntity* /*flyer*/) {
    MA_PENDING(0x001115f0, "MAFlyer +0x3cd (Is Plane)");
    return false;
}

X87 MAPerson_animationProgress(engine::MoeEntity* /*person*/, std::int32_t /*index*/) {
    MA_PENDING(0x00110cd0, "MAPerson::AnimationProgress");
    return 0.0;
}

float MAPerson_engageArc(engine::MoeEntity* /*person*/) {
    MA_PENDING(0x00110640, "MAPerson +0x3f8 (Engagement Arc)");
    return 0.0f;
}

float MAPerson_pitchLimit(engine::MoeEntity* /*person*/) {
    MA_PENDING(0x00110640, "MAPerson +0x3fc (Pitch Limit)");
    return 0.0f;
}

// --- G17: the terrain ------------------------------------------------------------------------------

X87 MATerrain_getHeight(const Vec3& /*pos*/) {
    MA_PENDING(0x000de590, "MATerrain::GetHeight");
    return 0.0;
}

// --- G08: the weapons ------------------------------------------------------------------------------

engine::MoeEntity* MAWeaponLoadout_selectedGroup(engine::MoeEntity* /*loadout*/) {
    MA_PENDING(0x000c50b0, "MAWeaponLoadout +0x98 (selected group)");
    return nullptr;
}

void MAWeaponLoadout_fireClass(engine::MoeEntity* /*loadout*/, const Vec3& /*aim*/, std::int32_t /*cls*/,
                               std::int32_t /*a*/, engine::MoeEntity* /*target*/, std::int32_t /*b*/, float /*scale*/,
                               bool /*c*/) {
    MA_PENDING(0x000c65a0, "MAWeaponLoadout::FireClass");
}

bool MABarrel_canFire(engine::MoeEntity* /*barrel*/, bool /*a*/, bool /*b*/) {
    MA_PENDING(0x0010a330, "MABarrel::CanFire");
    return false;
}

float MABarrel_range(engine::MoeEntity* /*barrel*/) {
    MA_PENDING(0x0010bde0, "MABarrel +0xf8 (range)");
    return 0.0f;
}

// --- G43: the weapon groups and the AI's geometric helpers -----------------------------------------

engine::MoeEntity* MAWpnGrp_getBarrel(engine::MoeEntity* /*group*/) {
    MA_PENDING(0x00113630, "MAWpnGrp::GetBarrel");
    return nullptr;
}

engine::SceneNode* MAWpnGrp_getMuzzleNode(engine::MoeEntity* /*group*/) {
    MA_PENDING(0x00113770, "MAWpnGrp::GetMuzzleNode");
    return nullptr;
}

std::int32_t MAWpnGrp_fireClass(engine::MoeEntity* /*group*/) {
    MA_PENDING(0x001132f0, "MAWpnGrp +0xa8 (fire class)");
    return 0;
}

X87 AI_angleDifference(float /*a*/, float /*b*/) {
    MA_PENDING(0x00114070, "AngleDifference");
    return 0.0;
}

X87 AI_headingOf(const Vec3& /*dir*/) {
    MA_PENDING(0x00114100, "HeadingOf");
    return 0.0;
}

bool AI_withinRange(engine::MoeEntity* /*a*/, engine::MoeEntity* /*b*/, float /*radius*/, bool /*flat*/) {
    MA_PENDING(0x00114310, "WithinRange");
    return false;
}

bool AI_canEvadeMech(engine::MoeEntity* /*unit*/, engine::MoeEntity* /*target*/, float /*arc*/) {
    MA_PENDING(0x001144d0, "CanEvadeMech");
    return false;
}

bool AI_canEvadeTank(engine::MoeEntity* /*unit*/, engine::MoeEntity* /*target*/, float /*arc*/) {
    MA_PENDING(0x00114600, "CanEvadeTank");
    return false;
}

bool MAWpnGrp_evaluateTarget(engine::MoeEntity* /*owner*/, Vec3 /*dir*/, SweepHit& /*out*/) {
    MA_PENDING(0x00114730, "MAWpnGrp::EvaluateTarget");
    return false;
}

bool MAWpnGrp_hasLineOfFire(const Vec3& /*from*/, const Vec3& /*to*/, engine::MoeEntity* /*owner*/,
                            engine::MoeEntity* /*target*/, std::int32_t /*mode*/) {
    MA_PENDING(0x00114b40, "MAWpnGrp::HasLineOfFire");
    return false;
}

bool MAWpnGrp_isTargetCloaked(engine::MoeEntity* /*owner*/, engine::MoeEntity* /*target*/, bool /*engaged*/) {
    MA_PENDING(0x00115200, "MAWpnGrp::IsTargetCloaked");
    return false;
}

Vec3 AI_toNodeFrame(const Vec3& dir, engine::SceneNode* /*node*/) {
    MA_PENDING(0x00115270, "ToNodeFrame");
    return dir;
}

bool MAWpnGrp_selectTarget(engine::MoeEntity* /*owner*/, Vec3 /*probe*/, SweepHit& /*out*/, float /*radius*/,
                           bool /*flag*/) {
    MA_PENDING(0x00115300, "MAWpnGrp::SelectTarget");
    return false;
}

bool MAWpnGrp_applyInaccuracy(engine::MoeAIBrainRoot* /*brain*/, FreeSpaceProbe& /*probe*/, Vec3& /*dir*/,
                              SweepHit& /*out*/) {
    MA_PENDING(0x00115ac0, "MAWpnGrp::ApplyInaccuracy");
    return false;
}

// --- G42: the shared state slots -------------------------------------------------------------------

bool MAPatrolStateCommon_canRun(engine::MoeAIState* /*state*/, engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x001a1460, "MAPatrolStateCommon::CanRun");
    return false;
}

void MADefendStateCommon_onEnter(engine::MoeAIState* /*state*/, engine::MoeAIStateMachine* /*machine*/,
                                 engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x001a61a0, "MADefendStateCommon::OnEnter");
}

bool MADefendStateCommon_canRun(engine::MoeAIState* /*state*/, engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x001a6290, "MADefendStateCommon::CanRun");
    return false;
}

void MAFollowStateCommon_onEnter(engine::MoeAIState* /*state*/, engine::MoeAIStateMachine* /*machine*/,
                                 engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x001a6310, "MAFollowStateCommon::OnEnter");
}

void MAFollowStateCommon_onExit(engine::MoeAIState* /*state*/, engine::MoeAIStateMachine* /*machine*/,
                                engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x001a15f0, "MAFollowStateCommon::OnExit");
}

bool MAFollowStateCommon_canRun(engine::MoeAIState* /*state*/, engine::MoeAIBrainRoot* /*brain*/) {
    MA_PENDING(0x001a63a0, "MAFollowStateCommon::CanRun");
    return false;
}

} // namespace ma::game::g12_pending
