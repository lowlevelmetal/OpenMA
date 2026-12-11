#pragma once

// MABarrel (MoeClassInfo 0x0034c578, 0x1bc bytes, primary vtable 0x003019a8
// with 24 slots, property interface 0x0030199c at +0x20, message receiver
// 0x00301994 at +0x24; unit G08, local/re/maps/mech.md 7): one gun. A weapon
// group (MAWpnGrp, unit G43) holds it as its first child and hands it the
// trigger; the barrel decides whether it fires (refire time, ammunition,
// heat, charge or fuse), plays the fire, charge and fizzle effects and the
// fire sound, heats its mech, spawns the projectile template and keeps a
// burst going. Every per-weapon number is data (the barrel templates of
// GlobalEntities); the constructor's values are the fallbacks.
//
// Slots kept from MAEntity: 0, 5, 6, 8, 12, 13, 15, 19, 21-23; slot 10 MA
// 0x00124670 (a no-op, as inherited). The receiver's slot 0 MA 0x00126890 is
// MoeEntity's HandleMessage. Slots 16-18 (MA 0x00108b90 DeclareAttributes,
// 0x0010c230 SetAttribute, 0x00109560 GetAttribute) are the editor's.

#include "core/Math.h"
#include "game/entity/MAEntity.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>

namespace ma {
class Transform;
}

namespace ma::engine {
class SceneNode;
}

namespace ma::game {

struct InputEvent;

// The trigger state a barrel is fired with (local/re/maps/mech.md 7.3).
namespace barrel_trigger {
inline constexpr std::uint32_t Pressed = 0;
inline constexpr std::uint32_t Held = 1;
inline constexpr std::uint32_t Released = 2;
inline constexpr std::uint32_t ReleasedAfterHold = 3;
} // namespace barrel_trigger

// What a barrel's MAEffect children were spawned for (MAEffect +0x188).
namespace barrel_effect {
inline constexpr std::int32_t Charge = 1;
inline constexpr std::int32_t Fire = 2;
} // namespace barrel_effect

class MABarrel : public MAEntity {
public:
    // The weapon groups' charge per player (0x00388b38, twelve slots), which
    // the HUD's charge meters read.
    static constexpr std::int32_t kChargeSlots = 12;

