// MAMech (unit G05): the frame (Update), the jump jets and air control, the
// throttle and the turn, the torso, heat, the terrain zones, the model sync,
// the stomp and the building check, the sun-shadow dimming.
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/fx/FxSceneNode.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoeImpactInfo.h"
#include "engine/physics/MoePhysics.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/render/VectorOps.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "game/ai/MAAIBrain.h"
#include "game/mech/MAMech.h"
#include "game/mech/MAMessages.h"
#include "game/mech/MAPhysicsBody.h"
#include "game/mech/MechArmor.h"
#include "game/mission/MPGameType.h"
#include "game/player/GameOptions.h"
#include "game/player/PlayerAccess.h"
#include "game/units/MATank.h"
#include "game/weapons/MAWeaponLoadout.h"
#include "game/world/Game.h"
#include "game/world/World.h"
#include "game/world/environment/MAEnvironment.h"
#include "game/world/sky/PlacedLights.h"
#include "game/world/terrain/MATerrainInfo.h"
#include "input/InputLayer.h"

#include <bit>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::SceneNode;
namespace {

double gameTime() {
    return engine::gameTimer().gameTime(); // 0x00364610
}

double frameDt() {
    return engine::gameTimer().frameDt(); // 0x00364600
}

std::uint32_t gameTimeMs() {
    return engine::gameTimer().gameTimeMs(); // 0x00364608
}

std::uint32_t frameDtMs() {
    return engine::gameTimer().frameDtMs(); // 0x003645f8
}

// MA 0x002ea128: degrees to radians as the float the code multiplies by.
constexpr float kDegToRad = 0.017453292f;
// MA 0x002e95d0: the fraction-to-percent scale.
constexpr float kPercent = 100.0f;
// MA 0x002fca20: the throttle percentage from which the mech runs.
constexpr float kRunPercent = 70.0f;
// MA 0x002eba2c: the fuel (seconds) the jets need to thrust and to show.
constexpr float kMinFuel = 0.25f;
// MA 0x002eba28: the squared free speed below which lift-off takes the
// drive's velocity.
constexpr float kStillSq = 0.0002f;
// MA 0x002e9550: the jets' vertical speed cap.
constexpr float kMaxJetSpeed = 30.0f;
// MA 0x002e8dc0: 1.0.
constexpr float kOne = 1.0f;
// MA 0x002e9de8: the height above the ground from which a jump counts.
constexpr float kJumpHeight = 5.0f;
// MA 0x002fd040: the torso's extra turn rate while aiming (doubled when the
// legs follow).
constexpr float kTorsoAimRate = 720.0f;
// MA 0x002e8dc4: -1.0.
constexpr float kMinusOne = -1.0f;
// MA 0x002e8678, 0x002fd514, 0x002fd044: the steam's threshold (10 % of the
// maximum), its scale and the heat cap (120 %).
constexpr float kTenth = 0.1f;
constexpr float kSteamScale = 200.0f;
constexpr float kHeatCap = 1.2f;
// MA 0x0034c568, 0x0034c56c: the heat percentage above which the cloak's
// floor rises, and the rise per unit.
constexpr float kCloakHeatThreshold = 0.75f;
constexpr float kCloakHeatScale = 1.0f;
// MA 0x002f5c84: percent to fraction.
constexpr float kHundredth = 0.01f;
// MA 0x002e854c: the jump simulation's step (s); MA 0x002e9aa8 its steps
// per second.
constexpr float kJumpStep = 0.05f;
constexpr float kJumpStepsPerSecond = 20.0f;
// MA 0x002fd538 and 0x002e8548, ComputeStompDamage's constants: -5.0 (the
// falling speed) and 10.0 (damage per unit of mass).
constexpr float kStompSpeed = -5.0f;
constexpr float kStompPerMass = 10.0f;
// MA 0x002fc334: the share of the speed cap above which a walking mech
// damages a building it touches.
constexpr float kBuildingSpeedShare = 0.9f;
// MA 0x002e9e64, 0x002fcba8: the building hit's size from the shield radius.
constexpr float kHalf = 0.5f;
constexpr float kBuildingWidth = 0.8f;
// 0x3951b717: the tolerance the model sync compares positions with.
const float kSyncTolerance = std::bit_cast<float>(0x3951b717u);
// MA 0x0034c338 and 0x0034c339: the sun-shadow dimming and heat, both on
// in retail (static bytes nothing writes).
constexpr bool kSunShadowEnabled = true;
constexpr bool kHeatEnabled = true;

bool isPlayerExactly(const MoeEntity* e) {
    return e != nullptr && e->isExactly(classId("MAPlayer"));
}

void startRumble(std::int32_t port, int motor, float strength, std::uint32_t durationMs) {
    if (input::InputLayer* input = World::inputLayer()) // OpenMA: no input layer in tests
        input->rumble().start(port, motor, strength, durationMs, false, gameTimeMs());
}

} // namespace

