#pragma once

// MAMech, the player's and the AI's 'Mech (MoeClassInfo 0x0034c33c, 0xa18
// bytes, primary vtable 0x002fda50 with 59 slots, scene node observer
// 0x002fda38 at +0x98, message receiver 0x002fda40 at +0x24, property
// interface 0x002fda48 at +0x20; unit G05, local/re/maps/mech.md 5,
// gameobj.md 6.1): an MAMover with the location armour (MechArmor), a torso
// that turns on its own physics body, jump jets and air control, heat,
// terrain zones (water and lava), animation-driven ground speed, falls and
// hit reactions, footfalls, the sun-shadow dimming and the embedded AI brain
// (MAMechAIBrain at +0x5a0, unit G11).
//
// Slots it keeps: 0, 5, 6, 8, 12, 13, 15, 19 and 22-29, 31-33, 37, 39, 40
// from MACorporal and MAMover (slot 44 is MAMover's SetTurn). Slot 3 is MA
// 0x00137910, an /OPT:ICF copy of MACorporal::IsValidParent filed with unit
// G10 (inherited). Slots 16-18 (MA 0x000fba20 DeclareAttributes, 0x000f5520
// SetAttribute, 0x000f1750 GetAttribute) are the editor's and not ported.

#include "core/Geometry.h"
#include "core/Math.h"
#include "engine/ai/MoePath.h"
#include "engine/physics/MoePhysicsBody.h"
#include "game/mech/MAMessages.h"
#include "game/mech/MAMover.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ma::engine {
class AnimNode;
class OBBVolume;
class SceneNode;
} // namespace ma::engine