    // MA 0x0010bde0 MABarrel::MABarrel
    MABarrel();
    // MA 0x0010c0a0 MABarrel::Create (0x1bc bytes from the "Moe\MoeEntity"
    // heap in the original).
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x003019a8 --------------------------------------------
    // slot 1 (+0x04) MA 0x0010c150 (scalar deleting), MA 0x0010c010 (the
    // destructor: the fire sound's string, then MAEntity's).
    ~MABarrel() override;
    // slot 2 (+0x08) MA 0x0010c170 (unnamed; OpenMA: MABarrel::Validate)
    bool validate(void* context, std::string& error) override;
    // slot 3 (+0x0c) MA 0x00108b70 (unnamed; MAProjectile's slot 3 too): a
    // parent that is an MAGroup.
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x00108b60: "Weapon Barrel".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x0010c080 (unnamed; OpenMA: MABarrel::Update):
    // MAEntity's, then the burst (MA 0x0010bc70).
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x00109500 (unnamed; OpenMA: MABarrel::Activate)
    bool activate() override;
    // slot 11 (+0x2c) MA 0x0010a1e0 (unnamed; OpenMA: MABarrel::PreActivate)
    bool preActivate() override;
    // slot 14 (+0x38) MA 0x0010c8d0 MABarrel::CopyFromTemplate
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00108b50 MABarrel::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- property interface (+0x20, vtable 0x0030199c) -----------------------
    // slot 0 MA 0x0010cb50 MABarrel::SaveProperties
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x0010e500 MABarrel::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- firing (MABarrelFire.cpp) ---------------------------------------------------
    // MA 0x0010b510 MABarrel::Fire(projectile template, barrel node,
    // overheated, trigger, aim point, target, target offset, rate scale,
    // locked, burst follow-up, speed, remote): whether a projectile was spawned.
    bool fire(std::uint32_t projectileTemplate, engine::SceneNode* node, bool overheated,
              std::uint32_t trigger, const Vec3* aim, engine::MoeEntity* target, const Vec3* offset,
              float rateScale, bool locked, bool burst, float speed, bool remote);
    // MA 0x0010ab00 MABarrel::SpawnProjectile(template, muzzle, muzzle
    // orientation, barrel node, aim point, target, target offset, locked,
    // speed)
    bool spawnProjectile(std::uint32_t projectileTemplate, const Vec3& muzzle, Transform& orientation,
                         engine::SceneNode* node, const Vec3* aim, engine::MoeEntity* target,
                         const Vec3* offset, bool locked, float speed);
    // MA 0x0010a760 MABarrel::UpdateChargeOrFuse(trigger, nowMs, node, owner,
    // remote): true while the charge or fuse runs (or there is nothing to
    // release), false when the trigger let go of a charge.
    bool updateChargeOrFuse(std::uint32_t trigger, std::uint32_t nowMs, engine::SceneNode* node,
                            engine::MoeEntity* owner, bool remote);
    // MA 0x0010bc70 (unnamed; OpenMA: MABarrel::UpdateBurst): the burst's next
    // shot, or a release that waited for the burst to end.
    void updateBurst();
    // MA 0x0010a710 (unnamed; OpenMA: MABarrel::Release(clearTrigger)): the
    // charge reset and the burst cleared; during a burst the release waits.
    void release(bool clearTrigger);
    // MA 0x00109450 (unnamed; OpenMA: MABarrel::TriggerMode(input,
    // forcePress)): the trigger state the input's value and previous value
    // give: pressed (0) on a new press, on any press with `forcePress`, and
    // on a press of a charge or fuse barrel whose trigger is not held;
    // released (2) when the value fell to 0 or is 0 with the trigger held;
    // held (1) otherwise.
    std::uint32_t triggerMode(const InputEvent& input, bool forcePress) const;
    // MA 0x0010a330 (unnamed; OpenMA: MABarrel::CanFire(checkReady,
    // ignoreHeat)): not damaged, with ammunition, and (when asked) not too
    // hot and past its refire time.
    bool canFire(bool checkReady, bool ignoreHeat) const;
    // MA 0x00109e40 (named maybe_MABarrel::HasAmmo(overheated))
    bool hasAmmo(bool overheated) const;
    // MA 0x00109430 MABarrel::IsMissileClass: barrel class name 1 or 3.
    bool isMissileClass() const;
    // MA 0x00109d40 (unnamed; OpenMA: MABarrel::RefireProgress): the time
    // since the last shot over the fire rate, 1 when ready (0 in a burst).
    X87 refireProgress() const;
    // MA 0x00109270 (unnamed; OpenMA: MABarrel::FuseProgress): the fuse time
    // over the maximum, for fused ammunition.
    X87 fuseProgress() const;
    // MA 0x001092b0 (unnamed; OpenMA: MABarrel::SetSoundVolume(count)): the
    // fire sound's volume for the number of barrels sharing it.
    void setSoundVolume(std::int32_t count);
    // MA 0x00109b60 (named maybe_MAWeapon::ResetCharge)
    void resetCharge();
    // MA 0x00109bb0 (unnamed; OpenMA: MABarrel::ClearBurst)
    void clearBurst();
    // MA 0x00109240 (named MAWeapon::StopChargeRumble)
    void stopChargeRumble();
    // MA 0x0010a490 (named MAWeapon::StartChargeRumble) and MA 0x0010a5e0
    // (named MAWeapon::UpdateChargeRumble): the charge's sustained rumble on
    // the owning player's pad.
    void startChargeRumble();
    void updateChargeRumble();
    // MA 0x001093a0 (named maybe_MABarrel::ApplyHeat(scale)): -1 adds one
    // shot's heat units to the mech, any other scale the charge's heat rate.
    void applyHeat(float scale);
    // MA 0x00109da0 MABarrel::RandomizeInaccuracyArc(previous, heatFraction)
    X87 randomizeInaccuracyArc(float previous, float heatFraction);
    // MA 0x00109ee0 (named maybe_MABarrel::PlayFizzle; OpenMA:
    // MABarrel::PlayChargeEffect(node, on)): the charge effect started on
    // the node or ended.
    bool playChargeEffect(engine::SceneNode* node, bool on);
    // MA 0x00109fd0 (named maybe_MABarrel::PlayFireEffect)
    bool playFireEffect(engine::SceneNode* node);
    // MA 0x00109330 (unnamed; OpenMA: MABarrel::FireEffectTemplate): the fizzle,
    // partial-charge or full fire effect for the charge or fuse reached.
    std::uint32_t fireEffectTemplate() const;
    // MA 0x00109ea0 (unnamed; OpenMA: MABarrel::RemoveChargeEffects)
    void removeChargeEffects();
    // MA 0x0010a890 (unnamed; OpenMA: MABarrel::OwnerInverseMatrix): the
    // inverse world matrix of the owner's torso node (a mech) or node,
    // otherwise the identity.
    Mat44 ownerInverseMatrix() const;
    // MA 0x0010a910 (unnamed; OpenMA: MABarrel::BurstAimPoint(target, node))
    Vec3 burstAimPoint(engine::MoeEntity* target, engine::SceneNode* node) const;
    // MA 0x0010aa50 (unnamed; OpenMA: MABarrel::LocalAimOffset(point, node)):
    // the point relative to the node in the owner's frame.
    Vec3 localAimOffset(const Vec3* point, engine::SceneNode* node) const;
    // MA 0x00109ab0 (unnamed; OpenMA: MABarrel::StoreCharge(entity)): the
    // charge into the slot of the first MAPlayer at or above the entity.
    void storeCharge(engine::MoeEntity* entity) const;
    // MA 0x00109c30, 0x00109c90, 0x00109ce0 (unnamed): the owner's player
    // (when it executes) and whether it is local, the player itself, its
    // pad port (-1 without).
    bool ownerPlayerIsLocal() const;
    engine::MoeEntity* ownerPlayer() const;
    std::int32_t ownerPlayerPort() const;

