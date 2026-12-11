#pragma once

// MAWpnGrp, a weapon group (MoeClassInfo 0x0034c674, 0xcc bytes, primary
// vtable 0x003022b8 with 24 slots, property interface 0x003022ac at +0x20,
// message receiver 0x003022a4 at +0x24; unit G43, local/re/maps/mech.md 7.1
// and 7.4, camera.md 10-12). A corporal's weapon loadout (MAWeaponLoadout)
// holds one per weapon: the barrel template it fires with (its MABarrel is
// the group's first child), the projectile template, the fire class
// (primary, secondary, missiles, defensive, special), the upgrade level it
// belongs to and the weapon bay it fires from (the bay bits of the
// corporal's MAModSubObjectState modifiers, which give the muzzle's node).
// Activation reads the projectile's flight data once, which the aim helpers
// lead their targets with.
//
// The group's aim and targeting helpers (the AI's and the HUD's: lead
// computation, line of fire, target choice and the arc and range tests) are
// static members, ported in MAWpnGrpAim.cpp.
//
// Slots it keeps: 0, 5, 6, 12, 13, 15, 19 MoeEntity's; 7 MA 0x00124720 and 10
// MA 0x00124670 (MAEntity's Update and no-op OnRemove as copies), 8
// MoeEntity's, 21-23 MAEntity's; the receiver's slot 0 MA 0x00126890 (a
// thunk to MoeEntity's HandleMessage) and slot 1 MoeEntity's. Slots 16-18
// (MA 0x001131a0 DeclareAttributes, 0x001134e0 SetAttribute, 0x00113550
// GetAttribute) are the editor's.

#include "core/Math.h"
#include "engine/scene/SceneQuery.h"
#include "game/entity/MAEntity.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::engine {
class MoePathNode;
class SceneNode;
class SDS;
} // namespace ma::engine