// --- the frame ----------------------------------------------------------------------------

// MA 0x000f3990 MAMech::Update (gameobj.md 6.1): the brain while the mech is
// up; the jets, the terrain zone, heat, the resource zone; the torso's aim
// and step; MAMover's update (which steps the body); the animation state;
// the getting up; the death wait; the post-fall destruction; the sun-shadow
// dimming; the foot effects running out; the hit box.
void MAMech::update(std::uint32_t dtMs) {
    if (m_body == nullptr) { // OpenMA: not activated (the original's mechs always have a body here)
        MAMover::update(dtMs);
        return;
    }
    if (!m_falling && !m_gettingUpAnim && !m_gettingUp) {
        m_brain->update(); // the brain's slot 6, MA 0x0018bc90
        if (m_notifyGroupPending) {
            notifyWeaponGroupSelected(); // MA 0x000e7d80
            m_notifyGroupPending = false;
        }
    } else {
        m_notifyGroupPending = true;
    }
    updateJumpJets();
    updateTerrainZone(m_body->state().position);
    updateHeat();
    updateResourceZone(); // MA 0x000e7930
    if (m_torsoNode != nullptr) {
        if (m_torsoAimPending)
            updateTorso();
        m_torsoBody.step(dtMs); // MA 0x00219d60
    }
    MAMover::update(dtMs); // MA 0x00107410
    updateAnimationState();
    if (m_falling)
        tryGetUp();
    if (m_deathWaitActive) {
        // The first MAPlayer above the mech; a local one's pad stops rumbling.
        MoeEntity* player = parent();
        while (player != nullptr) {
            if (player->isKindOf(classId("MAPlayer"))) {
                if (player_access::isLocal(player))
                    if (input::InputLayer* input = World::inputLayer())
                        input->rumble().stopPort(player_access::port(player)); // MA 0x0001c8d0
                break;
            }
            player = player->parent();
        }
        if (static_cast<double>(m_deathWaitEnd) < gameTime()) {
            if (!GameOptions::get().isMultiplayer()) {
                if (player != nullptr)
                    Game::requestRespawn(player_access::index(player), nullptr); // MA 0x000ccaa0
            } else {
                World& world = World::get();
                const std::uint32_t mission = GameOptions::levelMissionType(); // MA 0x000e5260
                if (player != nullptr) {
                    std::uint32_t vehicle = player_access::loadoutTemplate(player);    // +0x194
                    if (!mp_game_type::hasRespawn(static_cast<std::int32_t>(mission))) // MA 0x000fe1f0
                        vehicle = specialMechTemplate();
                    if (world.netIsHost()) {
                        const std::uint32_t spawn = Game::pickTeamSpawnPoint(player); // MA 0x000cdac0
                        world.netSendDestroyed(this, 0, 1, static_cast<std::int32_t>(spawn), -1,
                                               static_cast<std::int32_t>(vehicle));
                    }
                }
            }
            m_deathWaitActive = false;
        }
    }
    if (m_postFallPending && static_cast<double>(m_postFallTime) < gameTime()) {
        m_postFallPending = false;
        if (m_destroyedTemplate == 0) {
            m_corporalFlags &= ~corporal_flag::Flag4;
            m_brain->m_awake = false; // brain +0x84
            if (m_weaponLoadout != nullptr) {
                (void)asWeaponLoadout(m_weaponLoadout)->setClassEffects(0, 2, false, 1.0f);
                (void)asWeaponLoadout(m_weaponLoadout)->setClassEffects(1, 2, false, 1.0f);
                (void)asWeaponLoadout(m_weaponLoadout)->setClassEffects(2, 2, false, 1.0f);
            }
        }
        Vec3& free = m_body->freeState().velocity;
        const float y = free.y > 0.0f ? 0.0f : free.y;
        free = Vec3{0.0f, y, 0.0f};
        // The kept destroyed message to MAMover's receiver slot 0 (MA 0x00130940,
        // the /OPT:ICF copy of MACorporal::OnMessage 0x000e8c40).
        MACorporal::handleMessage(m_destroyedMsg);
        if (isPlayerExactly(parent())) {
            m_deathWaitActive = true;
            m_deathWaitEnd = static_cast<float>(gameTime() + m_deathWait);
        }
    }
    if (kSunShadowEnabled) // MA 0x0034c338 (1 in retail)
        updateSunShadow();
    if (m_rightFootFx != nullptr && m_rightFootFxEnd < gameTimeMs())
        engine::mgfx::SceneNode::from(m_rightFootFx)->setEmissionRate(0.0f); // MA 0x0020e440
    if (m_leftFootFx != nullptr && m_leftFootFxEnd < gameTimeMs())
        engine::mgfx::SceneNode::from(m_leftFootFx)->setEmissionRate(0.0f);
    updateHitBox();
}

