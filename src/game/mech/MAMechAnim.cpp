// MAMech (unit G05): the animations (the 26-entry table's choice and rate,
// the ankles' twist, the ground speed from the animation), the falls and
// the getting up, the hit reactions, the footfalls and their effects.
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/fx/FxSceneNode.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeMsg.h"
#include "engine/physics/MoePhysics.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/scene/AnimNode.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "engine/scene/SceneQuery.h"
#include "game/audio/ChatterBox.h"
#include "game/audio/MusicController.h"
#include "game/fx/DecalMgr.h"
#include "game/mech/MAMech.h"
#include "game/mech/MAMessages.h"
#include "game/mission/ResourceCache.h"
#include "game/player/GameOptions.h"
#include "game/player/PlayerAccess.h"
#include "game/weapons/MAProjectile.h"
#include "game/weapons/MAWeaponLoadout.h"
#include "game/world/Game.h"
#include "game/world/GameRandom.h"
#include "game/world/World.h"
#include "game/world/terrain/MATerrain.h"
#include "game/world/terrain/MATerrainInfo.h"
#include "input/InputLayer.h"

#include <list>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::MoeEntityLibrary;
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

// MA 0x002ea128: degrees to radians as the float the code multiplies by.
constexpr float kDegToRad = 0.017453292f;
constexpr float kPercent = 100.0f;     // MA 0x002e95d0
constexpr float kHundredth = 0.01f;    // MA 0x002f5c84
constexpr float kHalf = 0.5f;          // MA 0x002e9e64
constexpr float kTenth = 0.1f;         // MA 0x002e8678
constexpr float kQuarterTurn = 90.0f;  // MA 0x002fb20c
constexpr float kHalfTurn = 180.0f;    // MA 0x002fd4dc
constexpr float kFallPush = 25.0f;     // MA 0x002fd4d8
constexpr float kGetUpDelay = 2.75f;   // MA 0x002fd4d4
constexpr float kBrake = 0.95f;        // MA 0x002fda10
constexpr float kBrakePercent = 95.0f; // MA 0x002fda14
constexpr float kMsToSeconds = 0.001f; // MA 0x002e9b94
constexpr float kStepSeconds = 3.0f;   // MA 0x002ecd40 (the footfalls' "moving a while")
constexpr float kQuietStep = 0.6352f;  // 0x3f229c78 and MA 0x002fdb3c
// MA 0x0034c368 and 0x0034c364 (int32): a projectile hit below 50 does
// nothing; below 120 the reaction is light.
constexpr std::uint32_t kMinHitDamage = 50;
constexpr std::uint32_t kHeavyHitDamage = 120;
// MA 0x002fd080: the leaves a mech walking into a tree group scatters.
constexpr const char* kLeafScatter =
    "\\SpecialEffects\\Trees_LeafScatter_mech_collide\\Trees_LeafScatter_mech_collide.cfx";
// Two foot effect kinds besides the zone channels: the leaves and the dust.
constexpr std::int32_t kLeavesFx = 0x400;
constexpr std::int32_t kDustFx = -1;
constexpr std::int32_t kWaterFx = 3;

const MechAnimInfo& anim(std::int32_t i) {
    return mechAnimTable()[static_cast<std::size_t>(i)];
}

bool isPlayerExactly(const MoeEntity* e) {
    return e != nullptr && e->isExactly(classId("MAPlayer"));
}

} // namespace

// --- the animation's choice ---------------------------------------------------------------

// MA 0x000f01e0: stand (the target speed within 1 % of the maximum; turning
// when the yaw rate is 1 or more), walk or run (the running flag), or back;
// then, but for the type-22 mech, the gimp set, the jump, the landing
// (forward with move input) and the getting up. The listing's comparisons:
// a NaN ratio stands, a NaN yaw rate does not turn.
std::int32_t MAMech::wantedAnimation() const {
    const X87 speed = m_body->targetState().getSpeed(); // the drive's target (+0x8c), MA 0x0021b0b0
    const float max = m_body->maxSpeed();
    const float ratio = max == 0.0f ? 0.0f : static_cast<float>(speed / max);
    const float yawRate = m_body->state().yawRate; // +0x84
    std::int32_t wanted;
    if (!(math::abs(ratio) > kHundredth)) // MA 0x001f5870, 0x002f5c84
        wanted = math::abs(yawRate) >= 1.0 ? mech_anim::Turn : mech_anim::Base;
    else if (!(ratio < 0.0f))
        wanted = m_running ? mech_anim::Run : mech_anim::Walk;
    else
        wanted = mech_anim::Back;
    if (m_mechType != mech_type::Special22) {
        wanted = gimpAnimation(wanted);
        if (m_jumping)
            wanted = mech_anim::Jump;
        else if (m_justLanded)
            wanted = mech_anim::LandStand + (m_moveInput ? 1 : 0);
        if (m_gettingUp)
            wanted = mech_anim::Getup;
    }
    return wanted;
}

