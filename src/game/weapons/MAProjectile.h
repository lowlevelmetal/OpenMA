#pragma once

// MAProjectile, a fired shot (MoeClassInfo 0x0034ca78, 0x2d0 bytes, primary
// vtable 0x00304a20 with 47 slots, scene node observer 0x00304a08 at +0x98,
// message receiver 0x00304a10 at +0x24, property interface 0x00304a18 at
// +0x20; unit G09, local/re/maps/mech.md 7.5): an MAMover whose body flies
// it, ballistic or straight as its physics data says. MABarrel::
// SpawnProjectile (unit G08) spawns it from its template, prepends it to the
// terrain entity (so it is first updated in the next frame), aims it and
// sets its speed, damage, owner and target.
//
// Every frame it either fans out (a swarm missile turning by random amounts
// until it has flown its swarm distance), homes on its target (a seeker), or
// flies on; a straight shot (type 1) dies past 1.1 times its barrel's range
// or when its fuse burns down, a ballistic one (type 2) when it falls below
// the ground. A ray from where it was to where it is finds what it passed
// through: the projectile and what it hit get damage messages, and when its
// own message comes back (OnImpact) it spawns its hit and death effects,
// goes off as a blast and is deleted.
//
// Slots it keeps from MAMover: 0, 2, 3, 5, 6, 8, 12, 13, 15, 19, 22-46 (slot
// 10, MA 0x001286f0, is an /OPT:ICF jump to MACorporal's OnRemove, which it
// inherits). Slots 16-18 are its own editor functions (MA 0x00128700
// DeclareAttributes, 0x00129210 SetAttribute, 0x001296a0 GetAttribute), not
// ported (the editor layer).

#include "core/Math.h"
#include "game/mech/MAMover.h"
#include "game/weapons/BlastDamage.h"

#include <cstdint>
#include <memory>

namespace ma::engine {
class MoeMsg;
struct SceneQueryResult;
} // namespace ma::engine