// MA 0x000f2da0 MAMech::ApplyControlInputs: while steering to an angle (the
// AI) or remote, the brain's or the network's inputs: the move-input byte
// (FastLength3 of the stick, or the network's +0x584), the jets (slot 55)
// and, while jumping, the air inputs (slots 50 and 52).
void MAMech::applyControlInputs() {
    const bool remote = (m_flags & 0x20000u) != 0;
    if (!m_body->steerToAngle() && !remote)
        return;
    m_moveInput = math::fastLength3(m_lateralInput, 0.0f, m_forwardInput) != 0.0; // MA 0x001f5900
    if (remote)
        m_moveInput = m_remoteMoveInput;
    setJumpJets(m_jumpInput); // slot 55
    if (m_jumpInput) {
        setJumpThrottle(m_forwardInput); // slot 50
        setAirLateral(m_lateralInput);   // slot 52
    }
}

// MA 0x000f3490 MAMech::UpdateJumpJets
void MAMech::updateJumpJets() {
    const bool recharge = m_jumpRecharge;
    const bool airborne = m_body->isAirborne(m_body->state()); // slot 3
    applyControlInputs();
    if (m_thrusting) {
        const X87 left = static_cast<X87>(m_fuel) - frameDt();
        m_fuel = static_cast<float>(left);
        if (left < 0.0) {
            m_fuel = 0.0f;
            m_thrusting = false;
            m_resourceInUse[7] = false;
        }
    } else if (recharge) {
        const X87 charged = frameDt() * m_jumpChargeRate + m_fuel;
        m_fuel = static_cast<float>(charged);
        if (charged > m_jumpDuration)
            m_fuel = m_jumpDuration;
    }
    m_body->setGravity(Vec3{0.0f, m_gravity, 0.0f});
    if (m_thrusting && m_body != nullptr) {
        const float dt = static_cast<float>(frameDt());
        const Vec3 free = m_body->freeState().velocity;
        const X87 sum = static_cast<X87>(m_thrustInput) * m_jumpForce * dt + free.y;
        float vy = static_cast<float>(sum);
        // The listing compares the sum with its stored float before the cap:
        // a sum that rounded up skips the cap.
        if (!(sum < static_cast<X87>(vy)) && vy > kMaxJetSpeed)
            vy = kMaxJetSpeed;
        if (airborne && m_jumping) {
            const X87 above = static_cast<X87>(m_body->state().position.y) - m_groundedHeight;
            const float aboveF = static_cast<float>(above);
            if (above > 1.0 && vy > 0.0f) {
                const X87 limited = static_cast<X87>(vy) - static_cast<X87>(dt) * m_jumpLimiter * aboveF;
                vy = static_cast<float>(limited);
                if (limited < 0.0)
                    vy = 0.0f;
            }
        }
        Vec3 air;
        computeAirControl(air);
        m_body->freeState().velocity = Vec3{air.x, vy, air.z};
    }
    if (airborne && static_cast<X87>(m_body->state().position.y) - m_body->state().groundHeight > kJumpHeight)
        m_jumping = true;
    if (m_jumping && !airborne) {
        m_jumping = false;
        m_justLanded = true;
        MoeEntity* p = parent();
        if (isPlayerExactly(p)) {
            const std::int32_t port = player_access::port(p); // MA 0x000d2390
            if (port > -1 && (!isPlayerExactly(p) || player_access::isLocal(p)) && isVibrationEnabled())
                startRumble(port, input::Rumble::kBoth, 0.5f, 300); // MA 0x0001c7e0 (2, 0.5, 10, 300, 0)
        }
        m_body->freeState().velocity = Vec3{0.0f, 0.0f, 0.0f};
        m_body->setDriveEnabled(true); // MA 0x00217000
    }
    m_airLateral = 0.0f;
    m_airForward = 0.0f;
    m_thrustInput = 0.0f;
}

// MA 0x000f0a80 MAMech::ComputeAirControl (x87 review: the listing read):
// the lateral and forward speeds (maximum * zone scale * input, each
// rounded once), turned by the body's heading plus the torso's.
void MAMech::computeAirControl(Vec3& out) const {
    const float lat = static_cast<float>(static_cast<X87>(m_jumpMaxLateral) * m_zoneJumpScale * m_airLateral);
    const float fwd = static_cast<float>(static_cast<X87>(m_jumpMaxForward) * m_zoneJumpScale * m_airForward);
    X87 heading = m_body->state().heading;
    if (m_torsoNode != nullptr)
        heading += m_torsoBody.state().heading;
    float s = 0.0f;
    float c = 0.0f;
    math::sinCos(static_cast<float>(heading * kDegToRad), &s, &c); // MA 0x001f5dc0
    const X87 z = static_cast<X87>(fwd) * c - static_cast<X87>(s) * lat;
    const X87 x = static_cast<X87>(fwd) * s + static_cast<X87>(c) * lat;
    out = Vec3{static_cast<float>(x), 0.0f, static_cast<float>(z)};
}

