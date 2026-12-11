// The weapon group's aim and targeting helpers (MA 0x00114070-0x00115f0f;
// local/re/maps/mech.md 7.4, camera.md 10-12): static functions of the
// weapon group's source file that the player's targeting, the weapon loadout
// and the AI's attack states call. Every x87 temporary stays in X87 and is
// rounded where the original stores a float (PLAN.md 4.2); the comparisons
// keep the original's polarity for NaN.

#include "core/Geometry.h"
#include "core/Matrix.h"
#include "core/Random.h"
#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/ai/MoePathNode.h"
#include "engine/bootstrap/StaticObjects.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/VectorOps.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "engine/spatial/SDS.h"
#include "game/entity/MACorporal.h"
#include "game/fx/MAEffect.h"
#include "game/mech/MAMech.h"
#include "game/mech/MAMover.h"
#include "game/mech/MAPhysicsBody.h"
#include "game/player/GameOptions.h"
#include "game/units/MATank.h"
#include "game/weapons/MABarrel.h"
#include "game/weapons/MAWpnGrp.h"
#include "game/weapons/WeaponClassIds.h"
#include "game/world/World.h"
#include "game/world/terrain/MATerrain.h"
#include "game/world/terrain/MATerrainInfo.h"

#include <array>
#include <bit>
#include <utility>
#include <vector>

