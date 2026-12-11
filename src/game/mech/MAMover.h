#pragma once

// MAMover, a corporal with a driven body (MoeClassInfo 0x0034c51c, 0x1e4
// bytes, primary vtable 0x00300058 with 47 slots, scene node observer
// 0x0030003c at +0x98, message receiver 0x00300044 at +0x24, property
// interface 0x0030004c at +0x20; unit G07, local/re/maps/mech.md 4,
// vtables.md 5.2): the base of every unit (MAMech, MATank, MAVehicle,
// MAFlyer, MATurret, MAPerson, MAElemental) and of MAProjectile. It adds the
// AI's accuracy and engagement settings (read by the brains), the defensive
// system (a shield, the Null Signature cloak or the Target Jammer, timed by
// a duration and a recharge) and its sounds, and the brain hook (slot 42).
//
// Slots it keeps from MACorporal: 0, 4-6, 8, 12, 13, 15, 19, 21-37, 39, 40.
// Slot 2 is MA 0x0017ad30 and slot 10 MA 0x00126ca0, both /OPT:ICF copies
// of MACorporal's Validate and OnRemove filed with units G21 and G19 (it
// inherits them). Slots 16-18 (MA 0x00105760 DeclareAttributes, 0x00105df0
// SetAttribute, 0x00106320 GetAttribute) are the editor's and not ported;
// the receiver's slot 0 is MA 0x00130940, MACorporal::OnMessage's copy.

#include "core/Math.h"
#include "game/entity/MACorporal.h"

#include <cstdint>
#include <memory>

namespace ma::engine {
class SceneNode;
} // namespace ma::engine

namespace ma::game {

class MAAIBrain;
class MAGameState;

// MAMover's flag word (+0x188).
namespace mover_flag {
inline constexpr std::uint32_t AiEnabled = 0x1;        // m_bAIEnabled ("AI Enabled")
inline constexpr std::uint32_t OverrideEnable = 0x2;   // OverrideEnable ("Can Activate Self")
inline constexpr std::uint32_t Recharging = 0x4;       // the defense recharges until +0x1c0
inline constexpr std::uint32_t DefenseOn = 0x8;        // the defense is on until +0x1c0
inline constexpr std::uint32_t PowerDownPlayed = 0x10; // the power-down warning played
// MA 0x00105ca0 MAMover::MAMover: (flags & ~0xc) | 0x13 over a fresh object.
inline constexpr std::uint32_t ConstructorDefault = 0x13;
} // namespace mover_flag

// The defensive weapon types (DefenseType, +0x1bc).
namespace defense_type {
inline constexpr std::int32_t Shield = 1;        // the ShieldUID effect spawned around the mover
inline constexpr std::int32_t NullSignature = 2; // the cloak
inline constexpr std::int32_t Ams = 3;           // the AMS barrel (the loadout's charge)
inline constexpr std::int32_t TargetJammer = 4;
} // namespace defense_type

class MAMover : public MACorporal {
public:
    // MA 0x00105ca0 MAMover::MAMover: the members as declared; MoeEntity's
    // flag 0x8 cleared; collidable (MoeEntity's SetCollidable, then the
    // node's bits when there is a node).
    MAMover();
    // MA 0x00107040 MAMover::Create (0x1e4 bytes from the "Moe\MoeEntity"
    // heap in the original).
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x00300058 --------------------------------------------
    // slot 1 (+0x04) MA 0x00105dd0 MAMover::ScalarDeletingDtor, MA 0x00105710
    // (the destructor: the vtables restored, MACorporal's).
    ~MAMover() override;
    // slot 3 (+0x0c) MA 0x00105740 MAMover::IsValidParent: false without a
    // parent, else MACorporal's.
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 7 (+0x1c) MA 0x00107410 MAMover::Update: UpdateDefense, then
    // MACorporal's.
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x00107470 MAMover::Activate
    bool activate() override;
    // slot 11 (+0x2c) MA 0x00106870 (named MAEntityShared_OnRemove_106870;
    // OpenMA: MAMover::Preload): the shield template spawned and preloaded
    // as a check, then MACorporal's.
    bool preActivate() override;
    // slot 14 (+0x38) MA 0x00105aa0 MAMover::CopyFrom
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00105700 MAMover::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 38 (+0x98) MA 0x00105c30 MAMover::PreDamage: rubble's contact
    // damage first, then MACorporal's.
    void preDamage(const engine::MoeMsg& msg) override;
    // slot 41 (+0xa4) MA 0x001070f0 MAMover::PostDamage
    void postDamage(const engine::MoeMsg& msg) override;
    // slot 42 (+0xa8) MA 0x00105c20 (an ICF "return 0"): the mover's brain
    // (MAAIBrain, unit G11); MAMech MA 0x000f41a0, the MAFlyer family MA
    // 0x001113f0 override it.
    virtual MAAIBrain* brain() { return nullptr; }
    // slot 43 (+0xac) MA 0x00107320 (named MAMover::DeactivateDefense;
    // OpenMA: MAMover::SetDefense)(on, remote): see the definition. MAMech's
    // is MA 0x000ef4f0.
    virtual void setDefense(bool on, bool remote);
    // slot 44 (+0xb0) MA 0x001067d0 (unnamed; OpenMA: MAMover::SetTurn)(
    // fraction, unused): on the ground and not steering to an angle, the
    // body's yaw turn percent ftol(fraction * 100) (clamped).
    virtual void setTurn(float fraction, float unused);
    // slot 45 (+0xb4) MA 0x00106820 (unnamed; OpenMA: MAMover::SetThrottle)(
    // fraction): the same with the body's throttle percent.
    virtual void setThrottle(float fraction);
    // slot 46 (+0xb8) MA 0x00011b30 (no-op): the lateral (turn) input, a
    // float (MoverController::OnTurn MA 0x00184ff0 passes it; MAMech's MA
    // 0x000ef160 forwards it to its slot 51 or 52).
    virtual void slot46(float /*lateral*/) {}