// MA 0x000f0d60 MAMech::SetJumpJets
bool MAMech::setJumpJets(bool on) {
    const bool thrust = !m_gettingUpAnim && !m_gettingUp && on && m_fuel > 0.0f;
    m_thrusting = thrust;
    m_resourceInUse[7] = thrust;
    if (m_weaponLoadout != nullptr) {
        if (m_fuel > kMinFuel && thrust) {
            (void)asWeaponLoadout(m_weaponLoadout)->setClassEffects(3, 0, true, 1.0f); // MA 0x000c66a0
            m_jetEffectsOn = true;
        } else if (m_jetEffectsOn) {
            (void)asWeaponLoadout(m_weaponLoadout)->setClassEffects(3, 2, true, 1.0f);
            m_jetEffectsOn = false;
        }
    }
    if (m_fuel >= kMinFuel) { // ordered: NaN fuel neither thrusts nor lifts off (TEST AH,1)
        m_thrustInput = 1.0f;
        if (m_thrusting && !m_jumping && m_body->isAirborne(m_body->state())) {
            Vec3& free = m_body->freeState().velocity;
            const X87 sq = (static_cast<X87>(free.x) * free.x + static_cast<X87>(free.y) * free.y) +
                           static_cast<X87>(free.z) * free.z;
            if (sq < kStillSq)
                free = m_body->state().velocity;
            m_jumping = true;
            m_body->setDriveEnabled(false);
        }
    }
    return m_thrusting;
}

// MA 0x000f0ec0 MAMech::SetThrottle: on the ground, not steering to an angle
// and not remote: the throttle percent (backwards scaled by
// AnimationBackPercentage); running from 70 %.
void MAMech::setGroundThrottle(float fraction) {
    if (m_body == nullptr || m_body->steerToAngle() || (m_flags & 0x20000u) != 0)
        return;
    m_airForward = 0.0f;
    if (m_body->isAirborne(m_body->state()))
        return;
    X87 pct = static_cast<X87>(fraction) * kPercent;
    if (pct < 0.0)
        pct *= m_animBackPercent;
    setRunning(pct >= kRunPercent); // ordered: a NaN throttle is not running (TEST AH,1)
    m_body->setThrottlePercent(static_cast<int>(ftol(pct)), true); // MA 0x00217690
}

// MA 0x000f0f60 MAMech::SetJumpThrottle: the ground drive stopped (throttle
// 0, the yaw rates 0) and the air's forward input kept.
void MAMech::setJumpThrottle(float forward) {
    if (m_body == nullptr)
        return;
    m_body->setThrottlePercent(0, true);
    m_body->state().yawRate = 0.0f;       // +0x84
    m_body->targetState().yawRate = 0.0f; // +0xc8
    m_airForward = forward;
}

// MA 0x000f06d0 MAMech::SetBodyTurn: with a torso, its turn by rate (the
// torso's maximum or the base turn rate).
void MAMech::setBodyTurn(float rate, bool torsoRate) {
    if (m_torsoNode == nullptr)
        return;
    m_torsoBody.setSteerToAngle(false); // MA 0x00216fd0
    const float max = torsoRate ? m_torsoMaxSpeed : m_baseTurnRate;
    m_torsoBody.setMaxRotationSpeed(max); // MA 0x00216f90
    const float turn = static_cast<float>(static_cast<X87>(max) * rate);
    m_torsoBody.state().yawRate = turn;
    m_torsoBody.targetState().yawRate = turn;
}

// MA 0x000f0fb0 MAMech::SetTorsoAim: with a torso and not steering to an
// angle, the aim is kept for UpdateTorso (the previous target saved).
void MAMech::setTorsoAim(float rate, float heading) {
    if (m_body == nullptr || m_torsoNode == nullptr || m_body->steerToAngle())
        return;
    m_torsoAimRate = rate;
    m_torsoAimPrevTarget = m_torsoAimTarget;
    m_torsoAimTarget = static_cast<float>(math::wrapDegrees180(heading)); // MA 0x001f59f0
    m_torsoAimPending = true;
}