// MA 0x000f22f0 (named maybe_MAMech__UpdateAnimPlaybackRate): the next state
// (+0x7c0) from the wanted animation through the table's links when both are
// of the same leg set; the type-22 mech falls back along link 3 to an
// animation it has; the landings and the getting up return to the stand of
// the leg set; the stand's synch point and the walk-stand and back-stand
// sides follow the playing animation's progress.
void MAMech::updateAnimState() {
    float progress = 0.0f;
    bool past = false;
    const std::int32_t wanted = wantedAnimation();
    const std::int32_t cur = findPlayingAnim(0);
    engine::AnimNode* model = animModel();
    if (model != nullptr && cur != 0) {
        const X87 p = model->animationProgress(m_animHandles[static_cast<std::size_t>(cur)]); // slot 5
        progress = static_cast<float>(p);
        if (0.5 < p)
            past = true;
    }
    if (anim(cur).legs == anim(wanted).legs) {
        if (anim(wanted).dir < anim(cur).dir)
            m_animState = anim(cur).link2 == wanted ? anim(cur).link2 : anim(cur).link1;
        else if (anim(wanted).dir <= anim(cur).dir)
            m_animState = wanted;
        else
            m_animState = anim(cur).link3;
    } else {
        m_animState = wanted;
    }
    if (m_mechType == mech_type::Special22) {
        while (m_animHandles[static_cast<std::size_t>(m_animState)] == 0)
            m_animState = anim(m_animState).link3;
    }
    bool landingDone = false;
    if (cur == mech_anim::LandForward) {
        if (wanted != mech_anim::Walk && wanted != mech_anim::Run) {
            if (m_leftLegGimp)
                m_animState = mech_anim::LeftGimp;
            else if (m_rightLegGimp)
                m_animState = mech_anim::RightGimp;
            else
                m_animState = mech_anim::Walk;
        }
        landingDone = true;
    } else if (cur == mech_anim::LandStand) {
        m_animState = m_leftLegGimp    ? mech_anim::LeftPoseGimp
                      : m_rightLegGimp ? mech_anim::RightPoseGimp
                                       : mech_anim::Base;
        landingDone = true;
    } else if (cur == mech_anim::GetupRight || cur == mech_anim::Getup) {
        m_animState = m_leftLegGimp    ? mech_anim::LeftPoseGimp
                      : m_rightLegGimp ? mech_anim::RightPoseGimp
                                       : mech_anim::Base;
        if (cur == mech_anim::Getup)
            m_gettingUp = false;
    }
    if (landingDone)
        m_justLanded = false;
    switch (m_animState) {
    case mech_anim::Base:
        if (model != nullptr) {
            const std::int32_t stand = m_animHandles[0];
            if (cur == mech_anim::Turn) {
                // At or before the turn's midpoint (MA 0x002ecec0, the double 0.5;
                // TEST AH,0x41 / JP: equal counts, NaN does not).
                if (progress <= 0.5) {
                    model->setSynchPoint(stand, 0.5f); // slot 12
                    return;
                }
            } else if (cur == mech_anim::LandStand || cur == mech_anim::Getup ||
                       cur == mech_anim::GetupRight) {
                model->setSynchPoint(stand, 0.0f);
                return;
            }
            model->setSynchPoint(stand, -1.0f);
        }
        break;
    case mech_anim::LeftWalkStand:
    case mech_anim::RightWalkStand:
        if (cur != mech_anim::StandWalk)
            m_animState = past ? mech_anim::LeftWalkStand : mech_anim::RightWalkStand;
        break;
    case mech_anim::LeftBackStand:
    case mech_anim::RightBackStand:
        if (cur != mech_anim::StandBack)
            m_animState = past ? mech_anim::RightBackStand : mech_anim::LeftBackStand;
        break;
    default:
        break;
    }
}

// MA 0x000f0030 (named maybe_MAMech__UpdateAnimationState): the getup flag
// from the playing animation; no turning while getting up, landing in place
// or after a landing without move input.
void MAMech::updateAnimationState() {
    const std::int32_t cur = findPlayingAnim(0);
    m_gettingUpAnim = cur == mech_anim::Getup;
    m_turnLocked = cur == mech_anim::Getup || m_gettingUp;
    if (cur == mech_anim::LandStand || (m_justLanded && !m_moveInput))
        m_turnLocked = true;
}

// MA 0x000f4870 (OpenMA: MAMech::UpdateAfterStep): outside the editor, up
// and alive: the next animation, the ankles, the footfalls; a new state
// plays its animation at its natural speed (the handle kept at +0xb0).
void MAMech::updateAfterStep(std::uint32_t /*dtMs*/) {
    if (MoeEntityLibrary::editorMode() || m_falling || m_hitPoints <= 0)
        return;
    if (m_body == nullptr) // OpenMA: not activated (the original's mechs always have a body here)
        return;
    const std::int32_t before = m_animState;
    updateAnimState();
    updateAnkleTwist();
    updateFootfallSounds();
    if (before == m_animState || m_node == nullptr)
        return;
    const float speed = m_animNaturalSpeed[static_cast<std::size_t>(m_animState)];
    const std::int32_t handle = m_animHandles[static_cast<std::size_t>(m_animState)];
    if (handle == 0)
        return;
    m_unknownB0 = static_cast<std::uint32_t>(handle); // +0xb0
    if (engine::AnimNode* model = animModel())
        model->playAnimationIndex(handle, 1.0f, speed); // slot 3
}