    // --- property interface (+0x20, vtable 0x0030004c) -----------------------
    // slot 0 MA 0x00107570 MAMover::SaveProperties
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x00107fe0 MAMover::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- scene node observer (+0x98, vtable 0x0030003c) ----------------------
    // slot 0 MA 0x00105c90 (the thunk to the deleting destructor); slot 1 is
    // MACorporal's Notify.

    // --- non-virtual -------------------------------------------------------------
    // MA 0x00105bd0 (unnamed; OpenMA: SetBaseAccuracy): kept within [0, 100].
    void setBaseAccuracy(float accuracy);
    // MA 0x00106990 MAMover::UpdateCloak
    void updateCloak();
    // MA 0x00106ac0 MAMover::SpawnShield(on)
    void spawnShield(bool on);
    // MA 0x00106bf0 (unnamed; OpenMA: SetJammer)(on)
    void setJammer(bool on);
    // MA 0x00106cc0 MAMover::UpdateJammerPulse
    void updateJammerPulse();
    // MA 0x00106db0 MAMover::PlayDefensePowerUpSound
    void playDefensePowerUpSound();
    // MA 0x00106e00 MAMover::PlayDefensePowerDownSound
    void playDefensePowerDownSound();
    // MA 0x00106e60 MAMover::IsDefenseAboutToExpire: for the cloak and the
    // jammer, the end time less 1.5 s (cloak) or 1.85 s (jammer) is before
    // the game time.
    bool isDefenseAboutToExpire() const;
    // MA 0x00106ec0 (unnamed; OpenMA: DefenseMeter): the HUD's defense bar,
    // 0..1: see the definition.
    X87 defenseMeter();
    // MA 0x00106f90 (unnamed; OpenMA: PushOffBlocker)(sender): a blocked body
    // steering to an angle is pushed away, level, from a plain corporal or
    // building that damaged it.
    void pushOffBlocker(engine::MoeEntity* sender);
    // MA 0x00107170 (unnamed; OpenMA: SetCloak)(on)
    void setCloak(bool on);
    // MA 0x00107270 MAMover::UpdateDefense
    void updateDefense();
    // MA 0x00106910 (unnamed; OpenMA: HideLightsWhileCloaked)(node, cloaked):
    // the light (type 6) and effect (type 9) nodes of the tree are hidden
    // while cloaked and shown again after.
    static void hideLightsWhileCloaked(engine::SceneNode* node, bool cloaked);