namespace ma::game {

class MACorporal;
class MAWpnGrpRef;
struct TargetRec;

// What an obstacle probe found (0x24 bytes; MAWpnGrp::ProbeTerrain and
// ProbeObstacles fill it, the AI's attack states read it).
struct ObstacleHit {
    engine::MoeEntity* entity = nullptr; // +0x00 the corporal hit; null for the terrain and the zones
    Vec3 point;                          // +0x04 where the probe stopped
    Vec3 normal;                         // +0x10 the surface's normal (minus the probe for the terrain)
    std::uint32_t flags = 0;             // +0x1c bit i: probe ray i hit; 0x10: a mover; 9: the terrain probe
    float distance = 0.0f;               // +0x20 from the probe's start
};

// The question FindClearDirection answers (built by the AI's attack states).
struct ClearDirectionRequest {
    MACorporal* corporal = nullptr; // +0x00 the corporal that moves
    Vec3 dir;                       // +0x04 the direction it wants
    Vec3 extraDir;                  // +0x10 one more candidate (with tryExtra)
    float minDistance = 0.0f;       // +0x1c a blocked candidate is good enough beyond this
    float probeLength = 0.0f;       // +0x20 how far each candidate is probed
    float angleMin = 0.0f;          // +0x24 the turn (degrees) drawn from [min, max] when random
    float angleMax = 0.0f;          // +0x28 the turn when not random
    std::uint32_t unknown2c = 0;    // +0x2c (not read)
    bool randomize = false;         // +0x30 random turn and candidate order (randomB)
    bool turnPositive = false;      // +0x31 which side the first turn goes
    bool tryBackward = false;       // +0x32 also the reverse and its two turns
    bool tryExtra = false;          // +0x33 also extraDir
};

// The filter of HasLineOfFire's ray (vtable 0x0030251c, one slot; built on
// the stack): what may block a shot.
class LineOfFireFilter final : public engine::SceneQueryFilter {
public:
    LineOfFireFilter(engine::MoeEntity* shooter, engine::MoeEntity* target, engine::MoeEntity* ignored)
        : m_shooter(shooter), m_target(target), m_ignored(ignored) {}
    // slot 0 MA 0x00114ab0 (unnamed; OpenMA: LineOfFireFilter::Accept): a
    // node owned by something other than the shooter, the target and the
    // entity the shooter passes through; a collidable owner that is not a
    // shield effect, a building, the terrain, or a mover that is not a
    // projectile.
    bool accept(engine::SceneNode* node) override;

private:
    engine::MoeEntity* m_shooter = nullptr; // +0x04
    engine::MoeEntity* m_target = nullptr;  // +0x08
    engine::MoeEntity* m_ignored = nullptr; // +0x0c
};

class MAWpnGrp : public MAEntity {
public:
    // MA 0x001132f0 MAWpnGrp::MAWpnGrp: every field 0 (+0x9c is left as the
    // allocation had it; OpenMA: 0), flag 0x8 set.
    MAWpnGrp();
    // MA 0x001136c0 MAWpnGrp::Create (0xcc bytes from the "Moe\MoeEntity"
    // heap in the original).
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x003022b8 ---------------------------------------------------
    // slot 1 (+0x04) MA 0x00113370 (scalar deleting), MA 0x00113170 (the
    // destructor: MAEntity's, MA 0x00103280).
    ~MAWpnGrp() override;
    // slot 2 (+0x08) MA 0x00113bd0 (unnamed; OpenMA: MAWpnGrp::Validate):
    // MAEntity's, then a barrel and a projectile template, both found in the
    // library's templates and of their classes.
    bool validate(void* context, std::string& error) override;
    // slot 3 (+0x0c) MA 0x00113890 (unnamed; OpenMA: MAWpnGrp::IsValidParent):
    // a parent of class MAGroup (by name; the editor's test).
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x00113190: "Weapon Group".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x00113390 MAWpnGrp::Activate: MAEntity's; then the
    // projectile template is spawned (activated, no scene nodes) for its
    // Seeker and Swarmer flags, its body's maximum speed, its swarm distance
    // and speed (the maximum speed when 0) and its acceleration (|gravity y|
    // for a ballistic projectile, type 2, which marks the group ballistic;
    // the body's maximum acceleration otherwise), and destroyed; the barrel
    // template likewise for its Barrel Class and Barrel Class Name. True
    // when MAEntity's succeeded.
    bool activate() override;
    // slot 11 (+0x2c) MA 0x00113650 (unnamed; OpenMA: MAWpnGrp::PreActivate):
    // the projectile template spawned with its scene nodes and loadouts,
    // not activated, pre-activated (MoeEntityLibrary::PreActivateTree) and
    // destroyed; false when that fails or the template does not spawn, and
    // then MoeEntity's answer (true) and'ed in. Without a projectile
    // template, MoeEntity's.
    bool preActivate() override;
    // slot 14 (+0x38) MA 0x00113280 (unnamed; OpenMA: MAWpnGrp::CopyFrom):
    // the barrel and projectile templates; without keepIdentity also the
    // bay, the fire class and the upgrade level; then MAEntity's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00113160 MAWpnGrp::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- property interface (+0x20, vtable 0x003022ac) ----------------------------------
    // slot 0 MA 0x00113920 MAWpnGrp::SaveProperties: BarrelTemplate and
    // ProjectileTemplate (uint32), WeaponFireClass and WpnUpgradeLevel
    // (int32); then MAEntity's. (The bay is not saved: it comes from the
    // reference.)
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x00113d90 MAWpnGrp::LoadProperties: the same keys, the
    // current values by default; then MAEntity's (MA 0x00103ff0).
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- the barrel and its bay ------------------------------------------------------------
    // MA 0x001135b0 (named MAWpnGrp::GetBarrel; OpenMA: FindBayNode): from
    // `entity` up its parents to the first MACorporal; with the corporal's
    // modifier tree, the first MAModSubObjectState (post-order) whose bay
    // bits include `bay`'s bit gives its node (MAModSubObject::GetNode, slot
    // 29). Null when there is no such corporal, tree or state.
    static engine::SceneNode* findBayNode(engine::MoeEntity* entity, std::uint32_t bay);
    // MA 0x00113240 MAWpnGrp::FindBayStateCallback: the traversal callback
    // of FindBayNode; it keeps the state in the static MA 0x00388b90 and
    // stops the walk.
    static bool findBayStateCallback(engine::MoeEntity& entity, std::uint32_t bay);
    // MA 0x00113630 (unnamed; OpenMA: MAWpnGrp::GetBarrel): the first child,
    // the group's MABarrel (the original asserts the class).
    engine::MoeEntity* barrel() const;
    // MA 0x00113770 (unnamed; OpenMA: MAWpnGrp::UpdateBayNode): +0xb4 =
    // FindBayNode(this, bay).
    engine::SceneNode* updateBayNode();