    // MA 0x001091f0 (named maybe_MABarrel::FireClassToHeatSlot): fire class
    // 0-3 gives the mech's flag slot 3-6, anything else 0.
    static std::int32_t fireClassToHeatSlot(std::int32_t fireClass);
    // MA 0x00109b00 (unnamed; OpenMA: MABarrel::PlayerCharge(index)) and MA
    // 0x00109b30 (OpenMA: ClearPlayerCharge): the charge table's slot, for an
    // index inside the player list.
    static std::uint32_t playerCharge(std::int32_t index);
    static void clearPlayerCharge(std::int32_t index);
    // MA 0x0010a3e0 (unnamed; OpenMA: MABarrel::SetPlayerChargeEffects(index,
    // on)): a network player's chargeable barrels (but class 3's) show or end
    // their charge effects.
    static void setPlayerChargeEffects(std::int32_t index, bool on);
    // OpenMA: the table emptied (a relaunch, a test).
    static void resetPlayerCharges();

    // --- fields --------------------------------------------------------------------
    std::uint32_t ownerUid() const { return m_ownerUid; }
    bool ownerIsMech() const { return m_ownerIsMech; }
    bool chargeable() const { return m_chargeable; }
    std::uint32_t chargeRate() const { return m_chargeRate; }
    std::uint32_t chargePercent() const { return m_chargePercent; }
    std::uint32_t minChargeDamage() const { return m_minChargeDamage; }
    std::uint32_t chargeHeatRate() const { return m_chargeHeatRate; }
    std::uint32_t minChargeHeat() const { return m_minChargeHeat; }
    std::uint32_t partialChargeProjectile() const { return m_partialChargeProjectile; }
    bool fusedAmmo() const { return m_fusedAmmo; }
    float fuseRate() const { return m_fuseRate; }
    float fuseMinTime() const { return m_fuseMinTime; }
    float fuseMaxTime() const { return m_fuseMaxTime; }
    float fuseTime() const { return m_fuseTime; }
    std::uint32_t fusedDirectDamage() const { return m_fusedDirectDamage; }
    std::int32_t rumbleSlot() const { return m_rumbleSlot; }
    bool antiMissile() const { return m_antiMissile; }
    float amsDuration() const { return m_amsDuration; }
    float inaccuracyRadius() const { return m_inaccuracyRadius; }
    float dropHeight() const { return m_dropHeight; }
    float minInaccuracyArc() const { return m_minInaccuracyArc; }
    float maxInaccuracyArc() const { return m_maxInaccuracyArc; }
    float yawArc() const { return m_yawArc; }
    float pitchArc() const { return m_pitchArc; }
    float range() const { return m_range; }
    float engageArc() const { return m_engageArc; }
    float engageCylinder() const { return m_engageCylinder; }
    bool engagesMultipleTargets() const { return m_engagesMultipleTargets; }
    float timeToLock() const { return m_timeToLock; }
    float loseLockRate() const { return m_loseLockRate; }
    std::uint32_t damage() const { return m_damage; }
    std::uint32_t splashDamage() const { return m_splashDamage; }
    float splashRadius() const { return m_splashRadius; }
    float holeSize() const { return m_holeSize; }
    std::int32_t maxAmmo() const { return m_maxAmmo; }
    void setMaxAmmo(std::int32_t v) { m_maxAmmo = v; }
    std::int32_t curAmmo() const { return m_curAmmo; }
    void setCurAmmo(std::int32_t v) { m_curAmmo = v; }
    float heatUnits() const { return m_heatUnits; }
    bool damaged() const { return m_damaged; }
    void setDamaged(bool on) { m_damaged = on; }
    std::int32_t barrelClass() const { return m_barrelClass; }
    std::int32_t barrelClassName() const { return m_barrelClassName; }
    bool triggerHeld() const { return m_triggerHeld; }
    std::uint32_t fireRate() const { return m_fireRate; }
    std::uint32_t lastFireMs() const { return m_lastFireMs; }
    std::uint32_t burstShots() const { return m_burstShots; }
    std::uint32_t burstFireRate() const { return m_burstFireRate; }
    std::uint32_t burstRemaining() const { return m_burstRemaining; }
    std::uint32_t fireEffect() const { return m_fireEffect; }
    std::uint32_t fizzleEffect() const { return m_fizzleEffect; }
    bool resetFireEffect() const { return m_resetFireEffect; }
    std::uint32_t chargeEffect() const { return m_chargeEffect; }
    std::uint32_t partialChargeFire() const { return m_partialChargeFire; }
    const std::string& fireSound() const { return m_fireSound; }
    bool playsSound() const { return m_playsSound; }
    void setPlaysSound(bool on) { m_playsSound = on; }
    float soundVolume() const { return m_soundVolume; }
    // +0x1b4: the speed a network player's shots inherit (MABarrel::Fire
    // passes it for a barrel with flag 0x10000 in a network game; the
    // network code sets it).
    float remoteSpeed() const { return m_remoteSpeed; }
    void setRemoteSpeed(float v) { m_remoteSpeed = v; }