namespace ma::game {

// The projectile types (+0x1e8, ProjectileType).
namespace projectile_type {
inline constexpr std::int32_t Straight = 1;  // dies past its range or when its fuse burns down
inline constexpr std::int32_t Ballistic = 2; // falls; dies below the ground
} // namespace projectile_type

class MAProjectile : public MAMover {
public:
    // MA 0x00128ee0 MAProjectile::MAProjectile: the members as declared; the
    // group flag (0x8) set, collision type 2, collision checked every frame
    // (+0x11c = 0), corporal flags without 0x4000 and with 0x8000000;
    // collidable (MoeEntity's SetCollidable, then the node's bits when there
    // is a node).
    MAProjectile();
    // MA 0x0012a1e0 MAProjectile::Create (0x2d0 bytes from the
    // "Moe\MoeEntity" heap in the original).
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x00304a20 --------------------------------------------
    // slot 1 (+0x04) MA 0x001290f0 (scalar deleting), MA 0x00128680 (the
    // destructor: the blast's no-op destructor MA 0x000117e0, then
    // MAMover's).
    ~MAProjectile() override;
    // slot 4 (+0x10) MA 0x00128c80: "Projectile".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x0012afb0 MAProjectile::Update: see the definition.
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x00129110 (unnamed; OpenMA: MAProjectile::Activate):
    // MAMover's; the body stops following the terrain; the node is neither
    // collidable nor owned (so rays do not find it); a ballistic projectile
    // falls freely (gravity on, no steering, no drive, mass 1); a seeker
    // with a seek turn radius turns at most maxSpeed / radius in degrees
    // per second (and 50 times that per second squared).
    bool activate() override;
    // slot 11 (+0x2c) MA 0x00129c00 (unnamed; OpenMA: MAProjectile::Preload):
    // the miss (death) effect and the hit effect templates spawned (scene
    // nodes and loadouts, not activated), preloaded when they are MAEffects
    // and destroyed again; MAMover's preload last.
    bool preActivate() override;
    // slot 14 (+0x38) MA 0x00128c90 (unnamed; OpenMA: MAProjectile::CopyFrom)
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00128670 MAProjectile::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0012a130 (unnamed; OpenMA:
    // MAProjectile::SyncModelToBody): when MAGameState::ShouldSyncVisual
    // agrees, the node goes to the body's position and faces along its
    // velocity (up +Y). True when synced.
    bool syncModelToBody(std::uint32_t dtMs) override;

    // --- message receiver (+0x24, vtable 0x00304a10) ---------------------------
    // slot 0 MA 0x0012af80 (unnamed; OpenMA: MAProjectile::OnMessage): a
    // damage message (0x65) is the projectile's impact (OnImpact); nothing
    // else is handled.
    void handleMessage(engine::MoeMsg& msg) override;

    // --- property interface (+0x20, vtable 0x00304a18) -------------------------
    // slot 0 MA 0x0012b170 MAProjectile::SaveProperties
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x0012c560 MAProjectile::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- scene node observer (+0x98, vtable 0x00304a08) -------------------------
    // slot 0 MA 0x00128ed0 (the thunk to the deleting destructor); slot 1 is
    // MACorporal's Notify.

    // --- non-virtual ---------------------------------------------------------------
    // MA 0x00128bc0 (named maybe_MAProjectile::InitAntiMissile; MABarrel's
    // anti-missile shots): gravity back on (the body's +0x25d cleared).
    void initAntiMissile();
    // MA 0x00128ea0 MAProjectile::SetFuse(fused, time, damage)
    void setFuse(bool fused, float time, std::uint32_t damage);
    // MA 0x00129ea0 (unnamed; OpenMA: SetBarrel)(barrel): the barrel's UID
    // and projectile range kept; the seek distance becomes 1.1 times the
    // range when it is 0 or shorter.
    void setBarrel(engine::MoeEntity* barrel);
    // MA 0x00129f00 (named maybe_MAProjectile::SetAimPoint; OpenMA:
    // StartSpread)(aim): a swarm missile closer to the aim point than its
    // swarm distance stops swarming; otherwise its heading turns by the
    // start heading (or a random one between its bounds), its pitch becomes
    // the start pitch (or a random one), the body's speed is limited to the
    // swarm speed when there is one (the old maximum kept) and the aim point
    // is kept.
    void startSpread(const Vec3& aim);
    // MA 0x0012ac60 (named maybe_MAProjectile::ApplySpread): see the
    // definition.
    void applySpread();
    // MA 0x0012aa80 (unnamed; OpenMA: EndSpread): swarming over, the old
    // maximum speed back; a seeker with a target homes on it at once,
    // anything else turns straight to the aim point.
    void endSpread();
    // MA 0x0012a610 (named maybe_MAProjectile::UpdateHoming)(snap): see the
    // definition. False when the projectile has flown its seek distance.
    bool updateHoming(bool snap);
    // MA 0x0012a050 (unnamed; OpenMA: PitchOf)(dir, flipped): the pitch, in
    // degrees, that points along `dir` (atan2(-y, horizontal length)); with
    // `flipped` the one for the heading turned half round (the horizontal
    // length negated).
    static X87 pitchOf(const Vec3& dir, bool flipped);
    // MA 0x00128e40 (unnamed; OpenMA: NotifyTargetBrain): a player's shot at
    // a mover with a brain tells the brain (MAAIBrain::OnProjectileHit).
    void notifyTargetBrain();
    // MA 0x0012a330 (named maybe_MAProjectile::ApplyImpactDamage; OpenMA:
    // CheckHit): see the definition.
    void checkHit();
    // MA 0x00129cd0 (unnamed; OpenMA: BuildHitRay)(ray, length): the ray of
    // this frame's move, from where the body was, started 0.1 of the move
    // back and 0.2 longer.
    void buildHitRay(Ray& ray, float& length) const;
    // MA 0x00129d90 (unnamed; OpenMA: QueryHit)(ray, length, result): the
    // scene's nearest hit along the ray (query type 3, with details) that
    // the projectile's filter lets through.
    bool queryHit(const Ray& ray, float length, engine::SceneQueryResult& result);
    // MA 0x0012ab70 (unnamed; OpenMA: OnImpact)(msg): see the definition.
    void onImpact(const engine::MoeMsg& msg);
    // MA 0x0012a290 (unnamed; OpenMA: SpawnImpactEffects)(point, hit): the
    // terrain zone's effect (water, lava, ...) when there is one, and the
    // projectile's hit effect when there is none, or for an anti-missile
    // shot or a fused one.
    void spawnImpactEffects(const Vec3& point, engine::MoeEntity* hit);
    // MA 0x00128ad0 (unnamed; OpenMA: ZoneHitEffect)(point, hit): on the
    // terrain entity, the hit effect of the terrain info's zone 3 for points
    // in zones 3, 4 or 5, of zone -1 for points in none of them; 0 elsewhere.
    std::int32_t zoneHitEffect(const Vec3& point, engine::MoeEntity* hit);
    // MA 0x00129a50 (unnamed; OpenMA: SpawnHitEffectAt)(point, template, hit,
    // antiMissile, fused): see the definition.
    void spawnHitEffectAt(const Vec3& point, std::uint32_t templateUid, engine::MoeEntity* hit,
                          bool antiMissile, bool fused);
    // MA 0x00128be0 (unnamed; OpenMA: SpawnDeathEffect)(point, template): the
    // template spawned and activated, appended to the terrain entity, placed
    // at the point with the node's orientation, flagged 0x1000 off, given the
    // shooter's player index.
    void spawnDeathEffect(const Vec3& point, std::uint32_t templateUid);

    // --- fields ------------------------------------------------------------------
    bool seeker() const { return m_seeker; }
    void setSeeker(bool on) { m_seeker = on; }
    std::int32_t projectileType() const { return m_projectileType; }
    void setProjectileType(std::int32_t type) { m_projectileType = type; }
    BlastDamage& blast() { return m_blast; }
    const BlastDamage& blast() const { return m_blast; }
    // +0x1f0, the splash damage (the barrel's "Splash Damage").
    std::uint32_t splashDamage() const { return m_blast.amount(); }
    float buildingHoleRadius() const { return m_buildingHoleRadius; }
    void setBuildingHoleRadius(float r) { m_buildingHoleRadius = r; }
    float distanceFlown() const { return m_distanceFlown; }
    float seekDistance() const { return m_seekDistance; }
    void setSeekDistance(float d) { m_seekDistance = d; }
    std::uint32_t hitEffect() const { return m_hitEffect; }
    std::uint32_t missEffect() const { return m_missEffect; }
    std::uint32_t damage() const { return m_damage; }
    void setDamage(std::uint32_t damage) { m_damage = damage; }
    const Vec3& startPosition() const { return m_startPosition; }
    void setStartPosition(const Vec3& p) { m_startPosition = p; }
    std::uint32_t shooterUid() const { return m_shooterUid; }
    void setShooterUid(std::uint32_t uid) { m_shooterUid = uid; }
    std::uint32_t barrelUid() const { return m_barrelUid; }
    float projectileRange() const { return m_projectileRange; }
    void setProjectileRange(float range) { m_projectileRange = range; }
    std::uint32_t targetUid() const { return m_targetUid; }
    void setTargetUid(std::uint32_t uid) { m_targetUid = uid; }
    const Vec3& targetPoint() const { return m_targetPoint; }
    void setTargetPoint(const Vec3& p) { m_targetPoint = p; }
    const Vec3& targetOffset() const { return m_targetOffset; }
    void setTargetOffset(const Vec3& p) { m_targetOffset = p; }
    float seekTurnRadius() const { return m_seekTurnRadius; }
    bool ownerIsPlayer() const { return m_ownerIsPlayer; }
    void setOwnerIsPlayer(bool on) { m_ownerIsPlayer = on; }
    std::int32_t playerIndex() const { return m_playerIndex; }
    void setPlayerIndex(std::int32_t index) { m_playerIndex = index; }
    bool swarmer() const { return m_swarmer; }
    void setSwarmer(bool on) { m_swarmer = on; }
    const Vec3& spreadAim() const { return m_spreadAim; }
    float savedMaxSpeed() const { return m_savedMaxSpeed; }
    float swarmDistance() const { return m_swarmDistance; }
    float swarmSpeed() const { return m_swarmSpeed; }
    bool isLarge() const { return m_isLarge; }
    bool fused() const { return m_fused; }
    float fuseTime() const { return m_fuseTime; }
    std::uint32_t fuseDamage() const { return m_fuseDamage; }
    bool canKnockdown() const { return m_canKnockdown; }
    float maxSpeedAdjust() const { return m_maxSpeedAdjust; }
    float maxSpeedAdjustDuration() const { return m_maxSpeedAdjustDuration; }
    float maxTorsoSpeedAdjust() const { return m_maxTorsoSpeedAdjust; }
    float maxTorsoSpeedAdjustDuration() const { return m_maxTorsoSpeedAdjustDuration; }
    float mechTurnChance() const { return m_mechTurnChance; }
    float mechTurnDegrees() const { return m_mechTurnDegrees; }

protected:
    bool m_seeker = false;                                     // +0x1e4 ProjectileSeeker
    std::int32_t m_projectileType = projectile_type::Straight; // +0x1e8 ProjectileType
    BlastDamage m_blast;                        // +0x1ec (radius ProjectileSplashDamageRadius, +0x1f0 amount)
    float m_buildingHoleRadius = 0.0f;          // +0x204 ProjectileBuildingHoleRadius
    float m_distanceFlown = 0.0f;               // +0x208 (homing: speed x frame time summed)
    float m_seekDistance = 0.0f;                // +0x20c ProjectileSeekDist
    std::uint32_t m_hitEffect = 0;              // +0x210 ProjectileHitEffectID
    std::uint32_t m_missEffect = 0;             // +0x214 ProjectileMissEffectID (the death effect)
    std::uint32_t m_damage = 0;                 // +0x218 ProjectileDaage
    Vec3 m_startPosition;                       // +0x21c where it was fired from
    std::uint32_t m_shooterUid = 0;             // +0x228 the shooter (the hit ray skips it)
    std::uint32_t m_barrelUid = 0;              // +0x22c ProjectileBarrel
    float m_projectileRange = 0.0f;             // +0x230 the barrel's "Projectile Range"
    std::uint32_t m_targetUid = 0;              // +0x234
    Vec3 m_targetPoint;                         // +0x238
    Vec3 m_targetOffset;                        // +0x244 from the target's body
    float m_seekTurnRadius = 0.0f;              // +0x250 ProjectileSeekTurn
    bool m_ownerIsPlayer = false;               // +0x254
    std::int32_t m_playerIndex = -1;            // +0x258 the shooter's player index
    bool m_swarmer = false;                     // +0x25c ProjectileSwarmer (cleared when the swarm ends)
    Vec3 m_spreadAim;                           // +0x260 (not set by the constructor)
    float m_savedMaxSpeed = 0.0f;               // +0x26c the body's maximum speed before the swarm
    float m_swarmLimitH = 8.0f;                 // +0x270 ProjectileSLH
    float m_swarmLimitV = 8.0f;                 // +0x274 ProjectileSLV
    float m_swarmMaxDeltaH = 50.0f;             // +0x278 ProjectileSMaxDH
    float m_swarmMaxDeltaV = 50.0f;             // +0x27c ProjectileSMaxDV
    float m_swarmMinDeltaH = 20.0f;             // +0x280 ProjectileSMinDH
    float m_swarmMinDeltaV = 20.0f;             // +0x284 ProjectileSMinDV
    float m_startHeading = 0.0f;                // +0x288 ProjectileStartH
    float m_startHeadingMin = 0.0f;             // +0x28c ProjectileStartHMin
    float m_startHeadingMax = 0.0f;             // +0x290 ProjectileStartHMax
    float m_startPitch = 0.0f;                  // +0x294 ProjectileStartV
    float m_startPitchMin = 0.0f;               // +0x298 ProjectileStartVMin
    float m_startPitchMax = 0.0f;               // +0x29c ProjectileStartVMax
    float m_swarmDistance = 20.0f;              // +0x2a0 ProjectileSDist
    float m_swarmSpeed = 200.0f;                // +0x2a4 ProjectileSSpeed
    bool m_isLarge = false;                     // +0x2a8 ProjectileIsLarge
    bool m_fused = false;                       // +0x2a9
    float m_fuseTime = 0.0f;                    // +0x2ac game seconds
    std::uint32_t m_fuseDamage = 0;             // +0x2b0 (the barrel's fused direct damage)
    bool m_canKnockdown = false;                // +0x2b4 CanKnockdown
    float m_maxSpeedAdjust = 1.0f;              // +0x2b8 MaxSpeedAdjust
    float m_maxSpeedAdjustDuration = 0.0f;      // +0x2bc MaxSpeedAdjustDuration
    float m_maxTorsoSpeedAdjust = 1.0f;         // +0x2c0 MaxTorsoSpeedAdjust
    float m_maxTorsoSpeedAdjustDuration = 0.0f; // +0x2c4 MaxTorsoSpeedAdjustDuration
    float m_mechTurnChance = 0.0f;              // +0x2c8 MechTurnChance
    float m_mechTurnDegrees = 0.0f;             // +0x2cc MechTurnDegrees
};

// The entity as an MAProjectile: null when it is none.
MAProjectile* asProjectile(engine::MoeEntity* entity);
const MAProjectile* asProjectile(const engine::MoeEntity* entity);

} // namespace ma::game