// --- the speed from the animation ---------------------------------------------------------

// MA 0x000f25f0 MAMech::ApplyAnimSpeed(speed, forward): the drive's speed
// clamped to the playing animation's band (percent of the maximum speed)
// scales the forward vector; the animation's rate is the speed over its
// natural speed (the table's, scaled by the 'Mech's own; the 'Mech's alone
// when the table's is 0). The turn animations stop the drive and take
// their rate from the yaw rate.
void MAMech::applyAnimSpeed(float speed, Vec3& forward) {
    const std::int32_t cur = findPlayingAnim(0);
    if (cur == mech_anim::Turn || cur == mech_anim::LeftGimpTurn || cur == mech_anim::RightGimpTurn) {
        forward.x = static_cast<float>(static_cast<X87>(forward.x) * 0.0f);
        forward.y = static_cast<float>(static_cast<X87>(forward.y) * 0.0f);
        forward.z = static_cast<float>(static_cast<X87>(forward.z) * 0.0f);
        updateTurnAnimSpeed();
        return;
    }
    const float max = m_body->maxSpeed(); // +0x114
    X87 pct = speed;
    if (max != 0.0f)
        pct = pct / max;
    pct = pct * kPercent;
    const MechAnimInfo& a = anim(cur);
    if (pct < a.minPercent)
        pct = a.minPercent;
    if (pct > a.maxPercent)
        pct = a.maxPercent;
    const float v = static_cast<float>(pct * kHundredth * max);
    forward.normalize(); // MA 0x00037c50
    float rate = 0.0f;
    forward.x = static_cast<float>(static_cast<X87>(v) * forward.x);
    forward.y = static_cast<float>(static_cast<X87>(v) * forward.y);
    forward.z = static_cast<float>(static_cast<X87>(v) * forward.z);
    const float own = m_animNaturalSpeed[static_cast<std::size_t>(cur)];
    float natural = static_cast<float>(static_cast<X87>(a.natural) * kHundredth);
    if (own != 0.0f)
        natural = static_cast<float>(
            math::abs(static_cast<float>(static_cast<X87>(m_body->maxSpeed()) / own)) * natural);
    if (natural != 0.0f)
        rate = static_cast<float>(math::abs(static_cast<float>(static_cast<X87>(v) / natural)));
    if (a.natural == 0.0f)
        rate = own;
    if (engine::AnimNode* model = animModel())
        model->setAnimationSpeed(m_animHandles[static_cast<std::size_t>(cur)], rate); // slot 10
}

// MA 0x000f02f0: for a turn animation, the yaw rate as a percent of the
// maximum rotation speed, its magnitude clamped to the band, gives the
// animation's rate against its natural speed (no fallback to the 'Mech's).
void MAMech::updateTurnAnimSpeed() {
    engine::AnimNode* model = animModel();
    if (model == nullptr || model->primaryAnimation() == 0)
        return;
    const std::int32_t cur = findPlayingAnim(kMechAnimCount);
    if (cur != mech_anim::Turn && cur != mech_anim::LeftGimpTurn && cur != mech_anim::RightGimpTurn)
        return;
    const float maxRot = m_body->maxRotationSpeed(); // +0x120
    X87 pct = m_body->state().yawRate;
    if (maxRot != 0.0f)
        pct = pct / maxRot;
    pct = pct * kPercent;
    float pctF = static_cast<float>(pct);
    const std::int32_t sign = pct < 0.0 ? -1 : 1;
    const MechAnimInfo& a = anim(cur);
    if (math::abs(pctF) < a.minPercent)
        pctF = a.minPercent;
    const X87 clamped =
        math::abs(pctF) > a.maxPercent ? static_cast<X87>(a.maxPercent) : static_cast<X87>(pctF);
    const float speed = static_cast<float>(static_cast<X87>(sign) * clamped * kHundredth * maxRot);
    float natural = static_cast<float>(static_cast<X87>(a.natural) * kHundredth);
    const float own = m_animNaturalSpeed[static_cast<std::size_t>(cur)];
    if (own != 0.0f)
        natural = static_cast<float>(math::abs(static_cast<float>(static_cast<X87>(maxRot) / own)) * natural);
    float rate = 0.0f;
    if (natural != 0.0f)
        rate = static_cast<float>(math::abs(static_cast<float>(static_cast<X87>(speed) / natural)));
    model->setAnimationSpeed(m_animHandles[static_cast<std::size_t>(cur)], rate); // slot 10
}