// MA 0x000f37c0 MAMech::UpdateTorso: up, alive and free to turn: the torso
// turns at the aim rate against the legs' own turn; when the aim crosses
// the limits (the wanted and the previous target on the other side of the
// legs), the legs turn after it and the torso snaps to the target.
void MAMech::updateTorso() {
    m_torsoAimPending = false;
    if (m_falling || m_hitPoints <= 0 || m_turnLocked)
        return;
    m_torsoBody.setSteerToAngle(false);
    m_torsoBody.setMaxRotationSpeed(static_cast<float>(static_cast<X87>(kTorsoAimRate) + m_baseTurnRate));
    const float wrapped = static_cast<float>(math::wrapDegrees180(m_torsoBody.state().heading));
    const float diff = static_cast<float>(
        math::wrapDegrees180(static_cast<float>(static_cast<X87>(m_torsoAimTarget) - wrapped)));
    float legs = 0.0f;
    float torso = 0.0f;
    float turn = 0.0f;
    std::uint32_t dt = 0;
    computeTorsoLimits(m_torsoAimRate, legs, torso, turn, dt);
    const float a = static_cast<float>(
        math::wrapDegrees180(static_cast<float>(static_cast<X87>(m_torsoAimPrevTarget) - torso)));
    const X87 b = math::wrapDegrees180(static_cast<float>(static_cast<X87>(m_torsoAimPrevTarget) - wrapped));
    if (b * a < 0.0) {
        const X87 c = math::wrapDegrees180(static_cast<float>(static_cast<X87>(m_torsoAimTarget) - torso));
        if (c * diff < 0.0) {
            const X87 twice = static_cast<X87>(turn) + turn;
            const float twiceF = static_cast<float>(twice);
            const float q = static_cast<float>(diff / (twice + m_torsoAimRate));
            const float legsRate = static_cast<float>(math::abs(q) * twiceF / frameDt() +
                                                      m_torsoAimRate); // MA 0x001f5870 Math::Abs
            m_body->setMaxRotationSpeed(
                static_cast<float>(static_cast<X87>(kTorsoAimRate) + kTorsoAimRate + m_baseTurnRate));
            m_body->state().yawRate = legsRate;
            m_body->targetState().yawRate = legsRate;
            m_torsoBody.state().yawRate = 0.0f;
            m_torsoBody.targetState().yawRate = 0.0f;
            m_torsoBody.state().heading = m_torsoAimTarget;
            return;
        }
    }
    const float torsoRate = static_cast<float>(static_cast<X87>(turn) * kMinusOne + m_torsoAimRate);
    m_torsoBody.state().yawRate = torsoRate;
    m_torsoBody.targetState().yawRate = torsoRate;
}

// MA 0x000f2e60 (named maybe_MAMech__ComputeTorsoLimits): a copy of the
// legs' body steps one frame (its yaw rate is `torsoTurn`); the torso, its
// rate set against that turn, steps the same frame; the headings after the
// step are the answers. The torso's state and previous state are restored
// (its target yaw rate stays as set).
void MAMech::computeTorsoLimits(float rate, float& legsHeading, float& torsoHeading, float& torsoTurn,
                                std::uint32_t& dtMs) {
    const engine::MoeMotionState savedState = m_torsoBody.state();
    const engine::MoeMotionState savedPrev = m_torsoBody.prevState();
    MAPhysicsBody legs(*static_cast<const MAPhysicsBody*>(m_body)); // MA 0x000f1010
    dtMs = frameDtMs();
    legs.step(dtMs); // MA 0x00219d60
    torsoTurn = legs.state().yawRate;
    const float torsoRate = static_cast<float>(static_cast<X87>(legs.state().yawRate) * kMinusOne + rate);
    m_torsoBody.state().yawRate = torsoRate;
    m_torsoBody.targetState().yawRate = torsoRate;
    m_torsoBody.step(dtMs);
    legsHeading = static_cast<float>(math::wrapDegrees180(legs.state().heading));
    torsoHeading = static_cast<float>(math::wrapDegrees180(m_torsoBody.state().heading));
    m_torsoBody.state() = savedState;
    m_torsoBody.prevState() = savedPrev;
}

// --- heat and the terrain zones -----------------------------------------------------------

// MA 0x000f0b70 MAMech::UpdateHeat: the mech cools; on the ground in a water
// or lava channel (3-7) the zone's Cooling applies too, and the ankles'
// steam shows heat * 200 / (1.2 * maximum) while the zone cools a mech
// above a tenth of its maximum heat that had heat this frame.
void MAMech::updateHeat() {
    const float before = m_heat;
    m_heat = static_cast<float>(static_cast<X87>(m_heat) - frameDt() * m_heatCoolRate);
    MATerrainInfo* info = MATerrainInfo::get(); // MA 0x0013b9f0
    MAEnvironment* env = MAEnvironment::get();  // MA 0x000d4ee0
    float steam = 0.0f;
    if (info != nullptr && env != nullptr && MAPhysicsBody::isOnGround(m_body->state().position)) {
        const Vec3& p = m_body->state().position;
        float cooling = 0.0f;
        for (std::int32_t channel = 3; channel <= 7; ++channel) {
            if (info->isInZone(0, channel, p.x, p.z) != 0) { // MA 0x0013baa0
                cooling = env->zoneCooling(channel);
                break;
            }
        }
        if (before > 0.0f && cooling > 0.0f && static_cast<X87>(m_heatMaxEffective) * kTenth < m_heat)
            steam = static_cast<float>((static_cast<X87>(m_heat) * kSteamScale) /
                                       (static_cast<X87>(kHeatCap) * m_heatMaxEffective));
        m_heat = static_cast<float>(static_cast<X87>(m_heat) - frameDt() * cooling);
    }
    m_heat = m_heat > 0.0f ? m_heat : 0.0f;
    if (m_leftSteamFx != nullptr)
        engine::mgfx::SceneNode::from(m_leftSteamFx)->setEmissionRate(steam); // MA 0x0020e440
    if (m_rightSteamFx != nullptr)
        engine::mgfx::SceneNode::from(m_rightSteamFx)->setEmissionRate(steam);
    setHeat(m_heat);
}