namespace ma::game {

using engine::MoeEntity;
namespace ids = weapon_ids;

namespace {

constexpr float kDegToRad = std::bit_cast<float>(0x3c8efa35u);      // 0.017453292f, MA 0x002ea128
constexpr float kMinusDegToRad = std::bit_cast<float>(0xbc8efa35u); // -0.017453292f, MA 0x00302524
constexpr float kZero = 0.0f;                                       // MA 0x002e83ac
constexpr float kDropLimit = 10.0f;                                 // MA 0x002e8548
constexpr float kProbeAhead = 15.0f;                                // pushed 0x41700000
constexpr float kProbeNear = 2.0f;                                  // pushed 0x40000000
constexpr float kStepLength = 20.0f;                                // MA 0x002e9aa8
constexpr float kStepScale = -0.05f;                                // MA 0x002fc33c
constexpr float kRampUp = 0.25f;                                    // MA 0x002eba2c
constexpr float kRampDown = -0.25f;                                 // MA 0x00302520
constexpr float kCloakVisible = 0.25f;                              // MA 0x0034c550
constexpr float kCloakRange = 50.0f;                                // pushed 0x42480000
constexpr float kRayLift = 1.5f;                                    // MA 0x002ebfac
constexpr float kHalf = 0.5f;                                       // MA 0x002e9e64
constexpr std::uint32_t kEntityFlag20000 = 0x20000; // a MoeEntity flag AimAtEntity tests (meaning not known)

// MA 0x000e5e30 MACorporal::GetPhysicsBody, null for a null corporal.
engine::MoePhysicsBody* bodyOf(MACorporal* corporal) {
    return corporal != nullptr ? corporal->physicsBody() : nullptr;
}

// Every MACorporal's body is an MAPhysicsBody (MACorporal::CreatePhysicsBody).
MAPhysicsBody* maBodyOf(MACorporal* corporal) {
    return static_cast<MAPhysicsBody*>(bodyOf(corporal));
}

// (z*z + y*y) + x*x at 53 bits, the order the probes sum a vector's squares.
X87 squaresZYX(const Vec3& v) {
    return (static_cast<X87>(v.z) * v.z + static_cast<X87>(v.y) * v.y) + static_cast<X87>(v.x) * v.x;
}

// The arc tests' common part (MA 0x001143b0, 0x001144d0, 0x00114600): the
// facing from `headingDegrees` (rounded to the float argument after the
// conversion to radians), the direction to the target, both normalized, and
// their dot product rounded to float against the cosine of the half arc.
bool withinArc(MACorporal* target, MACorporal* shooter, float arc, X87 headingDegrees) {
    const float half = static_cast<float>(math::wrapDegrees180(arc) * kDegToRad);
    float s = 0.0f;
    float c = 0.0f;
    math::sinCos(static_cast<float>(headingDegrees * kDegToRad), &s, &c);
    Vec3 forward{static_cast<float>(static_cast<X87>(c) * kZero + s), 0.0f,
                 static_cast<float>(static_cast<X87>(c) - static_cast<X87>(s) * kZero)};
    forward.normalize(); // MA 0x00037c50
    const Vec3& from = bodyOf(shooter)->state().position;
    const Vec3& to = bodyOf(target)->state().position;
    Vec3 d{static_cast<float>(static_cast<X87>(to.x) - from.x),
           static_cast<float>(static_cast<X87>(to.y) - from.y),
           static_cast<float>(static_cast<X87>(to.z) - from.z)};
    d.normalize();
    const float dot =
        static_cast<float>((static_cast<X87>(d.z) * forward.z + static_cast<X87>(d.y) * forward.y) +
                           static_cast<X87>(d.x) * forward.x);
    return math::cos(half) <= dot; // MA 0x001f5a70; NaN fails
}

// OpenMA: the spatial database a test puts in the World's place.
engine::SDS* g_testSpatialDatabase = nullptr;

// The candidates ProbeObstacles tests (MA 0x00388ba0: a function-static
// vector, emptied before each query and freed at exit by MA 0x002381a0).
std::vector<void*>& probeCandidates() {
    static std::vector<void*> candidates;
    return candidates;
}

} // namespace

// MA 0x00114ab0 (unnamed; OpenMA: LineOfFireFilter::Accept)
bool LineOfFireFilter::accept(engine::SceneNode* node) {
    auto* owner = static_cast<MoeEntity*>(node->owner()); // node +0x150
    if (owner == nullptr || owner == m_shooter || owner == m_target || owner == m_ignored)
        return false;
    if (owner->isCollidable() && !owner->isExactly(ids::MAEffectShield())) // slot 6
        return true;
    if (owner->isExactly(ids::MABuilding()) || owner->isExactly(ids::MATerrain()))
        return true;
    return owner->isKindOf(ids::MAMover()) && !owner->isKindOf(ids::MAProjectile());
}

// MA 0x00114070 (unnamed; OpenMA: AngleDifference)
X87 MAWpnGrp::angleDifference(float a, float b) {
    const float wa = static_cast<float>(math::wrapDegrees180(a)); // MA 0x001f59f0
    const float d = static_cast<float>(wa - math::wrapDegrees180(b));
    return math::wrapDegrees180(d);
}

// MA 0x001140a0 (unnamed; OpenMA: TimeToReach). The guards are "not above
// 0": a NaN acceleration or distance goes on to the formula.
X87 MAWpnGrp::timeToReach(float speed, float accel, float distance) {
    if (accel <= kZero || distance <= kZero)
        return kZero;
    if (speed < kZero)
        speed = kZero;
    const auto s =
        static_cast<float>((static_cast<X87>(accel) * distance) * 2.0 + static_cast<X87>(speed) * speed);
    return (math::sqrtClamped(s) - speed) / accel; // MA 0x001f5c80
}

// MA 0x00114100 (unnamed; OpenMA: HeadingOf)
X87 MAWpnGrp::headingOf(const Vec3& v) {
    return math::atan2(v.x, v.z); // MA 0x001f5ab0
}

// MA 0x00114120 (unnamed; OpenMA: WithinRangeXZ): everything at 53 bits.
// The listing's test (FCOMPP, `TEST AH,1`) answers false when r*r is below
// the sum or the comparison is unordered: a NaN is out of range.
bool MAWpnGrp::withinRangeXZ(const Vec3& a, const Vec3& b, float r) {
    const X87 dx = static_cast<X87>(a.x) - b.x;
    const X87 dz = static_cast<X87>(a.z) - b.z;
    const X87 s = dx * dx + dz * dz;
    return static_cast<X87>(r) * r >= s;
}

// MA 0x00114160 (unnamed; OpenMA: PickNeighbour). The wanted direction is
// normalized unless its length is 0; each link's offset is rounded per
// component (z's square takes the unrounded difference times the rounded
// one), scaled by 1/length (0 at or below 1e-6) and dotted z, y, x.
engine::MoePathNode* MAWpnGrp::pickNeighbour(const engine::MoePathNode* node, const Vec3& dir, float* outDot,
                                             const engine::MoePathNode* exclude) {
    if (node->m_neighbours.empty())
        return nullptr;
    Vec3 want = dir;
    if (math::sqrtClamped(static_cast<float>(squaresZYX(want))) != kZero)
        want.normalize(); // MA 0x00037c50
    float best = -1.0f;
    engine::MoePathNode* result = nullptr;
    const Vec3& at = node->m_position;
    for (engine::MoePathNode* n : node->m_neighbours) {
        const Vec3& p = n->m_position;
        const auto dx = static_cast<float>(static_cast<X87>(p.x) - at.x);
        const auto dy = static_cast<float>(static_cast<X87>(p.y) - at.y);
        const X87 dz = static_cast<X87>(p.z) - at.z;
        const auto dzf = static_cast<float>(dz);
        const auto s = static_cast<float>((dz * dzf + static_cast<X87>(dy) * dy) + static_cast<X87>(dx) * dx);
        const X87 len = math::sqrtClamped(s);
        const X87 inv = len > kNormalizeEpsilon ? 1.0 / len : 0.0; // MA 0x002ea0d0, 0x002e8dc0
        const X87 dot = ((dzf * inv) * want.z + (dy * inv) * want.y) + (dx * inv) * want.x;
        if (dot >= best && (n != exclude || node->m_neighbours.size() == 1)) {
            best = static_cast<float>(dot);
            result = n;
        }
    }
    *outDot = best;
    return result;
}

// MA 0x00114310 (unnamed; OpenMA: InRange): dx and dy at 53 bits, dz
// rounded; (dx*dx + dz*dz) + dy*dy against r*r, false when r*r is below it
// or the comparison is unordered (`TEST AH,1`: a NaN is out of range). A
// missing body answers false (the original asks for both bodies first).
bool MAWpnGrp::inRange(MACorporal* a, MACorporal* b, float r, bool ignoreY) {
    const engine::MoePhysicsBody* ba = bodyOf(a);
    if (ba == nullptr)
        return false;
    const engine::MoePhysicsBody* bb = bodyOf(b);
    if (bb == nullptr)
        return false;
    const Vec3& pa = ba->state().position;
    const Vec3& pb = bb->state().position;
    const X87 dx = static_cast<X87>(pa.x) - pb.x;
    X87 dy = static_cast<X87>(pa.y) - pb.y;
    const auto dz = static_cast<float>(static_cast<X87>(pa.z) - pb.z);
    if (ignoreY)
        dy = kZero;
    const X87 s = (dx * dx + static_cast<X87>(dz) * dz) + dy * dy;
    return static_cast<X87>(r) * r >= s;
}

// MA 0x001143b0 (unnamed; OpenMA: InArc). OpenMA: false without both bodies.
bool MAWpnGrp::inArc(MACorporal* target, MACorporal* shooter, float arc) {
    if (bodyOf(target) == nullptr || bodyOf(shooter) == nullptr)
        return false;
    return withinArc(target, shooter, arc, bodyOf(shooter)->state().heading);
}

// MA 0x001144d0 (unnamed; OpenMA: InTorsoArc): the heading plus the torso
// body's (MAMech +0x2b0) when the torso's node (+0x4b0) exists, at 53 bits.
bool MAWpnGrp::inTorsoArc(MACorporal* target, MACorporal* mech, float arc) {
    if (bodyOf(target) == nullptr || bodyOf(mech) == nullptr)
        return false;
    X87 heading = bodyOf(mech)->state().heading;
    if ((asMech(mech) != nullptr && asMech(mech)->hasTorso()))
        heading += asMech(mech)->torsoBody().state().heading;
    return withinArc(target, mech, arc, heading);
}

// MA 0x00114600 (unnamed; OpenMA: InTurretArc): the same with +0x624 and
// +0x424.
bool MAWpnGrp::inTurretArc(MACorporal* target, MACorporal* vehicle, float arc) {
    if (bodyOf(target) == nullptr || bodyOf(vehicle) == nullptr)
        return false;
    X87 heading = bodyOf(vehicle)->state().heading;
    if ((asTank(vehicle) != nullptr && asTank(vehicle)->turretNode() != nullptr))
        heading += asTank(vehicle)->turretBody().state().heading;
    return withinArc(target, vehicle, arc, heading);
}

// MA 0x00114730 (named maybe_MAWpnGrp::EvaluateTarget; OpenMA: ProbeTerrain).
// OpenMA: a corporal without a body finds nothing.
bool MAWpnGrp::probeTerrain(MACorporal* corporal, Vec3 dir, ObstacleHit& out) {
    MAPhysicsBody* body = maBodyOf(corporal);
    if (body == nullptr)
        return false;
    bool blocked = false;
    dir.y = 0.0f;
    Ray ray;
    ray.set(body->state().position, dir); // MA 0x001f7d20
    bool tank8a5 = false;
    if (corporal->isExactly(ids::MATank()))
        tank8a5 = asTank(corporal)->isBoat();
    if (corporal->isExactly(ids::MAMech()) && static_cast<MAMech*>(corporal)->isThrusting())
        return false;
    const auto terrainHeight = static_cast<float>(MATerrain::getHeight(body->state().position));
    Vec3 q;
    if (!tank8a5 && !MAPhysicsBody::isOnGround(body->state().position) && // MA 0x00187520
        !(body->state().groundHeight == terrainHeight)) {
        q = ray.pointAt(kProbeAhead);             // MA 0x001f7d50
        const X87 ground = body->groundHeight(q); // slot 4
        if (static_cast<X87>(q.y) - ground > kDropLimit) {
            q = ray.pointAt(kProbeNear);
            blocked = true;
        }
    }
    if (body->zoneMask() == 0) // MA 0x001880b0
        return false;
    if (MATerrainInfo::get() == nullptr)
        return false;
    if (!blocked) {
        const std::int32_t steps = ftol32(engine::vec3Length(dir) * kStepScale); // MA 0x00037c20, 0x001d0a50
        // 1 - steps in 32-bit two's complement, as the listing's SUB does.
        const auto last = static_cast<std::int32_t>(1u - static_cast<std::uint32_t>(steps));
        bool hit = false;
        for (std::int32_t i = 0; i <= last && !hit; ++i) {
            if (i == 0) {
                q = ray.pointAt(kProbeNear);
            } else if (i == last) {
                const Vec3& pos = body->state().position;
                q = {static_cast<float>(static_cast<X87>(dir.x) + pos.x),
                     static_cast<float>(static_cast<X87>(dir.y) + pos.y),
                     static_cast<float>(static_cast<X87>(dir.z) + pos.z)};
            } else {
                q = ray.pointAt(static_cast<float>(static_cast<X87>(i) * kStepLength)); // FILD: i exact
            }
            if (body->isZoneAllowed(q)) // MA 0x001880d0
                continue;
            const auto ground = static_cast<float>(body->groundHeight(q));
            const X87 terrain = MATerrain::getHeight(q);
            // A tank with +0x8a5, ground no more than 0.25 above the terrain,
            // or a probe point 0.25 below the ground stops the walk (each test
            // also on NaN).
            hit = tank8a5 || !(static_cast<X87>(ground) - terrain > kRampUp) ||
                  !(static_cast<X87>(q.y) - ground > kRampDown);
        }
        if (!hit)
            return false;
    }
    dir.normalize();
    out.normal = -dir;
    out.entity = nullptr;
    out.point = q;
    out.flags = 9;
    const Vec3& pos = body->state().position;
    const X87 dx = static_cast<X87>(q.x) - pos.x;
    const X87 dy = static_cast<X87>(q.y) - pos.y;
    const X87 dz = static_cast<X87>(q.z) - pos.z;
    out.distance = static_cast<float>(math::sqrtClamped(static_cast<float>((dz * dz + dy * dy) + dx * dx)));
    return true;
}

// MA 0x00114b40 MAWpnGrp::HasLineOfFire. The ray is the segment, rounded
// per component, its length FastLength3 of that (rounded). OpenMA: no scene
// manager, no line to test: clear.
bool MAWpnGrp::hasLineOfFire(const Vec3& from, const Vec3& to, MACorporal* shooter, MoeEntity* target,
                             std::int32_t mode) {
    MoeEntity* ignored = nullptr;
    if ((shooter->corporalFlags() & corporal_flag::IgnoreCollision) && shooter->library() != nullptr)
        ignored = shooter->library()->findByUid(shooter->ignoredUid(), true); // MA 0x0006bf50
    LineOfFireFilter filter(shooter, target, ignored);
    engine::SceneMgr* scene = World::get().sceneMgr(); // MA 0x000cb000, 0x0002fba0
    const Vec3 d{static_cast<float>(static_cast<X87>(to.x) - from.x),
                 static_cast<float>(static_cast<X87>(to.y) - from.y),
                 static_cast<float>(static_cast<X87>(to.z) - from.z)};
    Ray ray;
    ray.set(from, d);
    const auto length = static_cast<float>(math::fastLength3(d.x, d.y, d.z)); // MA 0x001f5900
    engine::SceneQuery query;
    query.initRayFiltered(ray, length, &filter); // MA 0x00051fb0
    query.type = mode;
    query.exclude = shooter->sceneNode(); // +0xa8
    query.findNearest = 0;
    if (scene == nullptr)
        return true;
    engine::SceneQueryResult result;
    return !scene->rayQuery(query, result); // MA 0x0004b7c0
}

// MA 0x00114c40 MAWpnGrp::AimAtEntity. The distance is measured from the
// muzzle (for a ballistic group from (target x, the barrel's Drop Height,
// target z)); the sideways part of the shooter's velocity is taken off
// unless a seeker group fires locked; the time of flight starts from the
// shooter body's maximum speed. The target's velocity is its network
// target's in a multiplayer game when the target has the entity flag 0x20000
// (whose meaning is not known; probably a network-driven entity). OpenMA: a
// missing body aims nowhere (zero).
Vec3 MAWpnGrp::aimAtEntity(MACorporal* shooter, const Vec3& muzzle, MACorporal* target, const MAWpnGrp* group,
                           float scale, bool locked) {
    if (target == nullptr || shooter == nullptr)
        return {};
    const engine::MoePhysicsBody* tb = bodyOf(target);
    const engine::MoePhysicsBody* sb = bodyOf(shooter);
    if (tb == nullptr || sb == nullptr)
        return {};
    if (group == nullptr)
        return tb->state().position;
    Vec3 from = muzzle;
    const Vec3 tp = tb->state().position;
    Vec3 tv = tb->state().velocity;                                              // body +0x54
    if (GameOptions::get().isMultiplayer() && target->hasFlag(kEntityFlag20000)) // MA 0x000e5620, +0x84
        tv = tb->netState().velocity;                                            // body +0xdc
    const float accel = group->m_projectileAccel;
    if (group->m_ballistic) {
        from = {tp.x, tp.y, tp.z};
        from.y = asBarrel(group->barrel())->dropHeight(); // MA 0x00113630, +0xe4
    }
    const X87 dx = static_cast<X87>(tp.x) - from.x;
    const X87 dy = static_cast<X87>(tp.y) - from.y;
    const X87 dz = static_cast<X87>(tp.z) - from.z;
    const auto dxf = static_cast<float>(dx);
    const auto dyf = static_cast<float>(dy);
    const auto dzf = static_cast<float>(dz);
    const auto distance =
        static_cast<float>(math::sqrtClamped(static_cast<float>((dz * dz + dy * dy) + dx * dx)));
    Vec3 lead; // the sideways correction, zero for a locked seeker
    if (!group->m_seeker || !locked) {
        Vec3 n{dxf, dyf, dzf};
        n.normalize();
        const auto nz = static_cast<float>(-n.z);
        const Vec3& sv = sb->state().velocity; // the shooter's, body +0x54
        const X87 k =
            (static_cast<X87>(n.y) * sv.y + static_cast<X87>(n.x) * sv.z) + static_cast<X87>(nz) * sv.x;
        lead = {static_cast<float>(nz * k), static_cast<float>(n.y * k), static_cast<float>(k * n.x)};
    }
    float t = 0.0f;
    if (!group->m_swarmer) {
        t = static_cast<float>(timeToReach(sb->maxSpeed(), accel, distance)); // body +0x114
    } else if (group->m_swarmSpeed != kZero) {
        const float swarmDistance = group->m_swarmDistance;
        t = static_cast<float>(timeToReach(sb->maxSpeed(), accel, swarmDistance));
        if (group->m_projectileSpeed != kZero)
            t = static_cast<float>((static_cast<X87>(distance) - swarmDistance) / group->m_projectileSpeed +
                                   t);
    }
    const auto ex = static_cast<float>((static_cast<X87>(tv.x) - lead.x) * t);
    const X87 ey = (static_cast<X87>(tv.y) - lead.y) * t;
    const auto ez = static_cast<float>(static_cast<X87>(tv.z) - lead.z);
    return {static_cast<float>(static_cast<X87>(ex) * scale), static_cast<float>(ey * scale),
            static_cast<float>((static_cast<X87>(ez) * t) * scale)};
}

// MA 0x00114f90 MAWpnGrp::AimAtPoint: the distance and the sideways part of
// the shooter's velocity as AimAtEntity, the time of flight kept unrounded,
// and the correction is minus that part times the time. OpenMA: a shooter
// without a body aims nowhere (zero).
Vec3 MAWpnGrp::aimAtPoint(MACorporal* shooter, const Vec3& muzzle, const Vec3& point, const MAWpnGrp* group,
                          float scale) {
    if (shooter == nullptr)
        return {};
    if (group == nullptr)
        return point;
    const engine::MoePhysicsBody* sb = bodyOf(shooter);
    if (sb == nullptr)
        return {};
    Vec3 from = muzzle;
    const float accel = group->m_projectileAccel;
    if (group->m_ballistic) {
        from = point;
        from.y = asBarrel(group->barrel())->dropHeight(); // MA 0x00113630, +0xe4
    }
    const X87 dx = static_cast<X87>(point.x) - from.x;
    const X87 dy = static_cast<X87>(point.y) - from.y;
    const X87 dz = static_cast<X87>(point.z) - from.z;
    const auto distance =
        static_cast<float>(math::sqrtClamped(static_cast<float>((dz * dz + dy * dy) + dx * dx)));
    Vec3 n{static_cast<float>(dx), static_cast<float>(dy), static_cast<float>(dz)};
    n.normalize();
    const auto nz = static_cast<float>(-n.z);
    const Vec3& sv = sb->state().velocity;
    const X87 k = (static_cast<X87>(n.y) * sv.y + static_cast<X87>(n.x) * sv.z) + static_cast<X87>(nz) * sv.x;
    const Vec3 lead{static_cast<float>(nz * k), static_cast<float>(n.y * k), static_cast<float>(k * n.x)};
    X87 t = 0.0;
    if (!group->m_swarmer) {
        t = timeToReach(sb->maxSpeed(), accel, distance);
    } else if (group->m_swarmSpeed != kZero) {
        const float swarmDistance = group->m_swarmDistance;
        t = timeToReach(sb->maxSpeed(), accel, swarmDistance);
        if (group->m_projectileSpeed != kZero)
            t = t + (static_cast<X87>(distance) - swarmDistance) / group->m_projectileSpeed;
    }
    const auto ax = static_cast<float>(-static_cast<X87>(lead.x) * t);
    const X87 ay = -static_cast<X87>(lead.y) * t;
    const auto az = static_cast<float>(-static_cast<X87>(lead.z) * t);
    return {static_cast<float>(static_cast<X87>(ax) * scale), static_cast<float>(ay * scale),
            static_cast<float>(static_cast<X87>(az) * scale)};
}

// MA 0x00115200 (named maybe_MAWpnGrp::IsTargetCloaked): the visibility
// test is "at most 0.25" (NaN fails).
bool MAWpnGrp::isTargetCloaked(MACorporal* shooter, MoeEntity* target) {
    if (!target->isExactly(ids::MAMech()))
        return false;
    const MAMover* mover = asMover(target);
    if (mover == nullptr) // OpenMA: a stand-in is no mech
        return false;
    if ((mover->moverFlags() & mover_flag::DefenseOn) == 0 ||
        mover->defenseType() != defense_type::NullSignature)
        return false;
    if (!(mover->cloakAlpha() <= kCloakVisible))
        return false;
    return !inRange(asCorporal(target), shooter, kCloakRange, false); // MA 0x00114310
}

// MA 0x00115270 (unnamed; OpenMA: WorldToLocalDirection)
Vec3 MAWpnGrp::worldToLocalDirection(const Vec3& v, const engine::SceneNode* node) {
    Mat44 inverse = node->world(); // node +0x110
    inverse.invert();              // MA 0x001f6870
    Vec3 out = v;
    inverse.rotateInPlace(out); // MA 0x001f6770
    return out;
}

// MA 0x00115300 (named maybe_MAWpnGrp::SelectTarget; OpenMA: ProbeObstacles).
// The rays start 1.5 above the body (not for a flyer), the side rays
// halfWidth to each side of the heading; the corporals are gathered from the
// spatial database within half the probe's length of its middle (with three
// rays, sqrt(length^2/2 + halfWidth^2)). A candidate counts when it is the
// terrain (for a flyer only while airborne, for a 'Mech only in its special
// locomotion state) or a corporal the corporal collides with (an effect
// with +0x1a8 always), not a crushing or toppling corporal for a 'Mech, not
// a power-up, not the corporal itself, hit by the ray, not an enemy MAPerson
// for a 'Mech, and not the entity the corporal passes through. The first
// such hit ends the probe, unless the terrain probe found something nearer.
// OpenMA: without a body, nothing; without a spatial database, no
// candidates.
bool MAWpnGrp::probeObstacles(MACorporal* corporal, Vec3 dir, ObstacleHit& out, float halfWidth,
                              bool multiRay) {
    MAPhysicsBody* body = maBodyOf(corporal);
    if (body == nullptr)
        return false;
    int rayCount = 1;
    World& world = World::get();
    (void)world.sceneMgr(); // read and unused
    if (math::sqrtClamped(static_cast<float>(squaresZYX(dir))) == kZero)
        return false;
    if (multiRay) {
        if (corporal->isExactly(ids::MAMech()))
            rayCount = 3;
        if (corporal->isExactly(ids::MAFlyer()))
            rayCount = 3;
        if (body->blocked()) // body +0x267
            rayCount = 3;
    }
    const bool flyer = corporal->isExactly(ids::MAFlyer());
    bool mech = false;
    bool mechSpecial = false;
    if (corporal->isExactly(ids::MAMech())) {
        mech = true;
        mechSpecial = static_cast<MAMech*>(corporal)->isJumping();
    }
    const auto heading = static_cast<float>(math::atan2(dir.x, dir.z));
    const Vec3& pos = body->state().position;
    std::array<Ray, 3> rays;
    rays[0].set(pos, dir);
    const X87 lift = static_cast<X87>(static_cast<float>(flyer ? 0 : 1)) * kRayLift;
    const auto liftf = static_cast<float>(lift);
    rays[0].origin.y = static_cast<float>(lift + rays[0].origin.y);
    for (int side = 1; side <= 2; ++side) {
        const Vec3 offset =
            rotateY({side == 1 ? halfWidth : -halfWidth, 0.0f, 0.0f}, heading); // MA 0x00037d00
        const Vec3 origin{static_cast<float>(static_cast<X87>(offset.x) + pos.x),
                          static_cast<float>(static_cast<X87>(offset.y) + pos.y),
                          static_cast<float>(static_cast<X87>(offset.z) + pos.z)};
        rays[static_cast<std::size_t>(side)].set(origin, dir);
        rays[static_cast<std::size_t>(side)].origin.y =
            static_cast<float>(static_cast<X87>(liftf) + rays[static_cast<std::size_t>(side)].origin.y);
    }
    const Vec3 middle =
        rays[0].pointAt(static_cast<float>(math::sqrtClamped(static_cast<float>(squaresZYX(dir))) * kHalf));
    float radius = static_cast<float>(math::sqrtClamped(static_cast<float>(squaresZYX(dir))) * kHalf);
    if (rayCount == 3) {
        const auto r2 = static_cast<float>(squaresZYX(dir) * kHalf + static_cast<X87>(halfWidth) * halfWidth);
        radius = static_cast<float>(math::sqrtClamped(r2));
    }
    engine::SDS* sds =
        g_testSpatialDatabase != nullptr ? g_testSpatialDatabase : world.sds(); // MA 0x00070b30
    (void)world.sceneMgr();
    std::vector<void*>& candidates = probeCandidates();
    candidates.clear();
    if (sds != nullptr)
        sds->querySphere(middle, radius, candidates); // slot 5
    out.flags = 0;
    bool found = false;
    if (!flyer)
        found = probeTerrain(corporal, dir, out); // MA 0x00114730
    engine::SceneQueryResult result;
    for (int i = 0; i < rayCount; ++i) {
        const Ray ray = rays[static_cast<std::size_t>(i)];
        engine::SceneQuery query;
        query.initRay(
            ray, static_cast<float>(math::sqrtClamped(static_cast<float>(squaresZYX(dir))))); // MA 0x00051f70
        query.exclude = corporal->sceneNode();                                                // +0xa8
        query.wantDetails = true;
        for (void* entry : candidates) {
            auto* node = static_cast<engine::SceneNode*>(entry);
            if (node == nullptr)
                continue;
            auto* owner = static_cast<MoeEntity*>(node->owner()); // node +0x150
            if (owner == nullptr || !owner->isCollidable())
                continue;
            const bool terrain = owner->isExactly(ids::MATerrain());
            if (!terrain && !owner->isKindOf(ids::MACorporal()))
                continue;
            const bool effectHole = owner->isExactly(ids::MAEffect()) && asEffect(owner)->blastDone();
            if (!terrain && !effectHole && !corporal->shouldCollideWith(owner)) // slot 33
                continue;
            if (mech) {
                // A terrain owner has no corporal flags: the original reads
                // MATerrain's +0x9c, its engine Terrain pointer, as them.
                // OpenMA: no flag is set for it (deviation).
                const MACorporal* oc = asCorporal(owner);
                const std::uint32_t flags = oc != nullptr ? oc->corporalFlags() : 0u;
                if (flags & corporal_flag::MechCrush)
                    continue;
                if (flags & corporal_flag::MechTopples)
                    continue;
            }
            if (owner->isExactly(ids::MAPowerUp()))
                continue;
            if (terrain) {
                if (flyer ? !body->isAirborne(body->state()) : !mechSpecial) // slot 3
                    continue;
            }
            if (corporal->uid() == owner->uid())
                continue;
            if (!node->intersect(query, result)) // slot 26
                continue;
            if (corporal->isExactly(ids::MAMech()) && owner->isExactly(ids::MAPerson())) {
                const MAEntity* person = asMAEntity(owner);
                if (person != nullptr && corporal->nation() != person->nation()) // +0x90
                    continue;
            }
            if (owner->uid() == corporal->ignoredUid()) // +0x144
                continue;
            if (found && out.distance < result.distance)
                return true;
            out.entity = terrain ? nullptr : owner;
            out.normal = result.point;
            if (terrain) {
                out.normal = -dir;
                out.normal.normalize();
            }
            out.point = ray.pointAt(result.distance);
            out.distance = result.distance;
            out.flags |= 1u << i;
            if (effectHole) {
                const float r = asEffect(owner)->blastRadius();
                out.point = ray.pointAt(static_cast<float>(static_cast<X87>(result.distance) - r));
                out.distance = static_cast<float>(static_cast<X87>(result.distance) - r);
            }
            if (owner->isKindOf(ids::MAMover()))
                out.flags |= 0x10;
            return true;
        }
    }
    return found;
}

void MAWpnGrp::setSpatialDatabaseForTests(engine::SDS* sds) {
    g_testSpatialDatabase = sds;
}

// MA 0x00115ac0 (named maybe_MAWpnGrp::ApplyInaccuracy; OpenMA:
// FindClearDirection). The candidates: the wanted direction normalized, its
// turns by the angle either way (the first one's sign from turnPositive),
// with tryBackward its reverse and the reverse's turns (the other way
// first), with tryExtra the extra direction normalized; with randomize the
// angle is drawn from [min, max] and ten times two of the first three (and,
// backward, two of the next three) swap places, all from randomB. Each is
// probed at probeLength. When no blocked candidate was farther than 0 the
// best index stays -1; with a negative minimum the original then copies the
// stack slot just before the first candidate, which is where it built the
// last probe (probeLength times the last candidate, each component a float):
// that vector is the answer.
bool MAWpnGrp::findClearDirection(float width, const ClearDirectionRequest& request, Vec3& outDir,
                                  ObstacleHit& outHit) {
    MTRandom& random = engine::statics::randomB(); // MA 0x005254c8
    float angle = request.angleMax;
    if (request.randomize)
        angle =
            static_cast<float>(random.randFloatRange(request.angleMin, request.angleMax)); // MA 0x001f7110
    int count = request.tryBackward ? 6 : 3;
    if (request.tryExtra)
        ++count;
    std::array<Vec3, 7> candidates{};
    candidates[0] = request.dir;
    candidates[0].normalize();
    // The two turns are inline copies of Vec3::RotateY.
    const auto turn = static_cast<X87>(static_cast<float>(request.turnPositive ? 1 : -1)) * angle;
    candidates[1] = rotateY(candidates[0], static_cast<float>(turn * kDegToRad));
    candidates[2] = rotateY(candidates[0], static_cast<float>(turn * kMinusDegToRad));
    if (request.tryBackward) {
        candidates[3] = -candidates[0];
        const auto back = static_cast<X87>(static_cast<float>(request.turnPositive ? -1 : 1)) * angle;
        candidates[4] = rotateY(candidates[3], static_cast<float>(back * kDegToRad));
        candidates[5] = rotateY(candidates[3], static_cast<float>(back * kMinusDegToRad));
    }
    if (request.tryExtra) {
        Vec3& extra = candidates[static_cast<std::size_t>(count - 1)];
        extra = request.extraDir;
        extra.normalize();
    }
    if (request.randomize) {
        for (int k = 0; k < 10; ++k) {
            const std::uint32_t a = random.next() % 3; // MA 0x001f6fa0
            const std::uint32_t b = random.next() % 3;
            std::swap(candidates[a], candidates[b]);
            if (request.tryBackward) {
                const std::uint32_t c = random.next() % 3;
                const std::uint32_t d = random.next() % 3;
                std::swap(candidates[3 + c], candidates[3 + d]);
            }
        }
    }
    int best = -1;
    float bestDistance = 0.0f;
    bool found = false;
    ObstacleHit hit;
    Vec3 probe; // the original's slot before the first candidate (see above)
    for (int i = 0; i < count; ++i) {
        const Vec3& c = candidates[static_cast<std::size_t>(i)];
        const X87 length = request.probeLength;
        probe = {static_cast<float>(length * c.x), static_cast<float>(length * c.y),
                 static_cast<float>(length * c.z)};
        if (!probeObstacles(request.corporal, probe, hit, width, true)) { // MA 0x00115300
            outDir = c;
            outHit = hit;
            return true;
        }
        if (hit.distance > bestDistance) {
            bestDistance = hit.distance;
            best = i;
        }
    }
    if (bestDistance > request.minDistance) {
        outDir = best >= 0 ? candidates[static_cast<std::size_t>(best)] : probe;
        found = true;
    }
    outHit = hit;
    return found;
}

} // namespace ma::game