// MA 0x000f04a0: each ankle's twist returns to 0 at 180 degrees a second
// unless its foot is planted (then the planted heading less the body's);
// during a turn animation the first half plants the left foot (not in the
// left gimp turn), the second half the right (not in the right gimp turn).
void MAMech::updateAnkleTwist() {
    const float heading = m_body->state().heading;
    m_rightAnkleTwist = m_rightFootLocked
                            ? static_cast<float>(static_cast<X87>(m_rightFootHeading) - heading)
                            : static_cast<float>(engine::MoePhysics::stepAngleTowardAtRate(
                                  m_rightAnkleTwist, 0.0f, 180.0f, engine::gameTimer().frameDtMs()));
    m_leftAnkleTwist = m_leftFootLocked
                           ? static_cast<float>(static_cast<X87>(m_leftFootHeading) - heading)
                           : static_cast<float>(engine::MoePhysics::stepAngleTowardAtRate(
                                 m_leftAnkleTwist, 0.0f, 180.0f, engine::gameTimer().frameDtMs()));
    const std::int32_t cur = findPlayingAnim(kMechAnimCount);
    if (cur != mech_anim::Turn && cur != mech_anim::LeftGimpTurn && cur != mech_anim::RightGimpTurn) {
        m_leftFootLocked = false;
        m_rightFootLocked = false;
        return;
    }
    engine::AnimNode* model = animModel();
    bool firstHalf = true;
    if (model != nullptr && cur != 0)
        firstHalf = model->animationProgress(m_animHandles[static_cast<std::size_t>(cur)]) < kHalf; // slot 5
    if (firstHalf) {
        m_rightFootLocked = false;
        if (!m_leftFootLocked && cur != mech_anim::LeftGimpTurn) {
            m_leftFootLocked = true;
            m_leftFootHeading =
                static_cast<float>(static_cast<X87>(m_body->state().heading) + m_leftAnkleTwist);
        }
    } else {
        m_leftFootLocked = false;
        if (!m_rightFootLocked && cur != mech_anim::RightGimpTurn) {
            m_rightFootLocked = true;
            m_rightFootHeading =
                static_cast<float>(static_cast<X87>(m_body->state().heading) + m_rightAnkleTwist);
        }
    }
}

// --- falls ---------------------------------------------------------------------------------

// MA 0x000efff0
void MAMech::fall(std::int32_t direction) {
    if (m_falling || m_gettingUpAnim || m_gettingUp)
        return;
    m_fallDirection = direction;
    startFall(false);
}

// MA 0x000efbf0 MAMech::StartFall(destroyed): the jets off; the fall's
// animation by direction with its rotation limits (a sideways or backward
// fall turns the body 100 % when RotateDuringFall); the body stops
// steering under its own drive; the torso swings back to centre fast; the
// body is pushed 25 m/s along the fall's heading (its downward speed kept);
// a getup after 2.75 s (never for the types 21 and 22).
void MAMech::startFall(bool destroyed) {
    m_thrusting = false;
    m_jumpInput = false;
    if (m_weaponLoadout != nullptr)
        (void)asWeaponLoadout(m_weaponLoadout)->setClassEffects(3, 2, true, 1.0f); // MA 0x000c66a0
    m_fallDestroyed = destroyed;
    ++m_fallCount;
    m_resourceInUse[7] = false;
    engine::MoePhysicsBody* body = m_body;
    body->state().setAngularRates(0.0f, 0.0f, 0.0f); // MA 0x0021b0d0
    m_savedMaxRotSpeed = body->maxRotationSpeed();
    m_savedMaxRotAccel = body->maxRotationAccel();
    float heading = body->state().heading;
    const float pitch = body->state().pitch;
    const float roll = body->state().roll;
    engine::AnimNode* model = animModel();
    auto find = [model](const char* name) { return model ? model->findAnimation(name) : 0; }; // slot 1
    std::int32_t handle = 0;
    switch (m_fallDirection) {
    case 0:
        handle = find("fall left");
        heading = static_cast<float>(static_cast<X87>(heading) - kQuarterTurn);
        body->setMaxRotationSpeed(m_fallRotateSpeedLeft);
        body->setMaxRotationAccel(m_fallRotateAccelLeft);
        if (m_rotateDuringFall)
            body->setTurnPercent(-100, 0, 0, true); // MA 0x00217710
        break;
    case 1:
        handle = find("fall right");
        heading = static_cast<float>(static_cast<X87>(heading) + kQuarterTurn);
        body->setMaxRotationSpeed(m_fallRotateSpeedRight);
        body->setMaxRotationAccel(m_fallRotateAccelRight);
        if (m_rotateDuringFall)
            body->setTurnPercent(100, 0, 0, true);
        break;
    case 2:
        handle = find("fall forward");
        break;
    case 3:
        handle = find("fall back");
        body->setMaxRotationSpeed(m_fallRotateSpeedBack);
        body->setMaxRotationAccel(m_fallRotateAccelBack);
        if (m_rotateDuringFall)
            body->setTurnPercent(-100, 0, 0, true);
        heading = static_cast<float>(static_cast<X87>(heading) + kHalfTurn);
        break;
    default:
        return;
    }
    body->setSteerToAngle(true);  // MA 0x00216fd0
    body->setDriveEnabled(false); // MA 0x00217000
    m_torsoBody.setSteerToAngle(true);
    m_torsoBody.setMaxRotationSpeed(180.0f);
    m_torsoBody.setMaxRotationAccel(50000.0f);
    m_torsoBody.state().setAngularRates(0.0f, 0.0f, 0.0f);
    m_torsoBody.state().heading = static_cast<float>(math::wrapDegrees180(m_torsoBody.state().heading));
    m_torsoBody.setTargetAngles(0.0f, 0.0f, 0.0f, true, 1.0f); // MA 0x00217810
    if (m_rotateDuringFall)
        body->setTargetAngles(heading, pitch, roll, false, 1.0f);
    // The pitch and roll go in as degrees (not converted), as in the listing.
    Transform t;
    t.setIdentityEuler();                                                               // MA 0x001f56a0
    t.setEuler(static_cast<float>(static_cast<X87>(heading) * kDegToRad), pitch, roll); // MA 0x001f5580
    Vec3 dir;
    Vec3 up;
    t.getDirectionUp(&dir, &up); // MA 0x001f57d0
    Vec3& free = body->freeState().velocity;
    dir.x = static_cast<float>(static_cast<X87>(dir.x) * kFallPush);
    dir.z = static_cast<float>(static_cast<X87>(dir.z) * kFallPush);
    dir.y = free.y > 0.0f ? 0.0f : free.y;
    free = dir;
    m_deathWaitActive = false;
    m_falling = true;
    if (m_mechType == mech_type::NoKnockdown21 || m_mechType == mech_type::Special22)
        m_getUpTime = 0.0f;
    else
        m_getUpTime = static_cast<float>(gameTime() + kGetUpDelay);
    if (handle != 0 && model != nullptr)
        model->playAnimationIndex(handle, 1.0f, 1.0f); // slot 3
}