// MA 0x000ef050 MAMech::SetHeat (the listing read): with heat on
// (0x0034c339, 1 in retail) the heat below 120 % of the maximum is kept,
// anything else (NaN too) becomes the cap; the percentage is ftol(heat /
// maximum * 100) of the unrounded value (0 for a zero maximum), and above
// 75 % the cloak's floor rises by the excess. With heat off, none.
void MAMech::setHeat(float heat) {
    if (!kHeatEnabled) {
        m_heat = 0.0f;
        m_heatPercent = 0;
        return;
    }
    const X87 cap = static_cast<X87>(kHeatCap) * m_heatMaxEffective;
    const X87 value = static_cast<X87>(heat) < cap ? static_cast<X87>(heat) : cap;
    m_heat = static_cast<float>(value);
    const X87 percent = m_heatMaxEffective != 0.0f ? value / m_heatMaxEffective * kPercent : 0.0;
    m_heatPercent = static_cast<std::int32_t>(ftol(percent)); // MA 0x001d0a50
    const X87 fraction = static_cast<X87>(m_heatPercent) * kHundredth;
    if (fraction > kCloakHeatThreshold)
        m_cloakFloorBonus = static_cast<float>((fraction - kCloakHeatThreshold) * kCloakHeatScale);
}

// MA 0x000f1290 MAMech::UpdateTerrainZone(position): the first water or lava
// channel (3-7) at the position, else 0; on the ground the zone's Damage
// rate and Speed (percent); its Jump (percent) anywhere. Positive damage
// accumulates per second; each whole point is sent as a damage message from
// the mech to itself. The body's speed cap follows the zone's speed.
void MAMech::updateTerrainZone(const Vec3& position) {
    MATerrainInfo* info = MATerrainInfo::get();
    MAEnvironment* env = MAEnvironment::get();
    m_zoneJumpScale = 1.0f;
    m_zoneSpeedScale = 1.0f;
    if (info != nullptr && env != nullptr) {
        std::uint32_t zone = 0;
        float damageRate = 0.0f;
        for (std::int32_t channel = 3; channel <= 7; ++channel) {
            if (info->isInZone(0, channel, position.x, position.z) != 0) {
                zone = static_cast<std::uint32_t>(channel);
                break;
            }
        }
        if (MAPhysicsBody::isOnGround(m_body->state().position)) { // MA 0x00187520
            damageRate = env->zoneDamage(static_cast<int>(zone));
            m_zoneSpeedScale =
                static_cast<float>(static_cast<X87>(env->zoneSpeed(static_cast<int>(zone))) * kHundredth);
        }
        m_zoneJumpScale =
            static_cast<float>(static_cast<X87>(env->zoneJump(static_cast<int>(zone))) * kHundredth);
        if (damageRate > 0.0f) {
            const X87 acc = frameDt() * damageRate + m_zoneDamage;
            m_zoneDamage = static_cast<float>(acc);
            if (acc >= 1.0) {                    // ordered (TEST AH,1): a NaN accumulator sends nothing
                MADamageMsg msg(this, this);     // MA 0x00188670
                msg.impact.initFromBody(m_body); // MA 0x0021b030
                msg.impact.leverArm = Vec3{};
                msg.impact.normal = Vec3{};
                msg.impact.other = this;
                msg.impact.contact = nullptr;
                msg.impact.amount = m_zoneDamage;
                msg.direct = false; // +0x69
                msg.post();         // MA 0x00188760
                const std::int32_t whole = static_cast<std::int32_t>(ftol(m_zoneDamage));
                m_zoneDamage = static_cast<float>(static_cast<X87>(m_zoneDamage) - static_cast<X87>(whole));
            }
        }
    }
    engine::MoePhysicsBody* body = physicsBody(); // MA 0x000e5e30
    body->setSpeedCap(
        static_cast<float>(static_cast<X87>(body->maxSpeed()) * m_zoneSpeedScale)); // MA 0x00216f30
}