    // MA 0x0010a0c0 (unnamed; OpenMA: MABarrel::PlaceProjectile(position,
    // orientation, projectile)): the projectile's body at the position with
    // the orientation's angles in degrees; returns the position. Unit G09's
    // projectiles call it too.
    static Vec3 placeProjectile(const Vec3& position, Transform& orientation, engine::MoeEntity* projectile);
    // MA 0x0010a150 (unnamed; OpenMA: MABarrel::AimProjectile(projectile,
    // direction)): the body's angles from the direction with up (0, 1, 0).
    static void aimProjectile(engine::MoeEntity* projectile, const Vec3& direction);

private:
    // The owner corporal (FindByUID through the UID map); null without one.
    engine::MoeEntity* findOwner() const;

    std::uint32_t m_ownerUid = 0;              // +0x98 the corporal above (Activate)
    bool m_ownerIsMech = false;                // +0x9c the corporal is exactly an MAMech
    bool m_chargeable = false;                 // +0x9d BarrelCharge
    std::uint32_t m_chargeRate = 0;            // +0xa0 BarrelChargeRate (percent per second)
    std::uint32_t m_chargeStartMs = 0;         // +0xa4
    std::uint32_t m_chargePercent = 0;         // +0xa8 (0-100)
    std::uint32_t m_minChargeDamage = 1;       // +0xac BarrelMinChargeDamage
    std::uint32_t m_chargeHeatRate = 10;       // +0xb0 BarrelChargeHeatRate
    std::uint32_t m_minChargeHeat = 0;         // +0xb4 BarrelMinChargeHeat (no reader found)
    std::uint32_t m_partialChargeProjectile{}; // +0xb8 PartialChargeProjectile
    bool m_refireLatch = false;                // +0xbc the charge's refire latch
    bool m_chargeStarted = false;              // +0xbd
    bool m_fusedAmmo = false;                  // +0xbe BarrelFusedAmmo
    float m_fuseRate = 2.0f;                   // +0xc0 BarrelFusedTimeUserRate
    float m_fuseMinTime = 0.5f;                // +0xc4 BarrelFusedMinTime
    float m_fuseMaxTime = 4.0f;                // +0xc8 BarrelFusedMaxTime
    float m_fuseTime = 0.0f;                   // +0xcc BarrelFusedCurTime
    std::uint32_t m_fusedDirectDamage = 0;     // +0xd0 BarrelFusedDirectDamage
    std::int32_t m_rumbleSlot = -1;            // +0xd4 the charge's rumble slot
    bool m_antiMissile = false;                // +0xd8 AMS
    float m_amsDuration = 5.0f;                // +0xdc AMSDuration
    float m_inaccuracyRadius = 30.0f;          // +0xe0 BarrelInaccuracyRadius
    float m_dropHeight = 100.0f;               // +0xe4 BarrelDropHeight
    float m_minInaccuracyArc = 0.0f;           // +0xe8 BarrelMinInaccuracyRadiusArc (degrees)
    float m_maxInaccuracyArc = 0.0f;           // +0xec BarrelMaxInaccuracyRadiusArc (degrees)
    float m_yawArc = 0.0f;                     // +0xf0 the arc walk's yaw (radians)
    float m_pitchArc = 0.0f;                   // +0xf4 the arc walk's pitch
    float m_range = 100.0f;                    // +0xf8 BarrelRange
    float m_engageArc = 4.0f;                  // +0xfc BarrelEngageArc (MultiEngageArc)
    float m_unknown100 = 4.0f;                 // +0x100 (no reader found)
    float m_engageCylinder = 12.0f;            // +0x104 BarrelEngageCylinderRadius
    bool m_engagesMultipleTargets = false;     // +0x108 BarrelEngagesMultipleTargets
    float m_timeToLock = 0.0f;                 // +0x10c TimeToLock
    float m_loseLockRate = 1.0f;               // +0x110 PercentRateToLoseLock
    std::uint32_t m_damage = 1;                // +0x114 BarrelDamage
    std::uint32_t m_splashDamage = 2;          // +0x118 BarrelSplashDamage
    float m_splashRadius = 2.0f;               // +0x11c ProjectileSplashDamageRadius
    float m_holeSize = 5.0f;                   // +0x120 ProjectileBuildingHoleSize
    std::int32_t m_maxAmmo = 10;               // +0x124 BarrelMaxAmmo
    std::int32_t m_curAmmo = 10;               // +0x128 BarrelCurAmmo
    float m_heatUnits = 2.0f;                  // +0x12c BarrelHeats2
    bool m_damaged = false;                    // +0x130 BarrelDamaged
    std::int32_t m_barrelClass = 0;            // +0x134 BarrelClass
    std::int32_t m_barrelClassName = -1;       // +0x138 BarrelClassName
    bool m_triggerHeld = false;                // +0x13c
    std::uint32_t m_fireRate = 5;              // +0x140 BarrelFireRate (ms)
    std::uint32_t m_lastFireMs = 0;            // +0x144
    std::uint32_t m_burstShots = 1;            // +0x148 BarrelBurstShots
    std::uint32_t m_burstFireRate = 80;        // +0x14c BarrelBurstFireRate (ms)
    // +0x150..+0x184: the burst in progress (ClearBurst empties it).
    std::uint32_t m_burstRemaining = 0;    // +0x150
    std::uint32_t m_burstProjectile = 0;   // +0x154 the template
    Vec3 m_burstAimLocal;                  // +0x158 the aim, in the owner's frame
    std::uint32_t m_burstTargetUid = 0;    // +0x164
    Vec3 m_burstOffset;                    // +0x168
    float m_burstFuseTime = 0.0f;          // +0x174
    std::uint32_t m_burstCharge = 0;       // +0x178
    bool m_burstLocked = false;            // +0x17c
    bool m_burstTriggerToggle = false;     // +0x17d
    bool m_burstTriggerHeld = false;       // +0x17e
    bool m_burstActive = false;            // +0x17f
    bool m_releasedAfterHold = false;      // +0x180
    float m_burstSpeed = 0.0f;             // +0x184 (not set by the constructor)
    bool m_releasePending = false;         // +0x188
    bool m_releaseClearsTrigger = false;   // +0x189
    std::uint32_t m_fireEffect = 0;        // +0x18c BarrelFireEffectID
    std::uint32_t m_fizzleEffect = 0;      // +0x190 FizzleEffect
    bool m_resetFireEffect = false;        // +0x194 BarrelResetEffect
    std::uint32_t m_chargeEffect = 0;      // +0x198 BarrelChargeEffectID
    std::uint32_t m_partialChargeFire = 0; // +0x19c PartialChargeFire
    std::string m_fireSound;               // +0x1a0 BarrelFireSound
    bool m_playsSound = false;             // +0x1ac the first barrel of its class and level
    float m_soundVolume = 0.0f;            // +0x1b0
    float m_remoteSpeed = 0.0f;            // +0x1b4
    std::uint32_t m_unknown1b8 = 0;        // +0x1b8 (0; no reader found)
};

// The entity as an MABarrel: null when it is none.
MABarrel* asBarrel(engine::MoeEntity* entity);

} // namespace ma::game