// MA 0x000f00e0: drive on, throttle 0, the free sideways speeds 0, the
// body's and the torso's rotation limits back; a frozen or network
// player's mech stops steering to an angle.
void MAMech::endFall() {
    m_body->setDriveEnabled(true);
    m_body->setThrottlePercent(0, true);
    Vec3& free = m_body->freeState().velocity;
    free = Vec3{0.0f, free.y, 0.0f};
    m_body->setMaxRotationSpeed(m_savedMaxRotSpeed);
    m_body->setMaxRotationAccel(m_savedMaxRotAccel);
    m_torsoBody.setMaxRotationSpeed(m_torsoMaxSpeed);
    m_torsoBody.setMaxRotationAccel(m_torsoMaxAccel);
    if ((m_corporalFlags & corporal_flag::SteerFrozen) == 0) {
        if (!GameOptions::get().isMultiplayer() || !isPlayerExactly(parent()))
            return;
    }
    m_body->setSteerToAngle(false);
    m_torsoBody.setSteerToAngle(false);
}

// MA 0x000f21b0 MAMech::TryGetUp: before the getup time the body brakes (the
// throttle follows 95 % of the target speed, the free sideways speeds lose
// 5 % a frame); after it the fall ends: a death fall without hit points
// starts the post-fall delay, any other fall looks for the getup animation
// and gets up.
void MAMech::tryGetUp() {
    if (!(gameTime() > m_getUpTime)) {
        engine::MoePhysicsBody* body = m_body;
        const X87 target = body->targetState().getSpeed();
        body->setThrottlePercent(static_cast<int>(ftol(target / body->speedCap() * kBrakePercent)), true);
        Vec3& free = body->freeState().velocity;
        free = Vec3{static_cast<float>(static_cast<X87>(free.x) * kBrake), free.y,
                    static_cast<float>(static_cast<X87>(free.z) * kBrake)};
        return;
    }
    m_falling = false;
    if (m_fallDestroyed) {
        endFall();
        if (m_hitPoints <= 0) {
            m_postFallPending = true;
            m_postFallTime =
                static_cast<float>(static_cast<X87>(m_postFallDelay) * kMsToSeconds + gameTime());
        }
        return;
    }
    endFall();
    engine::AnimNode* model = animModel();
    if (model != nullptr && model->findAnimation("getup") != 0) { // slot 1
        m_gettingUp = true;
        m_turnLocked = true;
        m_getUpTime = static_cast<float>(gameTime() + kTenth);
    }
}

// MA 0x000f2050 (named maybe_MAMech__ChooseFallDirection): the impact's
// direction in the body's frame: sideways when |x| >= |z| (left for x <= 0),
// else forward for z > 0 and back otherwise; always forward after a fall to
// the right, and for the type-14 mech.
std::int32_t MAMech::chooseFallDirection(const Vec3& direction) const {
    Vec3 d = direction;
    const Vec3 a = m_body->state().angles();
    Transform t;
    t.setIdentityEuler();
    t.setEuler(static_cast<float>(static_cast<X87>(a.x) * kDegToRad),
               static_cast<float>(static_cast<X87>(a.y) * kDegToRad),
               static_cast<float>(static_cast<X87>(a.z) * kDegToRad));
    Mat44 m = t.matrix();       // MA 0x001f55e0
    m.transpose();              // MA 0x001f6520
    m.transformPointInPlace(d); // MA 0x001f6670
    // The listing's comparisons, NaN included: sideways unless |x| < |z|;
    // right only for x > 0, forward only for z > 0.
    const float az = static_cast<float>(math::abs(d.z));
    std::int32_t dir;
    if (!(math::abs(d.x) < az))
        dir = d.x > 0.0f ? 1 : 0;
    else
        dir = d.z > 0.0f ? 2 : 3;
    if (m_fallDirection == 1 || m_mechType == mech_type::FallsForward)
        dir = 2;
    return dir;
}