    // MA 0x00113790 MAWpnGrp::Fire(aim, overheated, trigger, target, lead,
    // value, locked): the bay node found again (+0xb4); without one, false.
    // Otherwise the barrel fires the projectile template from it
    // (MABarrel::Fire MA 0x0010b510, with the three trailing arguments 0)
    // and its answer is returned. `aim` is the aim point: a TargetRec's
    // point at its +0x00 when FireSalvo fires, a point when FireClass does.
    bool fire(const Vec3* aim, bool overheated, std::uint32_t trigger, engine::MoeEntity* target,
              const Vec3* lead, float value, bool locked);
    // MA 0x00113810 MAWpnGrp::FireEffectOnly(overheated, trigger, value): as
    // Fire, with no record, target or lead, locked set.
    bool fireEffectOnly(bool overheated, std::uint32_t trigger, float value);

    // --- the aim and targeting helpers (MAWpnGrpAim.cpp) -----------------------------------
    // MA 0x00114070 (unnamed; OpenMA: AngleDifference): WrapDegrees180 of
    // (WrapDegrees180(a), rounded, minus WrapDegrees180(b)), rounded; the
    // result unrounded.
    static X87 angleDifference(float a, float b);
    // MA 0x001140a0 (unnamed; OpenMA: TimeToReach): the time to cover
    // `distance` from `speed` under `accel`, (sqrt(speed^2 + 2 accel
    // distance) - speed) / accel; 0 when accel or distance is not positive,
    // a negative speed counting as 0.
    static X87 timeToReach(float speed, float accel, float distance);
    // MA 0x00114100 (unnamed; OpenMA: HeadingOf): Math::Atan2(v.x, v.z), the
    // heading in radians.
    static X87 headingOf(const Vec3& v);
    // MA 0x00114120 (unnamed; OpenMA: WithinRangeXZ): the horizontal
    // distance from a to b is at most r.
    static bool withinRangeXZ(const Vec3& a, const Vec3& b, float r);
    // MA 0x00114160 (unnamed; OpenMA: PickNeighbour): of the path node's
    // links, the one whose direction from it is best aligned with `dir`
    // (the first of the largest dot product, from -1), `exclude` only when it
    // is the node's only link; its dot product goes to *outDot. Null (and
    // *outDot untouched) without links.
    static engine::MoePathNode* pickNeighbour(const engine::MoePathNode* node, const Vec3& dir, float* outDot,
                                              const engine::MoePathNode* exclude);
    // MA 0x00114310 (unnamed; OpenMA: InRange): the bodies of a and b are at
    // most r apart (ignoring the height with ignoreY); false without both
    // bodies.
    static bool inRange(MACorporal* a, MACorporal* b, float r, bool ignoreY);
    // MA 0x001143b0 (unnamed; OpenMA: InArc): `target` lies within `arc`
    // degrees (WrapDegrees180) of the heading of `shooter`'s body, compared
    // as cosines.
    static bool inArc(MACorporal* target, MACorporal* shooter, float arc);
    // MA 0x001144d0 (unnamed; OpenMA: InTorsoArc): the same about an MAMech's
    // heading plus its torso's yaw (when it has a torso).
    static bool inTorsoArc(MACorporal* target, MACorporal* mech, float arc);
    // MA 0x00114600 (unnamed; OpenMA: InTurretArc): the same about a
    // vehicle's heading plus its turret's yaw (when it has a turret).
    static bool inTurretArc(MACorporal* target, MACorporal* vehicle, float arc);
    // MA 0x00114730 (named maybe_MAWpnGrp::EvaluateTarget; OpenMA:
    // ProbeTerrain)(corporal, dir, out): whether moving along `dir` (made
    // level) runs into ground the corporal cannot walk: a drop of more than
    // 10 ahead of an airborne corporal, or a zone it may not enter (the
    // terrain stepped every 20 along the way) where the ground is not a
    // ramp. Fills `out` (flags 9) when it does.
    static bool probeTerrain(MACorporal* corporal, Vec3 dir, ObstacleHit& out);
    // MA 0x00114b40 MAWpnGrp::HasLineOfFire(from, to, shooter, target, mode):
    // no node the LineOfFireFilter accepts lies on the segment (a ray query
    // of type `mode` skipping the shooter's node, first hit).
    static bool hasLineOfFire(const Vec3& from, const Vec3& to, MACorporal* shooter,
                              engine::MoeEntity* target, std::int32_t mode);
    // MA 0x00114c40 MAWpnGrp::AimAtEntity(shooter, muzzle, target, group,
    // scale, locked): the lead to add to the target's position so that the
    // group's projectile meets it: the target's velocity less the shooter's
    // sideways motion, times the projectile's time of flight, times scale.
    // Zero without a target or shooter; the target's position without a
    // group.
    static Vec3 aimAtEntity(MACorporal* shooter, const Vec3& muzzle, MACorporal* target,
                            const MAWpnGrp* group, float scale, bool locked);
    // MA 0x00114f90 MAWpnGrp::AimAtPoint(shooter, muzzle, point, group,
    // scale): the correction for the shooter's own sideways motion; zero
    // without a shooter, the point itself without a group.
    static Vec3 aimAtPoint(MACorporal* shooter, const Vec3& muzzle, const Vec3& point, const MAWpnGrp* group,
                           float scale);
    // MA 0x00115200 (named maybe_MAWpnGrp::IsTargetCloaked)(shooter,
    // target): an MAMech target whose Null Signature cloak is on and at most
    // 0.25 visible, farther than 50 from the shooter.
    static bool isTargetCloaked(MACorporal* shooter, engine::MoeEntity* target);
    // MA 0x00115270 (unnamed; OpenMA: WorldToLocalDirection): `v` turned into
    // the node's frame (the inverse of its world matrix, rotation only).
    static Vec3 worldToLocalDirection(const Vec3& v, const engine::SceneNode* node);
    // MA 0x00115300 (named maybe_MAWpnGrp::SelectTarget; OpenMA:
    // ProbeObstacles)(corporal, dir, out, halfWidth, multiRay): whether
    // something blocks the move along `dir`: the terrain probe (not for
    // flyers), then one ray (three, halfWidth to each side, with multiRay
    // for a 'Mech, a flyer or a blocked body) against the corporals and the
    // terrain near the path. Fills `out` with the nearest finding.
    static bool probeObstacles(MACorporal* corporal, Vec3 dir, ObstacleHit& out, float halfWidth,
                               bool multiRay);
    // MA 0x00115ac0 (named maybe_MAWpnGrp::ApplyInaccuracy; OpenMA:
    // FindClearDirection)(width, request, outDir, outHit): of the wanted
    // direction and its turns (and their reverses), the first that
    // ProbeObstacles finds clear; otherwise the one blocked farthest away
    // when that is beyond the request's minimum. The original takes the
    // caller's object and reads its +0x68 (the probe's half width) for each
    // probe; the port takes the value.
    static bool findClearDirection(float width, const ClearDirectionRequest& request, Vec3& outDir,
                                   ObstacleHit& outHit);
    // OpenMA: a test can put a spatial database of its own in the World's
    // place for ProbeObstacles (the World makes its database only with a
    // scene manager, which needs a renderer); null restores the World's.
    static void setSpatialDatabaseForTests(engine::SDS* sds);