    // --- fields --------------------------------------------------------------------
    std::uint32_t moverFlags() const { return m_moverFlags; }
    void setMoverFlags(std::uint32_t flags) { m_moverFlags = flags; }
    float baseAccuracy() const { return m_baseAccuracy; }
    float accuracyBonus() const { return m_accuracyBonus; }
    float accuracyTimeout() const { return m_accuracyTimeout; }
    float accuracyRadius() const { return m_accuracyRadius; }
    float accuracyOverrideRadius() const { return m_accuracyOverrideRadius; }
    float engageRadius() const { return m_engageRadius; }
    // +0x1a0 written directly by MAActionAttribute's "Engage Radius" (unit G29).
    void setEngageRadius(float radius) { m_engageRadius = radius; }
    float disengageRadius() const { return m_disengageRadius; }
    // +0x1a4 doubled with +0x1a0 by the brains on multiplayer maps (MA
    // 0x0018ac50, 0x0018acf0, unit G11).
    void setDisengageRadius(float radius) { m_disengageRadius = radius; }
    float preferredRange() const { return m_preferredRange; }
    float fireTime() const { return m_fireTime; }
    float fireDelay() const { return m_fireDelay; }
    float defenseDuration() const { return m_defenseDuration; }
    float defenseRechargeTime() const { return m_defenseRechargeTime; }
    std::int32_t defenseType() const { return m_defenseType; }
    // +0x1bc as a cloaking power-up sets it (MA 0x000ceee0, unit G21: 2).
    void setDefenseType(std::int32_t type) { m_defenseType = type; }
    float defenseEndTime() const { return m_defenseEndTime; }
    void setDefenseEndTime(float t) { m_defenseEndTime = t; }
    float cloakAlpha() const { return m_cloakAlpha; }
    void setCloakAlpha(float a) { m_cloakAlpha = a; }
    float cloakFloorBonus() const { return m_cloakFloorBonus; }
    void setCloakFloorBonus(float b) { m_cloakFloorBonus = b; }
    float shieldRadius() const { return m_shieldRadius; }
    std::uint32_t shieldUid() const { return m_shieldUid; }
    float jammerPulse() const { return m_jammerPulse; }
    bool jammerRising() const { return m_jammerRising; }

protected:
    std::uint32_t m_moverFlags = mover_flag::ConstructorDefault; // +0x188
    float m_baseAccuracy = 100.0f;                               // +0x18c BaseAccuracy
    float m_accuracyBonus = 0.0f;                                // +0x190 AccuracyBonus
    float m_accuracyTimeout = 0.0f;                              // +0x194 AccuracyTimeout
    float m_accuracyRadius = 20.0f;                              // +0x198 AccuracyRadius
    float m_accuracyOverrideRadius = 10.0f;                      // +0x19c AccuracyOverrideRadius
    float m_engageRadius = 0.0f;                                 // +0x1a0 EngageRadius
    float m_disengageRadius = 0.0f;                              // +0x1a4 DisengageRadius
    float m_preferredRange = 0.0f;                               // +0x1a8 PreferredRange
    float m_fireTime = 0.0f;                                     // +0x1ac FireTime
    float m_fireDelay = 0.0f;                                    // +0x1b0 FireDelay
    float m_defenseDuration = 0.0f;                              // +0x1b4 DefensiveDuration
    float m_defenseRechargeTime = 0.0f;                          // +0x1b8 DefenseRechargeTime
    std::int32_t m_defenseType = 0;                              // +0x1bc DefenseType
    float m_defenseEndTime = 0.0f;  // +0x1c0 the defense's (or the recharge's) end, game seconds
    float m_cloakAlpha = 0.5f;      // +0x1c4
    float m_cloakFloorBonus = 0.0f; // +0x1c8 added to the cloak's 0.03 floor (MAMech's heat)
    float m_shieldRadius = 0.0f;    // +0x1cc (not set by the constructor; Activate: the node's radius)
    std::uint32_t m_shieldUid = 0;  // +0x1d0 ShieldUID
    float m_jammerPulse = 1.0f;     // +0x1d4
    bool m_jammerRising = false;    // +0x1d8
    std::uint32_t m_unknown1dc = 0; // +0x1dc (no reader found)
    std::uint32_t m_unknown1e0 = 0; // +0x1e0 (no reader found)
};

// The entity as an MAMover: null when it is none.
MAMover* asMover(engine::MoeEntity* entity);

// MA 0x00107430 (unnamed; OpenMA: MAGameState::TrackUid, emitted among
// MAMover's code): the UID appended to the game state's tracked list
// (+0x9e4; MA 0x00181fe0 clears an entry). MAMover::Activate and MA
// 0x001682d0 (unit G29) call it.
void trackEntityUid(MAGameState& state, std::uint32_t uid);

} // namespace ma::game