// --- hits ----------------------------------------------------------------------------------

// MA 0x000eecf0 MAMech::PlayHitReaction(light): the hit animations of the
// sides hit at the mech's weight and speed, or (a light hit) at half the
// weight and twice the speed of the mech this function first ran for (two
// function statics, set on the first call whatever the hit).
void MAMech::playHitReaction(bool light) {
    static const float s_lightWeight = static_cast<float>(static_cast<X87>(m_hitWeight) * 0.5); // 0x00387eb8
    static const float s_lightSpeed =
        static_cast<float>(static_cast<X87>(m_hitSpeed) + m_hitSpeed); // 0x00387eb4
    const float weight = light ? s_lightWeight : m_hitWeight;
    const float speed = light ? s_lightSpeed : m_hitSpeed;
    engine::AnimNode* model = animModel();
    if (model == nullptr) // OpenMA: the original assumes the model
        return;
    auto play = [model, weight, speed](const char* name) {
        if (const std::int32_t h = model->findAnimation(name))
            model->playAnimationIndex(h, weight, speed);
    };
    if (m_hitRight)
        play("hitright");
    if (m_hitLeft)
        play("hitleft");
    if (m_hitFront)
        play("hitfront");
    if (m_hitBack)
        play("hitback");
}

// MA 0x000f2cc0 (OpenMA: RayHitsSelf)(ray, hit, ignore): the ray steps 0.25
// at a time (up to 20) until a pick 100 long finds a node of this mech's
// model; false when none does.
bool MAMech::rayHitsSelf(Ray& ray, SceneNode*& hit, SceneNode* ignore) {
    engine::SceneMgr* scene = World::get().sceneMgr();
    const Vec3 dir = ray.dir;
    float travelled = 0.0f;
    for (;;) {
        SceneNode* top = nullptr;
        const Vec3 r[2] = {ray.origin, ray.dir};
        if (scene != nullptr && scene->rayPick(r, &top, &hit, ignore, 100.0f)) { // MA 0x0004b890
            for (SceneNode* n = hit; n != nullptr; n = n->parent())
                if (n == m_node)
                    return true;
        }
        travelled = static_cast<float>(static_cast<X87>(travelled) + 0.25f);
        const Vec3 next = ray.pointAt(0.25f); // MA 0x001f7d50
        ray.set(next, dir);                   // MA 0x001f7d20
        if (travelled >= 20.0f)
            return false;
    }
}

// MA 0x000f3050 MAMech::OnProjectileHit(msg, projectile): a direct hit of
// 50 or more on a mech with hit points, by a moving projectile: a
// knock-down roll (the game RNG, 0-100, at most KnockdownChance; never for
// a remote mech in a network game) fells a mech that is up and not
// jumping when it has a getup animation; otherwise, when the projectile's
// path meets the mech's model, the hit's sides in the torso's frame play
// the hit reaction (light below 120).
void MAMech::onProjectileHit(const engine::MoeMsg& msg, MoeEntity* projectile) {
    if (m_hitPoints <= 0)
        return;
    const MADamageMsg* damage = MADamageMsg::from(msg);
    if (damage == nullptr || damage->splash) // +0x68
        return;
    const std::uint32_t amount = asProjectile(projectile)->damage(); // +0x218
    if (amount < kMinHitDamage)
        return;
    Vec3 v = damage->impact.velocity; // the message's +0x28
    if (v.x == 0.0f && v.y == 0.0f && v.z == 0.0f)
        return;
    MACorporal* shot = asCorporal(projectile);
    Ray ray;
    ray.set(shot ? shot->position() : Vec3{}, v); // MA 0x000e7700, 0x001f7d20
    SceneNode* hit = nullptr;
    GameRandom& rng = GameRandom::get(); // MA 0x000c74a0
    bool knock = false;
    if (asProjectile(projectile)->canKnockdown()) {        // +0x2b4
        const X87 roll = rng.randFloatRange(0.0f, 100.0f); // MA 0x001f7110
        if (roll < m_knockdownChance || roll == m_knockdownChance)
            knock = true;
    }
    if (GameOptions::get().isMultiplayer() && (m_flags & 0x20000u) != 0)
        knock = false;
    engine::AnimNode* model = animModel();
    if (model != nullptr && model->findAnimation("getup") != 0 && knock && !m_falling && !m_gettingUp &&
        !m_gettingUpAnim && !isJumping()) { // slot 58
        m_fallDirection = chooseFallDirection(v);
        startFall(false);
        return;
    }
    if (!rayHitsSelf(ray, hit, shot ? shot->sceneNode() : nullptr) || hit == nullptr)
        return;
    Vec3 v2 = v;
    const Vec3 at = hit->worldPosition(); // MA 0x0004c900
    SceneNode* from = m_torsoNode != nullptr ? m_torsoNode : m_node;
    const Vec3 centre = from->worldPosition();
    Vec3 d{static_cast<float>(static_cast<X87>(at.x) - centre.x),
           static_cast<float>(static_cast<X87>(at.y) - centre.y),
           static_cast<float>(static_cast<X87>(at.z) - centre.z)};
    auto inverseRotation = [](const Vec3& angles) {
        Transform t;
        t.setIdentityEuler();
        t.setEuler(static_cast<float>(static_cast<X87>(angles.x) * kDegToRad),
                   static_cast<float>(static_cast<X87>(angles.y) * kDegToRad),
                   static_cast<float>(static_cast<X87>(angles.z) * kDegToRad));
        Mat44 m = t.matrix();
        m.transpose(); // MA 0x001f6520
        return m;
    };
    inverseRotation(m_body->state().angles()).transformPointInPlace(v); // the body's frame
    if (m_torsoNode == nullptr)
        m_torsoBody.state() = m_body->state(); // the torso's state takes the body's (as the listing does)
    const Mat44 torso = inverseRotation(m_torsoBody.state().angles());
    torso.transformPointInPlace(d);
    torso.transformPointInPlace(v2);
    d.y = 0.0f;
    v2.y = 0.0f;
    // MA 0x00048f60 (the cross product the listing computes; only its y is read).
    const X87 crossY = static_cast<X87>(v2.x) * d.z - static_cast<X87>(v2.z) * d.x;
    const float side = static_cast<float>(crossY);
    if (v.z < 0.0f) {
        m_hitFront = true;
        m_hitBack = false;
    } else {
        m_hitFront = false;
        m_hitBack = v.z > 0.0f;
    }
    if (side > 0.0f) {
        m_hitRight = true;
        m_hitLeft = false;
    } else {
        m_hitRight = false;
        m_hitLeft = side < 0.0f;
    }
    playHitReaction(amount < kHeavyHitDamage);
}