    // --- fields -------------------------------------------------------------------------------
    std::int32_t barrelClass() const { return m_barrelClass; }
    std::int32_t barrelClassName() const { return m_barrelClassName; }
    std::uint32_t barrelTemplate() const { return m_barrelTemplate; }
    void setBarrelTemplate(std::uint32_t uid) { m_barrelTemplate = uid; }
    std::uint32_t projectileTemplate() const { return m_projectileTemplate; }
    void setProjectileTemplate(std::uint32_t uid) { m_projectileTemplate = uid; }
    std::int32_t fireClass() const { return m_fireClass; }
    void setFireClass(std::int32_t c) { m_fireClass = c; }
    std::uint32_t weaponBay() const { return m_weaponBay; }
    void setWeaponBay(std::uint32_t bits) { m_weaponBay = bits; }
    std::int32_t upgradeLevel() const { return m_upgradeLevel; }
    void setUpgradeLevel(std::int32_t level) { m_upgradeLevel = level; }
    engine::SceneNode* bayNode() const { return m_bayNode; }
    bool seeker() const { return m_seeker; }
    bool ballistic() const { return m_ballistic; }
    bool swarmer() const { return m_swarmer; }
    float projectileSpeed() const { return m_projectileSpeed; }
    float projectileAccel() const { return m_projectileAccel; }
    float swarmSpeed() const { return m_swarmSpeed; }
    float swarmDistance() const { return m_swarmDistance; }
    // OpenMA: the projectile's flight data as Activate reads it (for tests
    // and for groups made without a projectile template).
    void setFlight(bool seeker, bool ballistic, bool swarmer, float speed, float accel, float swarmSpeed,
                   float swarmDistance) {
        m_seeker = seeker;
        m_ballistic = ballistic;
        m_swarmer = swarmer;
        m_projectileSpeed = speed;
        m_projectileAccel = accel;
        m_swarmSpeed = swarmSpeed;
        m_swarmDistance = swarmDistance;
    }

protected:
    std::int32_t m_barrelClass = 0;         // +0x98 the barrel template's Barrel Class
    std::int32_t m_barrelClassName = 0;     // +0x9c its Barrel Class Name (the reticle shell)
    std::uint32_t m_barrelTemplate = 0;     // +0xa0 BarrelTemplate
    std::uint32_t m_projectileTemplate = 0; // +0xa4 ProjectileTemplate
    std::int32_t m_fireClass = 0;           // +0xa8 WeaponFireClass
    std::uint32_t m_weaponBay = 0;          // +0xac the bay (from the MAWpnGrpRef's WeaponBay)
    std::int32_t m_upgradeLevel = 0;        // +0xb0 WpnUpgradeLevel
    engine::SceneNode* m_bayNode = nullptr; // +0xb4 the bay's node at the last fire (not owned)
    bool m_seeker = false;                  // +0xb8 the projectile is a Seeker
    bool m_ballistic = false;               // +0xb9 the projectile's type is 2
    bool m_swarmer = false;                 // +0xba the projectile is a Swarmer
    float m_projectileSpeed = 0.0f;         // +0xbc the projectile body's maximum speed
    float m_projectileAccel = 0.0f;         // +0xc0 |gravity y| (ballistic) or its maximum acceleration
    float m_swarmSpeed = 0.0f;              // +0xc4 Swarm Speed (the maximum speed when 0)
    float m_swarmDistance = 0.0f;           // +0xc8 Swarm Distance
};

// The entity as an MAWpnGrp: null when it is none.
MAWpnGrp* asWpnGrp(engine::MoeEntity* entity);
const MAWpnGrp* asWpnGrp(const engine::MoeEntity* entity);

} // namespace ma::game