namespace ma::game {

class MechArmor;

// The 'Mech types (MechOrdinalType, +0x4bc) the code tests.
namespace mech_type {
inline constexpr std::int32_t Default = 12;      // the constructor's
inline constexpr std::int32_t FallsForward = 14; // ChooseFallDirection: always forward
inline constexpr std::int32_t NoKnockdown21 = 21;
// Type 22: no kill credit, its defense (slot 43) destroys it, no fall
// effect, no knockdown, the animation fallbacks (UpdateAnimPlaybackRate).
inline constexpr std::int32_t Special22 = 22;
} // namespace mech_type

// The 26 animations of a 'Mech (MA 0x0034bf28, 26 entries of 40 bytes,
// local/re/maps/mech.md 5.6): the animation's name in the model, the
// property key of the 'Mech's natural speed for it, the ground speed band (a
// percentage of the maximum speed, min and max), the table's natural speed
// (percent; 0 uses the 'Mech's), the leg set (1 normal, 2 left gimp, 3
// right gimp, 4 air and special), the direction (forward > 0, backward < 0)
// and three links to other entries (the transitions).
struct MechAnimInfo {
    const char* name;   // +0x00
    const char* key;    // +0x04
    float minPercent;   // +0x08
    float maxPercent;   // +0x0c
    float natural;      // +0x10
    std::int32_t legs;  // +0x14
    std::int32_t dir;   // +0x18
    std::int32_t link1; // +0x1c
    std::int32_t link2; // +0x20
    std::int32_t link3; // +0x24
};
inline constexpr int kMechAnimCount = 26;
const std::array<MechAnimInfo, kMechAnimCount>& mechAnimTable();

// The animation indices the code names.
namespace mech_anim {
inline constexpr std::int32_t Base = 0;
inline constexpr std::int32_t Walk = 1;
inline constexpr std::int32_t Run = 2;
inline constexpr std::int32_t StandWalk = 3;
inline constexpr std::int32_t LeftWalkStand = 4;
inline constexpr std::int32_t RightWalkStand = 5;
inline constexpr std::int32_t Back = 6;
inline constexpr std::int32_t StandBack = 7;
inline constexpr std::int32_t LeftBackStand = 8;
inline constexpr std::int32_t RightBackStand = 9;
inline constexpr std::int32_t LeftPoseGimp = 10;
inline constexpr std::int32_t LeftGimp = 11;
inline constexpr std::int32_t RightPoseGimp = 14;
inline constexpr std::int32_t RightGimp = 15;
inline constexpr std::int32_t Turn = 18;
inline constexpr std::int32_t LeftGimpTurn = 19;
inline constexpr std::int32_t RightGimpTurn = 20;
inline constexpr std::int32_t Jump = 21;
inline constexpr std::int32_t LandStand = 22;
inline constexpr std::int32_t LandForward = 23;
inline constexpr std::int32_t Getup = 24;
inline constexpr std::int32_t GetupRight = 25;
} // namespace mech_anim

class MAMech : public MAMover {
public:
    // MA 0x000f3cd0 MAMech::MAMech: the members as declared; the collision
    // type 2; the torso body's rotation limits from the torso settings and
    // its linear step frozen (+0x266); MoeEntity flag 0x8; the armour (0x7c
    // bytes from the "Moe\MoeEntity" heap in the original).
    MAMech();
    // MA 0x000f43b0 MAMech::Create (0xa18 bytes from the "Moe\MoeEntity" heap
    // in the original).
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x002fda50 --------------------------------------------
    // slot 1 (+0x04) MA 0x000f6b40 MAMech::`scalar deleting dtor', MA
    // 0x000f6a00 MAMech::~MAMech
    ~MAMech() override;
    // slot 2 (+0x08) MA 0x000f5420 MAMech::Validate
    bool validate(void* context, std::string& error) override;
    // slot 4 (+0x10) MA 0x000eecb0: "Mech".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x000f3990 MAMech::Update
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x000f4f10 MAMech::Activate (no Ghidra function; read
    // in the listing)
    bool activate() override;
    // slot 10 (+0x28) MA 0x000eec70 (named MAMech::Deactivate; OpenMA:
    // MAMech::OnRemove): the two cooling-steam effects stopped and removed,
    // then MACorporal's.
    void onRemove() override;
    // slot 11 (+0x2c) MA 0x000f6150 (named maybe_MAMech__OnRemove; OpenMA:
    // MAMech::Preload; filed as STLport by the plan's index and in no unit)
    bool preActivate() override;
    // slot 14 (+0x38) MA 0x000f63f0 MAMech::CopyFromTemplate
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x000eec30 MAMech::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x000ef960 (unnamed; OpenMA: MAMech::SyncModelToBody)
    bool syncModelToBody(std::uint32_t dtMs) override;
    // slot 30 (+0x78) MA 0x000f4870 (unnamed; OpenMA: MAMech::UpdateAfterStep)
    void updateAfterStep(std::uint32_t dtMs) override;
    // slot 34 (+0x88) MA 0x000eefb0 (unnamed): MACorporal's, then the brain
    // stops (+0x84 of the brain cleared).
    bool freezeSteer() override;
    // slot 35 (+0x8c) MA 0x000eef90 (unnamed): the brain runs while the steer
    // flag is set (read before MACorporal's toggle).
    void toggleSteer() override;
    // slot 36 (+0x90) MA 0x000ef440 (unnamed; OpenMA: MAMech::GetTargetPoint)
    bool getTargetPoint(Vec3& out) override;
    // slot 38 (+0x98) MA 0x000f2c90 MAMech::PreDamage
    void preDamage(const engine::MoeMsg& msg) override;
    // slot 41 (+0xa4) MA 0x000f2a90 MAMech::PostDamage
    void postDamage(const engine::MoeMsg& msg) override;
    // slot 42 (+0xa8) MA 0x000f41a0 (unnamed): the embedded brain (+0x5a0).
    MAAIBrain* brain() override { return m_brain.get(); }
    // slot 43 (+0xac) MA 0x000ef4f0 (named maybe_MAMech__ActivateSpecial;
    // OpenMA: MAMech::SetDefense)
    void setDefense(bool on, bool remote) override;
    // slot 45 (+0xb4) MA 0x000ef140 (unnamed): the throttle goes to slot 49 on
    // the ground, to slot 50 while thrusting.
    void setThrottle(float fraction) override;
    // slot 46 (+0xb8) MA 0x000ef160 (unnamed): the lateral input goes to slot
    // 51 on the ground, to slot 52 while thrusting.
    void slot46(float lateral) override;
    // slot 47 (+0xbc) MA 0x000ef4c0 (unnamed; OpenMA: SetJumpRecharge): on:
    // the jets recharge and are full; off: they do not and are empty.
    virtual void setJumpRecharge(bool on);
    // slot 48 (+0xc0) MA 0x000f3050 MAMech::OnProjectileHit(msg, projectile)
    virtual void onProjectileHit(const engine::MoeMsg& msg, engine::MoeEntity* projectile);
    // slot 49 (+0xc4) MA 0x000f0ec0 MAMech::SetThrottle (OpenMA:
    // setGroundThrottle, MAMover's slot 45 having the name)
    virtual void setGroundThrottle(float fraction);
    // slot 50 (+0xc8) MA 0x000f0f60 MAMech::SetJumpThrottle
    virtual void setJumpThrottle(float forward);
    // slot 51 (+0xcc) MA 0x000ef180 (unnamed): the air lateral input cleared.
    virtual void clearAirLateral(float unused);
    // slot 52 (+0xd0) MA 0x000ef190 (named maybe_MAMech__SetAirLateralInput)
    virtual void setAirLateral(float lateral);
    // slot 53 (+0xd4) MA 0x000f06d0 MAMech::SetBodyTurn(rate, torsoRate)
    virtual void setBodyTurn(float rate, bool torsoRate);
    // slot 54 (+0xd8) MA 0x000f0fb0 MAMech::SetTorsoAim(rate, heading)
    virtual void setTorsoAim(float rate, float heading);
    // slot 55 (+0xdc) MA 0x000f0d60 MAMech::SetJumpJets(on): whether thrusting.
    virtual bool setJumpJets(bool on);
    // slot 56 (+0xe0) MA 0x000ef1a0 (unnamed): both air inputs cleared.
    virtual void clearAirInputs();
    // slot 57 (+0xe4) MA 0x000f41b0 (unnamed): thrusting (+0x506).
    virtual bool isThrusting() const { return m_thrusting; }
    // slot 58 (+0xe8) MA 0x000f41c0 (unnamed): airborne from a jump (+0x505).
    virtual bool isJumping() const { return m_jumping; }

    // --- message receiver (+0x24, vtable 0x002fda40) -------------------------
    // slot 0 MA 0x000f2a60 MAMech::HandleMessage: destroyed messages (0x66)
    // go to OnDestroyedMsg, the others to MACorporal's.
    void handleMessage(engine::MoeMsg& msg) override;

    // --- property interface (+0x20, vtable 0x002fda48) -----------------------
    // slot 0 MA 0x000f6b60 MAMech::SaveProperties
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x000f8f20 MAMech::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- scene node observer (+0x98, vtable 0x002fda38) ----------------------
    // slot 0 MA 0x000f41d0 (the thunk to the deleting destructor); slot 1 is
    // MACorporal's Notify.

    // --- non-virtual -------------------------------------------------------------
    // MA 0x000eecf0 MAMech::PlayHitReaction(light)
    void playHitReaction(bool light);
    // MA 0x000eee80 (unnamed; OpenMA: GimpAnimation): a walk animation index
    // mapped to the gimp set of a lost leg.
    std::int32_t gimpAnimation(std::int32_t anim) const;
    // MA 0x000eeef0 MAMech::GetAnimationIndex: the playing primary
    // animation's index among the 26, 0 when none.
    std::int32_t animationIndex() const;
    // MA 0x000eef70 (unnamed; OpenMA: FindTorsoNode): the torso node from the
    // modifier tree's MAModSubObjectState with bit 0 of its +0xe0 flags.
    void findTorsoNode();
    // MA 0x000eef30 MAMech::FindTorsoNodeCallback
    static bool findTorsoNodeCallback(engine::MoeEntity& entity, MAMech& mech);
    // MA 0x000ef020 (unnamed): the resource (0-7) is in use (MAResourceUpdate)
    bool resourceInUse(std::int32_t type) const;
    // MA 0x000ef030 MAMech::SetResourceZoneFlag(type, inUse)
    void setResourceInUse(std::int32_t type, bool inUse);
    // MA 0x000ef050 MAMech::SetHeat(heat)
    void setHeat(float heat);
    // MA 0x000ef110 (unnamed; OpenMA: SetControlInputs)(jump, forward,
    // lateral): what the brain and the network give ApplyControlInputs.
    void setControlInputs(bool jump, float forward, float lateral);
    // MA 0x000ef5c0 MAMech::PlayerRumbleOn: the MAPlayer parent's +0xc2
    // (local), true without one.
    bool playerRumbleOn() const;
    // MA 0x000ef5f0 MAMech::GetPlayerPort: the MAPlayer parent's port, -1.
    std::int32_t playerPort() const;
    // MA 0x000ef620 (unnamed; OpenMA: PlayerIndex): the index (+0xa8) of an
    // executing MAPlayer parent (kind of), -1.
    std::int32_t playerIndex() const;
    // MA 0x000ef660 (unnamed), a traversal callback: the first mech of type
    // 22 gives its template id.
    static bool findSpecialMechTemplateCB(engine::MoeEntity& entity, std::uint32_t& out);
    // MA 0x000ef690 (unnamed): the template id of the level's type-22 mech.
    static std::uint32_t specialMechTemplate();
    // OpenMA, the soft relaunch (which stands in for XLaunchNewImage): the
    // byte 0x00387ec4 that PreActivate sets once per process after preloading
    // that mech in a multiplayer game, cleared as a new process finds it.
    static void forgetSpecialMechPreload();
    // MA 0x000ef6c0 (unnamed; OpenMA: FindVolumeNode): the first node of the
    // tree (pre-order over all children) that has bounds and its own volume
    // and is not marked volume-less.
    static engine::SceneNode* findVolumeNode(engine::SceneNode* node);
    // MA 0x000ef730 (named maybe_MAMech__DebugDraw; OpenMA:
    // MAMech::UpdateSunShadow): while shadows are on, a ray towards the
    // level's directional light every tenth frame decides whether the mech
    // stands in shadow, and its render state's scale fades by 0.1 a frame.
    void updateSunShadow();
    // MA 0x000efbf0 MAMech::StartFall(destroyed)
    void startFall(bool destroyed);
    // MA 0x000efff0 (unnamed; OpenMA: Fall)(direction): StartFall(false)
    // unless already falling, fallen or getting up.
    void fall(std::int32_t direction);
    // MA 0x000f0030 (named maybe_MAMech__UpdateAnimationState)
    void updateAnimationState();
    // MA 0x000f00e0 (unnamed; OpenMA: EndFall): drive back on, the rotation
    // limits restored, steering to an angle off for a player's or a frozen
    // mech.
    void endFall();
    // MA 0x000f01e0 (unnamed; OpenMA: WantedAnimation): the animation the
    // body's motion asks for.
    std::int32_t wantedAnimation() const;
    // MA 0x000f02f0 (unnamed; OpenMA: UpdateTurnAnimSpeed): the turn
    // animations' rate from the yaw rate.
    void updateTurnAnimSpeed();
    // MA 0x000f04a0 (unnamed; OpenMA: UpdateAnkleTwist): the ankles' twist
    // while turning in place, each foot holding its heading while planted.
    void updateAnkleTwist();
    // MA 0x000f0610 MAMech::OnTreeCollide(node, zone, effect)
    void onTreeCollide(engine::SceneNode* node, std::int32_t zone, engine::SceneNode*& effect);
    // MA 0x000f0780 MAMech::BodyCheckBuilding(building, impact)
    void bodyCheckBuilding(engine::MoeEntity* building, engine::MoeImpactInfo& impact);
    // MA 0x000f0960 MAMech::UpdateLegDamageSpeed
    void updateLegDamageSpeed();
    // MA 0x000f09f0 MAMech::GetTorsoTwist: the torso body's heading, 0
    // without a torso.
    X87 torsoTwist() const;
    // MA 0x000f0a10 MAMech::IsVibrationEnabled
    bool isVibrationEnabled() const;
    // The same with `self` as ECX: the barrels call it with their parent, the
    // weapon group (MA 0x00109240 and others, unit G08); it reads only that
    // object's parent.
    static bool isVibrationEnabledFor(const engine::MoeEntity* self);
    // MA 0x000f0a80 MAMech::ComputeAirControl(out)
    void computeAirControl(Vec3& out) const;
    // MA 0x000f0b40 (unnamed; OpenMA: HasMoveInput): FastLength3 of the input
    // is not 0.
    static bool hasMoveInput(const Vec3& input);
    // MA 0x000f0b70 MAMech::UpdateHeat
    void updateHeat();
    // MA 0x000f1110 (named maybe_MAMech__ComputeJumpReference): the peak
    // height a jump of `fuel` seconds reaches (simulated in 0.05 s steps),
    // the time to it in `timeOut`.
    X87 computeJumpReference(float fuel, float* timeOut) const;
    // MA 0x000f1290 MAMech::UpdateTerrainZone(position)
    void updateTerrainZone(const Vec3& position);
    // MA 0x000f1540 MAMech::ComputeStompDamage(target)
    X87 computeStompDamage(engine::MoeEntity* target) const;
    // MA 0x000f15d0 MAMech::Stomp(target)
    void stomp(engine::MoeEntity* target);
    // MA 0x000f2000 (named maybe_MAMech__FindModelVariant; OpenMA:
    // FindHitBox): the OBB part of the first volume node's compound volume.
    static engine::OBBVolume* findHitBox(engine::SceneNode* node);
    // MA 0x000f2050 (named maybe_MAMech__ChooseFallDirection)(impact
    // direction): 0 left, 1 right, 2 forward, 3 back.
    std::int32_t chooseFallDirection(const Vec3& direction) const;
    // MA 0x000f21b0 MAMech::TryGetUp
    void tryGetUp();
    // MA 0x000f22f0 (named maybe_MAMech__UpdateAnimPlaybackRate; OpenMA:
    // UpdateAnimState): the next animation (+0x7c0) from the wanted one and
    // the playing one.
    void updateAnimState();
    // MA 0x000f25f0 MAMech::ApplyAnimSpeed(speed, forward)
    void applyAnimSpeed(float speed, Vec3& forward);
    // MA 0x000f27d0 (unnamed; OpenMA: UpdateFootEffect)
    void updateFootEffect(engine::SceneNode* ankle, const Vec3& position, std::int32_t& type,
                          engine::SceneNode*& effect, std::uint32_t& endMs);
    // MA 0x000f2940 MAMech::OnDestroyedMsg
    void onDestroyedMsg(const engine::MoeMsg& msg);
    // MA 0x000f2cc0 (unnamed; OpenMA: RayHitsSelf)(ray, hitOut, ignore)
    bool rayHitsSelf(Ray& ray, engine::SceneNode*& hit, engine::SceneNode* ignore);
    // MA 0x000f2da0 MAMech::ApplyControlInputs
    void applyControlInputs();
    // MA 0x000f2e60 (named maybe_MAMech__ComputeTorsoLimits)
    void computeTorsoLimits(float rate, float& legsHeading, float& torsoHeading, float& torsoTurn,
                            std::uint32_t& dtMs);
    // MA 0x000f2fe0 (unnamed; OpenMA: UpdateHitBox): the hit box follows the
    // torso.
    void updateHitBox();
    // MA 0x000f3490 MAMech::UpdateJumpJets
    void updateJumpJets();
    // MA 0x000f37c0 MAMech::UpdateTorso
    void updateTorso();
    // MA 0x000f41e0 (unnamed; OpenMA: FindFootprintSurface)(position): the
    // road, corporal or terrain under the position.
    engine::MoeEntity* findFootprintSurface(const Vec3& position);
    // MA 0x000f4460 MAMech::StampFootprint(position, radius, heading)
    void stampFootprint(const Vec3& position, float radius, float heading);
    // MA 0x000f44e0 MAMech::UpdateFootfallSounds
    void updateFootfallSounds();
    // MA 0x000f4b90 MAMech::LoadSkinIni
    void loadSkinIni();
    // MA 0x000f4eb0 MAMech::GetMultiplayerSkinName(index): the skin "MP0n" /
    // "MPn" (index + 1).
    void setMultiplayerSkin(std::int32_t index);
    // MA 0x000f5f30 (named maybe__STL__template_fn_f5f30, in no unit;
    // OpenMA: ApplySkinToLimb): the limb's model path takes the skin's
    // directory in place of the model's.
    void applySkinToLimb(engine::MoeEntity* limb) const;

    // --- fields --------------------------------------------------------------------
    MechArmor* armor() const { return m_armor.get(); }
    bool running() const { return m_running; }                   // MA 0x000eecc0
    void setRunning(bool running);                               // MA 0x000eecd0
    float turnRate() const { return m_baseTurnRate; }            // +0x228
    float torsoMaxSpeed() const { return m_torsoMaxSpeed; }      // +0x4b4 (SetBodyTurn's torso rate)
    bool hasTorso() const { return m_torsoNode != nullptr; }     // +0x4b0
    engine::SceneNode* torsoNode() const { return m_torsoNode; } // +0x4b0
    engine::MoePhysicsBody& torsoBody() { return m_torsoBody; }  // +0x23c
    void clearTorsoTurn();                                       // +0x2c0, +0x304
    std::int32_t mechType() const { return m_mechType; }         // +0x4bc
    // The fields the AI brain reads (unit G11): +0x520, +0x524 (the brain's
    // MoveTo writes it too), +0x568 and +0x7c8.
    float jumpMaxForward() const { return m_jumpMaxForward; }   // +0x520
    float jumpLimiter() const { return m_jumpLimiter; }         // +0x524
    void setJumpLimiter(float v) { m_jumpLimiter = v; }         // +0x524
    float jumpPeakHeight() const { return m_jumpPeakHeight; }   // +0x568
    float animWalkPercent() const { return m_animWalkPercent; } // +0x7c8
    bool moveInput() const { return m_moveInput; }              // +0x52c
    void setMoveInput(bool on) { m_moveInput = on; }            // +0x52c
    float fuel() const { return m_fuel; }                       // +0x50c
    void setFuel(float fuel) { m_fuel = fuel; }                 // +0x50c
    float jumpDuration() const { return m_jumpDuration; }       // +0x514
    float movingTime() const { return m_movingTime; }           // +0x500
    float heatMax() const { return m_heatMaxEffective; }        // +0x590
    float heat() const { return m_heat; }                       // +0x598
    std::int32_t heatPercent() const { return m_heatPercent; }  // +0x59c
    // +0x9a8: the UID of the anti-missile effect the mech's barrel fired
    // (unit G09's MAProjectile sets it when it spawns the effect); while it
    // is set the mech's anti-missile barrels hold fire, and a seeking missile
    // fired at the mech goes for it instead (unit G08's MABarrel).
    std::uint32_t antiMissileEffectUid() const { return m_antiMissileEffectUid; }
    void setAntiMissileEffectUid(std::uint32_t uid) { m_antiMissileEffectUid = uid; }
    bool leftLegGimp() const { return m_leftLegGimp; }   // +0x8a4
    bool rightLegGimp() const { return m_rightLegGimp; } // +0x8a5
    void clearLegGimps() { m_leftLegGimp = m_rightLegGimp = false; }
    bool turnLocked() const { return m_turnLocked; } // +0x8a6
    // +0x8ac, +0x8ad, +0x8ae: falling, the getup animation playing, getting up.
    bool isDown() const { return m_falling || m_gettingUpAnim || m_gettingUp; }
    bool deathWaitActive() const { return m_deathWaitActive; }    // +0x8ec
    std::uint32_t leftArmLimb() const { return m_leftArmLimb; }   // +0x970
    std::uint32_t rightArmLimb() const { return m_rightArmLimb; } // +0x974
    const std::string& skin() const { return m_skin; }            // +0x9ac
    void setSkin(const std::string& skin) { m_skin = skin; }      // +0x9ac
    float aiMaxFireSpeed() const { return m_aiMaxFireSpeed; }     // +0x794
    // The AI tunables the attack states read (unit G12).
    float aiJumpJetEvade() const { return m_aiJumpJetEvade; }         // +0x570
    float aiJumpJetPause() const { return m_aiJumpJetPause; }         // +0x574
    float aiJumpJetDamage() const { return m_aiJumpJetDamage; }       // +0x578
    float aiJumpJetOver() const { return m_aiJumpJetOver; }           // +0x57c
    float aiJumpJetOverPause() const { return m_aiJumpJetOverPause; } // +0x580
    bool aiSlowToFire() const { return m_aiSlowToFire; }              // +0x790
    float aiAtSpeedTime() const { return m_aiAtSpeedTime; }           // +0x798
    float aiEvasionArc() const { return m_aiEvasionArc; }             // +0x79c
    bool aiEvasionShot() const { return m_aiEvasionShot; }            // +0x7a0
    bool aiEvasionRun() const { return m_aiEvasionRun; }              // +0x7a1
    float aiWeaponChange() const { return m_aiWeaponChange; }         // +0x588
    std::int32_t animHandle(std::int32_t i) const { return m_animHandles[static_cast<std::size_t>(i)]; }
    float animNaturalSpeed(std::int32_t i) const { return m_animNaturalSpeed[static_cast<std::size_t>(i)]; }

private:
    // The model node as an animation node (the original reads its animation
    // interface at +0x160 directly); null when the model is none.
    engine::AnimNode* animModel() const;
    // OpenMA: the playing primary animation's index the way the functions
    // that inline GetAnimationIndex search (26 when not found, see each use).
    std::int32_t findPlayingAnim(std::int32_t notFound) const;

    std::unique_ptr<MechArmor> m_armor; // +0x1e4
    bool m_wasRunning = false;          // +0x1e8 the running flag before the last change
    bool m_running = false;             // +0x1e9 the throttle is at 70 % or more
    engine::MoePath m_path;             // +0x1ec (0x20 bytes; the brain's)
    std::string m_footprintMaterial = "/tmpDev/footprint/footprint.mat"; // +0x20c MechFootprintDecal
    std::string m_footprintSound;                                        // +0x218 MechFootprintSound
    float m_footprintRadius = 2.2f;                                      // +0x224 MechFootprintRadius
    float m_baseTurnRate = 50.0f;             // +0x228 the body's maximum rotation speed (the template's)
    float m_torsoAimRate = 0;                 // +0x22c
    float m_torsoAimTarget = 0;               // +0x230
    float m_torsoAimPrevTarget = 0;           // +0x234
    bool m_torsoAimPending = false;           // +0x238
    bool m_notifyGroupPending = false;        // +0x239 (NotifyWeaponGroupSelected once the mech is up again)
    engine::MoePhysicsBody m_torsoBody;       // +0x23c (0x274 bytes)
    engine::SceneNode* m_torsoNode = nullptr; // +0x4b0
    float m_torsoMaxSpeed = 60.0f;            // +0x4b4 MaxSpeedTorsoRotation
    float m_torsoMaxAccel = 1000.0f;          // +0x4b8 MaxAccelTorsoRotation
    std::int32_t m_mechType = mech_type::Default; // +0x4bc MechOrdinalType
    std::array<bool, 8> m_resourceInUse{};        // +0x4c0 (MAResourceUpdate's types; 7: the jump jets)
    bool m_unknown4c8 = false;                    // +0x4c8 (no reader found)
    engine::SceneNode* m_leftAnkle = nullptr;     // +0x4cc "lankle"
    engine::SceneNode* m_rightAnkle = nullptr;    // +0x4d0 "rankle"
    std::int32_t m_leftAnkleBone = 0;             // +0x4d4
    std::int32_t m_rightAnkleBone = 0;            // +0x4d8
    bool m_leftFootLocked = false;                // +0x4dc
    bool m_rightFootLocked = false;               // +0x4dd
    float m_rightAnkleTwist = 0;                  // +0x4e0
    float m_leftAnkleTwist = 0;                   // +0x4e4
    float m_leftFootHeading = 0;                  // +0x4e8
    float m_rightFootHeading = 0;                 // +0x4ec
    bool m_leftFootUp = false;                    // +0x4f0
    bool m_rightFootUp = false;                   // +0x4f1
    float m_leftAnkleRest = 0;                    // +0x4f4 (not set by the constructor)
    float m_rightAnkleRest = 0;                   // +0x4f8 (not set by the constructor)
    void* m_footprintMat = nullptr;               // +0x4fc the footprint's material (Renderer slot 14)
    float m_movingTime = 0;                       // +0x500 seconds since the body started moving
    bool m_jumpRecharge = false;                  // +0x504
    bool m_jumping = false;                       // +0x505 airborne from a jump
    bool m_thrusting = false;                     // +0x506
    bool m_justLanded = false;                    // +0x507
    bool m_jetEffectsOn = false;                  // +0x508
    float m_fuel = 0;                             // +0x50c JumpjetDuration's seconds left
    float m_jumpChargeRate = 3.0f;                // +0x510 JumpjetChargeRate
    float m_jumpDuration = 10.0f;                 // +0x514 JumpjetDuration
    float m_jumpForce = 14.0f;                    // +0x518 JumpjetForce
    float m_jumpMaxLateral = 40.0f;               // +0x51c JumpjetMaxLeftRightSpeed
    float m_jumpMaxForward = 40.0f;               // +0x520 JumpjetMaxForwardBackSpeed
    float m_jumpLimiter = 1.0f;                   // +0x524 JumpjetLimiter
    float m_zoneJumpScale = 1.0f;                 // +0x528 the terrain zone's Jump / 100
    bool m_moveInput = false;                     // +0x52c the stick moves the mech
    Vec3 m_lastAllowedPosition;                   // +0x530
    float m_groundedHeight = 0;                   // +0x53c the body's y when last on the ground
    std::uint32_t m_unknown540 = 0;               // +0x540 (no reader found)
    std::uint32_t m_unknown544 = 0;               // +0x544 (no reader found)
    float m_airLateral = 0;                       // +0x548
    float m_airForward = 0;                       // +0x54c
    float m_thrustInput = 0;                      // +0x550
    float m_gravity = 0;                          // +0x554 the body's gravity y at activation
    bool m_jumpInput = false;                     // +0x558
    float m_lateralInput = 0;                     // +0x55c
    float m_forwardInput = 0;                     // +0x560
    std::uint32_t m_unknown564 = 0;               // +0x564 (no reader found)
    float m_jumpPeakHeight = 0;                   // +0x568
    float m_jumpPeakTime = 0;                     // +0x56c
    float m_aiJumpJetEvade = 0;                   // +0x570 JumpJetEvade
    float m_aiJumpJetPause = 0;                   // +0x574 JumpJetPause
    float m_aiJumpJetDamage = 100.0f;             // +0x578 JumpJetDamage
    float m_aiJumpJetOver = 0;                    // +0x57c JumpJetOver
    float m_aiJumpJetOverPause = 0;               // +0x580 JumpJetOverPause
    bool m_remoteMoveInput = false;               // +0x584 (not set by the constructor; the network's)
    float m_aiWeaponChange = 0;                   // +0x588 AIWeaponChange
    float m_heatMax = 20.0f;                      // +0x58c HeatMax
    float m_heatMaxEffective = 20.0f;             // +0x590 HeatMax * the difficulty's row 6
    float m_heatCoolRate = 2.0f;                  // +0x594 HeatCoolRate
    float m_heat = 0;                             // +0x598 HeatCurrent
    std::int32_t m_heatPercent = 0;               // +0x59c
    std::unique_ptr<MAAIBrain> m_brain;           // +0x5a0 MAMechAIBrain (0x1f0 bytes embedded; unit G11)
    bool m_aiSlowToFire = false;                  // +0x790 SlowToFire
    float m_aiMaxFireSpeed = 0;                   // +0x794 MaxFireSpeed
    float m_aiAtSpeedTime = 0.01f;                // +0x798 AtSpeedTime
    float m_aiEvasionArc = 50.0f;                 // +0x79c EvasionArc
    bool m_aiEvasionShot = false;                 // +0x7a0 EvasionShot
    bool m_aiEvasionRun = false;                  // +0x7a1 EvasionRun
    float m_torsoBaseMaxSpeed = 0;           // +0x7a4 the torso body's maximum rotation speed at activation
    float m_bodyBaseMaxRotSpeed = 0;         // +0x7a8 the body's at activation
    float m_bodyBaseMaxRotAccel = 0;         // +0x7ac the body's at activation
    engine::MoeEntity* m_sunLight = nullptr; // +0x7b0 the level's MADirectionalLight
    bool m_inShadow = false;                 // +0x7b4
    float m_zoneSpeedScale = 1.0f;           // +0x7b8 the terrain zone's Speed / 100
    float m_zoneDamage = 0;                  // +0x7bc accumulated zone damage
    std::int32_t m_animState = 0;            // +0x7c0 the animation to play next
    float m_animStandPercent = 0.05f;        // +0x7c4 AnimationStandPercentage
    float m_animWalkPercent = 0.3f;          // +0x7c8 AnimationWalkPercentage
    float m_animTurnPercent = 0.1f;          // +0x7cc AnimationTurnPercentage
    float m_animBackPercent = 0.1f;          // +0x7d0 AnimationBackPercentage
    std::array<float, kMechAnimCount> m_animNaturalSpeed;     // +0x7d4 (1.0 each; the table's keys)
    std::array<std::int32_t, kMechAnimCount> m_animHandles{}; // +0x83c
    bool m_leftLegGimp = false;                               // +0x8a4
    bool m_rightLegGimp = false;                              // +0x8a5
    bool m_turnLocked = false;                                // +0x8a6 landing or getting up: no turning
    float m_getUpTime = 0;                                    // +0x8a8 (not set by the constructor)
    bool m_falling = false;                                   // +0x8ac
    bool m_gettingUpAnim = false;                             // +0x8ad the getup animation plays
    bool m_gettingUp = false;                                 // +0x8ae
    bool m_fallDestroyed = false;                             // +0x8af the fall is the death fall
    float m_savedMaxRotSpeed = 0;                             // +0x8b0 the body's before the fall
    float m_savedMaxRotAccel = 0;                             // +0x8b4
    float m_knockdownChance = 0;                              // +0x8b8 KnockdownChance (percent)
    std::int32_t m_fallCount = 0;                             // +0x8bc
    std::int32_t m_fallDirection = 0;            // +0x8c0 (not set by the constructor; 2 at activation)
    bool m_rotateDuringFall = true;              // +0x8c4 RotateDuringFall
    float m_collisionMult = 0;                   // +0x8c8 CollisionMult
    float m_fallRotateAccelRight = 90.0f;        // +0x8cc FallRotateAccelRight
    float m_fallRotateSpeedRight = 90.0f;        // +0x8d0 FallRotateSpeedRight
    float m_fallRotateAccelLeft = 90.0f;         // +0x8d4 FallRotateAccelLeft
    float m_fallRotateSpeedLeft = 90.0f;         // +0x8d8 FallRotateSpeedLeft
    float m_fallRotateAccelBack = 180.0f;        // +0x8dc FallRotateAccelBack
    float m_fallRotateSpeedBack = 180.0f;        // +0x8e0 FallRotateSpeedBack
    float m_deathWait = 5.0f;                    // +0x8e4 MechDeathWait (seconds)
    float m_deathWaitEnd = 0;                    // +0x8e8
    bool m_deathWaitActive = false;              // +0x8ec
    float m_lastStompTime = 0;                   // +0x8f0 (not set by the constructor)
    MADestroyedMsg m_destroyedMsg;               // +0x8f4 (0x6c bytes) the message that felled the mech
    bool m_postFallPending = false;              // +0x960
    float m_postFallTime = 0;                    // +0x964
    std::int32_t m_postFallDelay = 0;            // +0x968 PostFallDestructionDelay (ms)
    std::uint32_t m_postFallEffect = 0;          // +0x96c PostFallDestructionEffect
    std::uint32_t m_leftArmLimb = 0;             // +0x970 MechLeftArmLimb
    std::uint32_t m_rightArmLimb = 0;            // +0x974 MechRightArmLimb
    bool m_hitFront = false;                     // +0x978
    bool m_hitBack = false;                      // +0x979
    bool m_hitLeft = false;                      // +0x97a
    bool m_hitRight = false;                     // +0x97b
    float m_hitWeight = 0;                       // +0x97c (1 at activation)
    float m_hitSpeed = 0;                        // +0x980 (1 at activation)
    bool m_treeCollided = false;                 // +0x984
    engine::SceneNode* m_leftFootFx = nullptr;   // +0x988
    engine::SceneNode* m_leftSteamFx = nullptr;  // +0x98c
    std::int32_t m_leftFootFxType = -2;          // +0x990
    std::uint32_t m_leftFootFxEnd = 0;           // +0x994
    engine::SceneNode* m_rightFootFx = nullptr;  // +0x998
    engine::SceneNode* m_rightSteamFx = nullptr; // +0x99c
    std::uint32_t m_rightFootFxEnd = 0;          // +0x9a0
    std::int32_t m_rightFootFxType = -2;         // +0x9a4
    std::uint32_t m_antiMissileEffectUid = 0;    // +0x9a8 (see antiMissileEffectUid())
    std::string m_skin;                          // +0x9ac MechSkin
    std::string m_skinDir;                       // +0x9b8 the skin's directory (LoadSkinIni)
    std::string m_modelDir;                      // +0x9c4 the model's own directory (LoadSkinIni)
    // +0x9d0: the editor's skin choices (MA 0x000fb700, editor only), not kept.
    engine::OBBVolume* m_hitBox = nullptr; // +0x9d4 the model's box volume (its local box follows the torso)
    Obb m_hitBoxRest;                      // +0x9d8 (0x40 bytes) the box at activation
};

// The entity as an MAMech: null when it is none (exactly MAMech's class; a
// stand-in of a class not ported yet is none).
MAMech* asMech(engine::MoeEntity* entity);
const MAMech* asMech(const engine::MoeEntity* entity);

} // namespace ma::game