// MA 0x000f1110 (named maybe_MAMech__ComputeJumpReference): a jump of `fuel`
// seconds simulated in 0.05 s steps on the x87 stack (speed and height stay
// unrounded; the fuel left is stored each step): thrust while 0.25 s or
// more remain, capped at 30; the limiter above 1 m; gravity once off the
// ground. The highest height (stored as a float) is the answer; `timeOut`
// takes the step it was reached at.
X87 MAMech::computeJumpReference(float fuel, float* timeOut) const {
    const std::int32_t steps = static_cast<std::int32_t>(ftol(static_cast<X87>(fuel) * kJumpStepsPerSecond));
    X87 v = 0.0;
    X87 h = 0.0;
    float best = 0.0f;
    float left = fuel;
    for (std::int32_t i = 0; i < steps; ++i) {
        const X87 next = static_cast<X87>(left) - kJumpStep;
        left = static_cast<float>(next);
        if (next < 0.0) {
            left = 0.0f;
        } else if (left >= kMinFuel) { // ordered (TEST AH,1): NaN fuel gives no thrust
            v = v + static_cast<X87>(m_jumpForce) * kJumpStep;
            if (v > kMaxJetSpeed)
                v = kMaxJetSpeed;
        }
        if (h > 1.0 && v > 0.0) {
            v = v - h * m_jumpLimiter * kJumpStep;
            if (v < 0.0)
                v = 0.0;
        }
        if (h == 0.0) {
            if (v < 0.0)
                v = 0.0;
        } else {
            v = v + static_cast<X87>(m_body->gravity().y) * kJumpStep;
        }
        h = h + static_cast<X87>(kJumpStep) * v;
        if (h > best) {
            best = static_cast<float>(h);
            if (timeOut != nullptr)
                *timeOut = static_cast<float>(static_cast<X87>(i) * kJumpStep);
        }
    }
    return best;
}

// --- contact ------------------------------------------------------------------------------

// MA 0x000f1540 MAMech::ComputeStompDamage: a mover (not a tank with +0x8a5)
// that a jumping or landing mech falls on at 5 m/s or more takes ten times
// the mech's mass.
X87 MAMech::computeStompDamage(MoeEntity* target) const {
    if (target == nullptr || !target->isKindOf(classId("MAMover")) || (!m_jumping && !m_justLanded))
        return 0.0;
    if (target->isExactly(classId("MATank")) && asTank(target)->isBoat())
        return 0.0;
    engine::MoePhysicsBody* body = physicsBody();
    // Not faster than -5 upwards (TEST AH,0x41): a NaN vertical speed stomps too.
    if (!(body->state().velocity.y > kStompSpeed))
        return static_cast<X87>(physicsBody()->mass()) * kStompPerMass;
    return 0.0;
}

// MA 0x000f15d0 MAMech::Stomp: at most once a second (the game time), the
// stomp damage goes to the target as a damage message from the mech.
void MAMech::stomp(MoeEntity* target) {
    if (static_cast<X87>(m_lastStompTime) + kOne > gameTime())
        return;
    const X87 damage = computeStompDamage(target);
    if (damage == 0.0)
        return;
    m_lastStompTime = static_cast<float>(gameTime());
    MADamageMsg msg(target, this); // MA 0x00188670 (receiver, sender)
    msg.impact.initFromBody(m_body);
    msg.impact.leverArm = Vec3{};
    msg.impact.normal = Vec3{};
    msg.impact.other = this;
    msg.impact.contact = nullptr;
    msg.impact.amount = static_cast<float>(damage);
    msg.post(); // MA 0x00188760
}

// MA 0x000f0780 MAMech::BodyCheckBuilding(building, impact): a mech walking
// at 90 % of its cap or more on the ground, falling, or flying into it on
// its jets faster than their larger maximum damages a building with a node:
// the impact (the message's own, as the original writes it) takes the
// mech's position raised by half its radius and a box of 0.8 and 2 times
// the radius, and goes to the building as a damage message.
void MAMech::bodyCheckBuilding(MoeEntity* building, engine::MoeImpactInfo& impact) {
    const float cap = m_body->speedCap();
    const X87 speed = m_body->state().getSpeed(); // MA 0x0021b0b0
    bool hits = false;
    const X87 fast = static_cast<X87>(cap) * kBuildingSpeedShare;
    if ((fast < speed || fast == speed) && MAPhysicsBody::isOnGround(m_body->state().position))
        hits = true;
    if (!hits) {
        if (m_falling) {
            hits = true;
        } else if (m_jumping && m_thrusting && m_fuel > kOne) {
            const float limit = m_jumpMaxForward > m_jumpMaxLateral ? m_jumpMaxForward : m_jumpMaxLateral;
            hits = engine::vec3Length(m_body->state().velocity) > limit; // MA 0x00037c20 Vector3::Length
        }
    }
    if (!hits)
        return;
    MADamageMsg msg(building, this); // MA 0x00188670
    MACorporal* other = asCorporal(building);
    if (other == nullptr || other->sceneNode() == nullptr) // OpenMA: a building not ported yet has no node
        return;
    const Vec3 at = position(); // MA 0x000e7700
    impact.leverArm = Vec3{at.x, static_cast<float>(static_cast<X87>(m_shieldRadius) * kHalf + at.y), at.z};
    impact.invInertia = Vec3{static_cast<float>(static_cast<X87>(m_shieldRadius) * kBuildingWidth),
                             static_cast<float>(static_cast<X87>(m_shieldRadius) + m_shieldRadius), 0.0f};
    msg.impact = impact;
    msg.post(); // MA 0x00188760
}