// --- footfalls ----------------------------------------------------------------------------

// MA 0x000f44e0 MAMech::UpdateFootfallSounds: each ankle lifted more than 0.1
// above its rest height marks its foot up; a foot coming down within 0.5 of
// the ground stamps a footprint and its effect (within 0.5 of the terrain),
// rumbles a local player's pad (quiet music, moving under 3 s) and plays
// the footstep sound (quieter after 3 s of moving and under music). The
// time moving counts while the body has speed.
void MAMech::updateFootfallSounds() {
    MoeEntity* p = parent();
    const std::int32_t port = isPlayerExactly(p) ? player_access::port(p) : -1;
    if (m_leftAnkle == nullptr || m_rightAnkle == nullptr) // OpenMA: the original assumes both ankles
        return;
    const Vec3 left = m_leftAnkle->worldPosition();
    const engine::MoeMotionState& s = m_body->state();
    const float groundY = s.groundHeight;
    const X87 terrain = MATerrain::getHeight(s.position); // MA 0x000de590
    const float leftUp = static_cast<float>((static_cast<X87>(left.y) - s.position.y) - m_leftAnkleRest);
    const float aboveGround = static_cast<float>(static_cast<X87>(s.position.y) - groundY);
    const float aboveTerrain = static_cast<float>(static_cast<X87>(s.position.y) - terrain);
    std::int32_t music = 0;
    if (Game* game = GameOptions::get().game())   // +0x124, MA 0x000cbdc0
        music = game->musicController()->level(); // MA 0x000c6eb0
    auto step = [&](const Vec3& at, SceneNode* ankle, std::int32_t& type, SceneNode*& fx,
                    std::uint32_t& end) {
        if (aboveTerrain <= kHalf) {
            stampFootprint(at, m_footprintRadius, m_body->state().heading);
            updateFootEffect(ankle, at, type, fx, end);
        }
        if (music < 1 && m_movingTime < kStepSeconds && port > -1 && playerRumbleOn() && isVibrationEnabled())
            if (input::InputLayer* input = World::inputLayer())
                input->rumble().start(port, input::Rumble::kRight, 0.35f, 60, false,
                                      gameTimeMs()); // (1, 0.35, 10, 60, 0)
        if (!m_footprintSound.empty()) {
            float volume = 1.0f;
            if (m_movingTime > kStepSeconds)
                volume = kQuietStep;
            if (music != 0)
                volume = static_cast<float>(static_cast<X87>(volume) * kQuietStep);
            if (ChatterBox* chatter = ChatterBox::get()) {
                const std::uint32_t handle =
                    chatter->playEvent(m_footprintSound, this, false); // MA 0x000d2060
                chatter->setEventVolumeScale(handle, volume);          // MA 0x000d12c0
            }
        }
    };
    if (leftUp > kTenth) {
        m_leftFootUp = true;
    } else if (m_leftFootUp && aboveGround <= kHalf) {
        m_leftFootUp = false;
        step(left, m_leftAnkle, m_leftFootFxType, m_leftFootFx, m_leftFootFxEnd);
    }
    const Vec3 right = m_rightAnkle->worldPosition();
    // The right foot's lift is compared unrounded (the listing stores only the left's).
    if ((static_cast<X87>(right.y) - m_body->state().position.y) - m_rightAnkleRest > kTenth) {
        m_rightFootUp = true;
    } else if (m_rightFootUp && aboveGround <= kHalf) {
        m_rightFootUp = false;
        step(right, m_rightAnkle, m_rightFootFxType, m_rightFootFx, m_rightFootFxEnd);
    }
    if (physicsBody()->state().getSpeed() == 0.0)
        m_movingTime = 0.0f;
    else
        m_movingTime = static_cast<float>(frameDt() + m_movingTime);
}