// --- the model ----------------------------------------------------------------------------

// MA 0x000ef960 (OpenMA: MAMech::SyncModelToBody): the torso node takes the
// torso body's angles; the ankles their twist beyond a degree (yaw only,
// keeping their pitch and roll); the model (unless static) the body's
// position when it moved (in a network game also when the node lags) and
// its angles; the last position the zones allow is kept, with its height
// while on the ground.
bool MAMech::syncModelToBody(std::uint32_t /*dtMs*/) {
    auto euler = [](const Vec3& a) {
        Transform t;
        t.setEuler(static_cast<float>(static_cast<X87>(a.x) * kDegToRad),
                   static_cast<float>(static_cast<X87>(a.y) * kDegToRad),
                   static_cast<float>(static_cast<X87>(a.z) * kDegToRad)); // MA 0x001f56c0
        return t;
    };
    if (m_torsoNode != nullptr)
        m_torsoNode->setRotation(euler(m_torsoBody.state().angles())); // slot 13
    if (m_modelNode != nullptr) {
        auto twist = [](SceneNode* ankle, float yaw) {
            if (ankle == nullptr || !(math::abs(yaw) > 1.0)) // MA 0x001f5870
                return;
            float h = 0.0f;
            float p = 0.0f;
            float r = 0.0f;
            ankle->rotation().getEuler(&h, &p, &r); // MA 0x0004c210, 0x001f5750
            Transform t;
            t.setEuler(static_cast<float>(static_cast<X87>(yaw) * kDegToRad), p, r);
            ankle->setRotation(t);
        };
        twist(m_leftAnkle, m_leftAnkleTwist);
        twist(m_rightAnkle, m_rightAnkleTwist);
    }
    if (m_node != nullptr && m_body != nullptr && (m_corporalFlags & corporal_flag::StaticModel) == 0) {
        const Vec3& at = m_body->state().position;
        bool move = !m_body->prevState().position.nearlyEqual(at, kSyncTolerance); // MA 0x0004c6d0
        if (!move && GameOptions::get().isMultiplayer())
            move = !m_node->position().nearlyEqual(at, kSyncTolerance);
        if (move)
            m_node->setPosition(at); // slot 12
        m_node->setRotation(euler(m_body->state().angles()));
    }
    if (m_body != nullptr && static_cast<MAPhysicsBody*>(m_body)->isZoneAllowed(m_body->state().position)) {
        m_lastAllowedPosition = m_body->state().position;
        if (!m_body->isAirborne(m_body->state()))
            m_groundedHeight = m_lastAllowedPosition.y;
    }
    return true;
}

// MA 0x000ef730 (named maybe_MAMech__DebugDraw)
void MAMech::updateSunShadow() {
    engine::SceneMgr* scene = World::get().sceneMgr(); // MA 0x000cb000, 0x0002fba0
    if (scene == nullptr || !scene->areShadowsActive() || m_sunLight == nullptr || m_node == nullptr)
        return;
    static std::int32_t s_countdown = 0; // MA 0x00387ec0
    if (--s_countdown < 1) {
        Vec3 ray[2];
        ray[0] = m_node->worldSphere().center; // the node's +0xd8
        Vec3 dir;
        Vec3 up;
        static_cast<MADirectionalLight*>(m_sunLight)
            ->direction()
            .getDirectionUp(&dir, &up); // +0xa0, MA 0x001f57d0
        ray[1] = Vec3{-dir.x, -dir.y, -dir.z};
        SceneNode* hit = nullptr;
        SceneNode* leaf = nullptr;
        m_inShadow = scene->rayPick(ray, &hit, &leaf, m_node, 100.0f); // MA 0x0004b890
        if (m_inShadow && hit != nullptr) {
            if (auto* owner = static_cast<MoeEntity*>(hit->owner())) {
                if (owner->isKindOf(classId("MAEffect")) || owner->isKindOf(classId("MAProjectile")))
                    return;
                if (owner->isKindOf(classId("MACorporal")) &&
                    (static_cast<MACorporal*>(owner)->corporalFlags() & corporal_flag::CastShadows) == 0)
                    return;
            }
        }
        s_countdown = 10;
    }
    engine::MaterialRenderState rs = m_node->renderState(); // MA 0x0004c290
    const bool scaled = (rs.mask & engine::MaterialRenderState::kScaleSet) != 0;
    if (m_inShadow) {
        float from = 1.0f;
        if (scaled) {
            from = rs.scale;
            if (!(from > kHalf))
                return;
        }
        rs.setScale(static_cast<float>(static_cast<X87>(from) - kTenth)); // MA 0x0003d500
    } else if (scaled && rs.scale < 1.0f) {
        rs.setScale(static_cast<float>(static_cast<X87>(rs.scale) + kTenth));
    } else {
        rs.mask &= ~engine::MaterialRenderState::kScaleSet;
    }
    m_node->setRenderState(rs); // slot 15
}

} // namespace ma::game