// MA 0x000f27d0: outside shallow water and waterways the leaves (after a
// tree collision) or the dust; in them the splash. A running effect of the
// same kind is fed (emission 25, 5 or 10) for another 300 or 600 ms; a new
// kind replaces it (300 or 1000 ms).
void MAMech::updateFootEffect(SceneNode* ankle, const Vec3& position, std::int32_t& type, SceneNode*& effect,
                              std::uint32_t& endMs) {
    MATerrainInfo* info = MATerrainInfo::get();
    if (info == nullptr)
        return;
    auto rate = [&effect](float r) {
        if (effect != nullptr) // OpenMA: the original assumes the effect
            engine::mgfx::SceneNode::from(effect)->setEmissionRate(r); // MA 0x0020e440
    };
    const std::uint32_t now = gameTimeMs();
    if (!info->isInZone(0, 3, position.x, position.z) != 0 &&
        !info->isInZone(0, 5, position.x, position.z) != 0) {
        if (m_treeCollided) {
            if (type == kLeavesFx) {
                endMs = now + 300;
                rate(25.0f);
            } else {
                type = kLeavesFx;
                endMs = now + 300;
                onTreeCollide(ankle, type, effect);
            }
            m_treeCollided = false;
            return;
        }
        if (type == kDustFx) {
            endMs = now + 300;
            rate(5.0f);
            return;
        }
        type = kDustFx;
        endMs = now + 300;
    } else {
        if (type == kWaterFx) {
            endMs = now + 600;
            rate(10.0f);
            return;
        }
        type = kWaterFx;
        endMs = now + 1000;
    }
    onTreeCollide(ankle, type, effect);
}

// MA 0x000f0610 MAMech::OnTreeCollide(node, kind, effect): the running effect
// detached and destroyed; the leaves (kind 0x400, raised 5 above the
// ankle) or the zone channel's effect started on the ankle.
void MAMech::onTreeCollide(SceneNode* node, std::int32_t zone, SceneNode*& effect) {
    MATerrainInfo* info = MATerrainInfo::get(); // the answer used for the channel's effect only
    if (effect != nullptr) {
        effect->detach();      // slot 2
        effect->destroyTree(); // slot 4
        effect = nullptr;
    }
    ResourceCache* cache = World::get().resourceCache();
    if (cache == nullptr) // OpenMA: none before the World loads
        return;
    if (zone == kLeavesFx)
        effect = cache->instantiateEffect(kLeafScatter); // MA 0x000fc680
    else
        effect = cache->instantiateEffect(info->effectPath(zone)); // MA 0x0013ba00
    if (effect == nullptr)
        return;
    if (node != nullptr)        // OpenMA: the original assumes the ankle
        node->addChild(effect); // slot 1
    if (zone == kLeavesFx)
        effect->setPosition(Vec3{0.0f, 5.0f, 0.0f}); // slot 12
    engine::mgfx::SceneNode::from(effect)->start();  // MA 0x0020e340
}

// MA 0x000f41e0: the scene's hits of a downward ray 30 long from the
// position (this mech's model skipped): the first owner that is a road, a
// corporal or the terrain.
MoeEntity* MAMech::findFootprintSurface(const Vec3& position) {
    engine::SceneMgr* scene = World::get().sceneMgr();
    if (scene == nullptr)
        return nullptr;
    Ray ray;
    ray.set(position, Vec3{0.0f, -1.0f, 0.0f});
    engine::SceneQuery query;
    query.initRay(ray, 30.0f); // MA 0x00051f70
    query.exclude = m_node;
    query.type = 2;
    std::list<engine::SceneQueryResult> hits;
    if (!scene->sphereQuery(query, hits)) // MA 0x0004b7d0
        return nullptr;
    for (const engine::SceneQueryResult& r : hits) {
        if (r.node == nullptr)
            continue;
        auto* owner = static_cast<MoeEntity*>(r.node->owner());
        if (owner == nullptr)
            continue;
        if (owner->isKindOf(classId("MARoad")) || owner->isKindOf(classId("MACorporal")) ||
            owner->isKindOf(classId("MATerrain")))
            return owner;
    }
    return nullptr;
}

// MA 0x000f4460 MAMech::StampFootprint(position, radius, heading): with the
// footprint's material, on the surface under the position (DecalMgr).
void MAMech::stampFootprint(const Vec3& position, float radius, float heading) {
    Ray ray;
    ray.set(position, Vec3{0.0f, -1.0f, 0.0f});
    if (m_footprintMat == nullptr)
        return;
    MoeEntity* surface = findFootprintSurface(position);
    if (surface != nullptr)
        (void)DecalMgr::get()->stampManaged(ray, surface,
                                            static_cast<engine::mgMaterialBase*>(m_footprintMat), radius,
                                            heading); // MA 0x000cc060, 0x00182be0
}

} // namespace ma::game
