#include "game/weapons/MAProjectile.h"

#include "core/Scalar.h"
#include "core/Transform.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeMsg.h"
#include "engine/physics/MoeImpactInfo.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/VectorOps.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "engine/scene/SceneQuery.h"
#include "game/mech/MAMessages.h"
#include "game/weapons/G09Pending.h"
#include "game/world/GameRandom.h"
#include "game/world/MAGameState.h"
#include "game/world/World.h"
#include "game/world/terrain/MATerrain.h"
#include "game/world/terrain/MATerrainInfo.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::MoePhysicsBody;
using moe::Variant;
namespace pending = g09_pending;

namespace {

// MA 0x002f6cc0: radians to degrees.
constexpr float kRadToDeg = 57.295776f;
// MA 0x002ea128: degrees to radians.
constexpr float kDegToRad = 0.017453292f;
// MA 0x002fd4dc: half a turn, in degrees.
constexpr float kHalfTurn = 180.0f;
// MA 0x003056b0: the dot product below which a homing missile's target is
// behind it.
constexpr float kBehindDot = -0.8f;
// MA 0x003056b4: how far a swarm missile may sink below its start before it
// is turned (whatever its limits).
constexpr float kSwarmDrop = -3.0f;
// MA 0x003056ac: a straight shot's range margin, and the seek distance's.
constexpr float kRangeMargin = 1.1f;
// MA 0x002e8678, MA 0x002ebc6c: how far the hit ray starts behind the last
// position, as a part of the move, and how much longer than the move it is.
constexpr float kHitRayBack = 0.1f;
constexpr float kHitRayExtra = 0.2f;
// MA 0x002f5c84: the squared length of the last position below which there
// is no hit test (a body not moved yet).
constexpr float kMinLastPosition2 = 0.01f;
// MA 0x002eba28: the shortest hit ray.
constexpr float kMinHitRay = 0.0002f;
// MA 0x002ecc68: the seeker's rotation acceleration per rotation speed.
constexpr float kRotationAccelScale = 50.0f;
// MA 0x00388db8 area: 0x00388dbc, a byte that would skip every hit effect;
// only read, so always 0 in retail.
constexpr bool kNoHitEffects = false;
// The corporal flag MAProjectile's constructor clears and the one it sets,
// and the one the spawned effects lose.
constexpr std::uint32_t kCorporalFlagCleared = 0x4000;
constexpr std::uint32_t kCorporalFlagSet = 0x8000000;
constexpr std::uint32_t kEffectFlagCleared = 0x1000;

MoeEntity* entityOf(engine::MoeMsgReceiver* r) {
    return r ? static_cast<MoeEntity*>(r) : nullptr;
}

double gameTime() {
    return engine::gameTimer().gameTime(); // 0x00364610
}

double frameDt() {
    return engine::gameTimer().frameDt(); // 0x00364600
}

// The filter MAProjectile's hit ray uses (vtable 0x00304a04, one slot; a
// stack object of MA 0x00129d90): the shooter (+0x04).
class HitFilter final : public engine::SceneQueryFilter {
public:
    explicit HitFilter(MoeEntity* shooter) : m_shooter(shooter) {}

    // slot 0 MA 0x00129e00 (unnamed; OpenMA: HitFilter::Accept): a node whose
    // owner executes and is collidable; with a shooter, not the shooter, not
    // the shooter's own shield (an MAEffectShield whose +0x1ac names it),
    // not the entity the shooter ignores (corporal flag 0x20000, +0x144);
    // and never a projectile.
    bool accept(engine::SceneNode* node) override {
        auto* owner = static_cast<MoeEntity*>(node->owner()); // +0x150
        if (owner == nullptr || !owner->hasFlag(engine::moe_flag::ExecuteEnabled))
            return false;
        if (!owner->isCollidable()) // slot 6
            return false;
        if (m_shooter != nullptr) {
            if (owner->uid() == m_shooter->uid())
                return false;
            if (owner->isExactly(classId("MAEffectShield")) && // 0x00388ddc
                pending::MAEffectShield_ownerUid(owner) == m_shooter->uid())
                return false;
            const MACorporal* shooter = asCorporal(m_shooter);
            if (shooter != nullptr && (shooter->corporalFlags() & corporal_flag::IgnoreCollision) != 0 &&
                owner->uid() == shooter->ignoredUid())
                return false;
        }
        return !owner->isExactly(classId("MAProjectile")); // 0x00388db8
    }

private:
    MoeEntity* m_shooter; // +0x04
};

} // namespace

MAProjectile* asProjectile(MoeEntity* entity) {
    return entity && entity->isKindOf(classId("MAProjectile")) ? static_cast<MAProjectile*>(entity) : nullptr;
}

const MAProjectile* asProjectile(const MoeEntity* entity) {
    return entity && entity->isKindOf(classId("MAProjectile")) ? static_cast<const MAProjectile*>(entity)
                                                               : nullptr;
}

// --- lifetime ----------------------------------------------------------------------------

// MA 0x00128ee0 MAProjectile::MAProjectile (the blast's constructor MA
// 0x0018ecf0)
MAProjectile::MAProjectile() {
    m_flags |= engine::moe_flag::Group;
    m_collisionType = 2;
    m_unknown11c = 0;
    m_corporalFlags = (m_corporalFlags & ~kCorporalFlagCleared) | kCorporalFlagSet;
    MoeEntity::setCollidable(true); // MA 0x0006d820, not the slot
    if (m_node)
        m_node->setCollidable(true, 1); // MA 0x0004c1c0
}

// MA 0x0012a1e0 MAProjectile::Create
std::unique_ptr<MoeEntity> MAProjectile::create() {
    return std::make_unique<MAProjectile>();
}

// MA 0x00128680, MA 0x001290f0 (scalar deleting)
MAProjectile::~MAProjectile() = default;

// MA 0x00128670 MAProjectile::GetClassInfo
const moe::ClassInfo* MAProjectile::classInfo() const {
    static const moe::ClassInfo* info = engine::moeClassInfo("MAProjectile");
    return info;
}

// MA 0x00128c80
const char* MAProjectile::typeName() const {
    return "Projectile";
}

// --- properties -----------------------------------------------------------------------------

// MA 0x0012b170 MAProjectile::SaveProperties (the hit effect before the miss
// effect, the reverse of LoadProperties)
bool MAProjectile::saveProperties(moe::PropertyBag& bag) {
    bag.set("ProjectileSeeker", Variant::makeInt32(m_seeker ? 1 : 0));
    bag.set("ProjectileSwarmer", Variant::makeInt32(m_swarmer ? 1 : 0));
    bag.set("ProjectileType", Variant::makeInt32(m_projectileType));
    bag.set("ProjectileHitEffectID", Variant::makeUInt32(m_hitEffect));
    bag.set("ProjectileMissEffectID", Variant::makeUInt32(m_missEffect));
    bag.set("ProjectileDaage", Variant::makeUInt32(m_damage));
    bag.set("ProjectileSplashDamageRadius", Variant::makeFloat(m_blast.radius()));
    bag.set("ProjectileBuildingHoleRadius", Variant::makeFloat(m_buildingHoleRadius));
    bag.set("ProjectileStartH", Variant::makeFloat(m_startHeading));
    bag.set("ProjectileStartHMin", Variant::makeFloat(m_startHeadingMin));
    bag.set("ProjectileStartHMax", Variant::makeFloat(m_startHeadingMax));
    bag.set("ProjectileStartV", Variant::makeFloat(m_startPitch));
    bag.set("ProjectileStartVMin", Variant::makeFloat(m_startPitchMin));
    bag.set("ProjectileStartVMax", Variant::makeFloat(m_startPitchMax));
    bag.set("ProjectileSLH", Variant::makeFloat(m_swarmLimitH));
    bag.set("ProjectileSLV", Variant::makeFloat(m_swarmLimitV));
    bag.set("ProjectileSMaxDH", Variant::makeFloat(m_swarmMaxDeltaH));
    bag.set("ProjectileSMaxDV", Variant::makeFloat(m_swarmMaxDeltaV));
    bag.set("ProjectileSMinDH", Variant::makeFloat(m_swarmMinDeltaH));
    bag.set("ProjectileSMinDV", Variant::makeFloat(m_swarmMinDeltaV));
    bag.set("ProjectileSSpeed", Variant::makeFloat(m_swarmSpeed));
    bag.set("ProjectileSDist", Variant::makeFloat(m_swarmDistance));
    bag.set("ProjectileSeekDist", Variant::makeFloat(m_seekDistance));
    bag.set("ProjectileSeekTurn", Variant::makeFloat(m_seekTurnRadius));
    bag.set("ProjectileIsLarge", Variant::makeInt32(m_isLarge ? 1 : 0));
    bag.set("ProjectileBarrel", Variant::makeUInt32(m_barrelUid));
    bag.set("CanKnockdown", Variant::makeInt32(m_canKnockdown ? 1 : 0));
    bag.set("MaxSpeedAdjust", Variant::makeFloat(m_maxSpeedAdjust));
    bag.set("MaxSpeedAdjustDuration", Variant::makeFloat(m_maxSpeedAdjustDuration));
    bag.set("MaxTorsoSpeedAdjust", Variant::makeFloat(m_maxTorsoSpeedAdjust));
    bag.set("MaxTorsoSpeedAdjustDuration", Variant::makeFloat(m_maxTorsoSpeedAdjustDuration));
    bag.set("MechTurnChance", Variant::makeFloat(m_mechTurnChance));
    bag.set("MechTurnDegrees", Variant::makeFloat(m_mechTurnDegrees));
    return MAMover::saveProperties(bag); // MA 0x00107570
}

// MA 0x0012c560 MAProjectile::LoadProperties: each key with the current
// value as its default, but ProjectileBarrel and CanKnockdown, which default
// to 0. ProjectileIsLarge's default is a bool variant. A barrel UID (a file
// UID) is looked up and taken as the projectile's barrel (SetBarrel).
bool MAProjectile::loadProperties(const moe::PropertyBag& bag) {
    const auto flag = [&](const char* key, bool current) {
        return bag.get(key, Variant::makeInt32(current ? 1 : 0)).asInt32() != 0;
    };
    const auto real = [&](const char* key, float current) {
        return bag.get(key, Variant::makeFloat(current)).asFloat();
    };
    m_seeker = flag("ProjectileSeeker", m_seeker);
    m_swarmer = flag("ProjectileSwarmer", m_swarmer);
    m_projectileType = bag.get("ProjectileType", Variant::makeInt32(m_projectileType)).asInt32();
    m_missEffect = bag.get("ProjectileMissEffectID", Variant::makeUInt32(m_missEffect)).asUInt32();
    m_hitEffect = bag.get("ProjectileHitEffectID", Variant::makeUInt32(m_hitEffect)).asUInt32();
    m_damage = bag.get("ProjectileDaage", Variant::makeUInt32(m_damage)).asUInt32();
    m_blast.setRadius(real("ProjectileSplashDamageRadius", m_blast.radius()));
    m_buildingHoleRadius = real("ProjectileBuildingHoleRadius", m_buildingHoleRadius);
    m_startHeading = real("ProjectileStartH", m_startHeading);
    m_startHeadingMin = real("ProjectileStartHMin", m_startHeadingMin);
    m_startHeadingMax = real("ProjectileStartHMax", m_startHeadingMax);
    m_startPitch = real("ProjectileStartV", m_startPitch);
    m_startPitchMin = real("ProjectileStartVMin", m_startPitchMin);
    m_startPitchMax = real("ProjectileStartVMax", m_startPitchMax);
    m_swarmLimitH = real("ProjectileSLH", m_swarmLimitH);
    m_swarmLimitV = real("ProjectileSLV", m_swarmLimitV);
    m_swarmMaxDeltaH = real("ProjectileSMaxDH", m_swarmMaxDeltaH);
    m_swarmMaxDeltaV = real("ProjectileSMaxDV", m_swarmMaxDeltaV);
    m_swarmMinDeltaH = real("ProjectileSMinDH", m_swarmMinDeltaH);
    m_swarmMinDeltaV = real("ProjectileSMinDV", m_swarmMinDeltaV);
    m_swarmSpeed = real("ProjectileSSpeed", m_swarmSpeed);
    m_swarmDistance = real("ProjectileSDist", m_swarmDistance);
    m_seekDistance = real("ProjectileSeekDist", m_seekDistance);
    m_seekTurnRadius = real("ProjectileSeekTurn", m_seekTurnRadius);
    m_isLarge = bag.get("ProjectileIsLarge", Variant::makeBool(m_isLarge)).asInt32() != 0;
    const std::uint32_t barrel = bag.get("ProjectileBarrel", Variant::makeUInt32(0)).asUInt32();
    if (barrel != 0 && m_library != nullptr)         // OpenMA: the original assumes the library
        setBarrel(m_library->findByFileUid(barrel)); // MA 0x0006bf90
    m_canKnockdown = bag.get("CanKnockdown", Variant::makeInt32(0)).asInt32() != 0;
    m_maxSpeedAdjust = real("MaxSpeedAdjust", m_maxSpeedAdjust);
    m_maxSpeedAdjustDuration = real("MaxSpeedAdjustDuration", m_maxSpeedAdjustDuration);
    m_maxTorsoSpeedAdjust = real("MaxTorsoSpeedAdjust", m_maxTorsoSpeedAdjust);
    m_maxTorsoSpeedAdjustDuration = real("MaxTorsoSpeedAdjustDuration", m_maxTorsoSpeedAdjustDuration);
    m_mechTurnChance = real("MechTurnChance", m_mechTurnChance);
    m_mechTurnDegrees = real("MechTurnDegrees", m_mechTurnDegrees);
    return MAMover::loadProperties(bag); // MA 0x00107fe0
}

// MA 0x00128c90: the projectile's template settings (not its splash
// amount, barrel, target or flight state), then MAMover's.
void MAProjectile::copyFrom(const MoeEntity& src, bool keepIdentity) {
    // The original asks whether the source is an MAProjectile and reads it as
    // one whatever the answer. OpenMA: a source that is none gives nothing.
    if (const MAProjectile* s = asProjectile(&src); s != nullptr) {
        m_seeker = s->m_seeker;
        m_swarmer = s->m_swarmer;
        m_projectileType = s->m_projectileType;
        m_hitEffect = s->m_hitEffect;
        m_missEffect = s->m_missEffect;
        m_blast.setRadius(s->m_blast.radius());
        m_buildingHoleRadius = s->m_buildingHoleRadius;
        m_damage = s->m_damage;
        m_startHeading = s->m_startHeading;
        m_startHeadingMin = s->m_startHeadingMin;
        m_startHeadingMax = s->m_startHeadingMax;
        m_startPitch = s->m_startPitch;
        m_startPitchMin = s->m_startPitchMin;
        m_startPitchMax = s->m_startPitchMax;
        m_swarmLimitH = s->m_swarmLimitH;
        m_swarmLimitV = s->m_swarmLimitV;
        m_swarmMaxDeltaH = s->m_swarmMaxDeltaH;
        m_swarmMaxDeltaV = s->m_swarmMaxDeltaV;
        m_swarmMinDeltaH = s->m_swarmMinDeltaH;
        m_swarmMinDeltaV = s->m_swarmMinDeltaV;
        m_swarmSpeed = s->m_swarmSpeed;
        m_swarmDistance = s->m_swarmDistance;
        m_seekDistance = s->m_seekDistance;
        m_seekTurnRadius = s->m_seekTurnRadius;
        m_isLarge = s->m_isLarge;
        m_canKnockdown = s->m_canKnockdown;
        m_maxSpeedAdjust = s->m_maxSpeedAdjust;
        m_maxSpeedAdjustDuration = s->m_maxSpeedAdjustDuration;
        m_maxTorsoSpeedAdjust = s->m_maxTorsoSpeedAdjust;
        m_maxTorsoSpeedAdjustDuration = s->m_maxTorsoSpeedAdjustDuration;
        m_mechTurnChance = s->m_mechTurnChance;
        m_mechTurnDegrees = s->m_mechTurnDegrees;
    }
    MAMover::copyFrom(src, keepIdentity); // MA 0x00105aa0
}

// --- activation -------------------------------------------------------------------------------

// MA 0x00129110
bool MAProjectile::activate() {
    if (!MAMover::activate()) // MA 0x00107470
        return false;
    if (m_body == nullptr) // OpenMA: an activated mover has a body
        return true;
    m_body->setTerrainFollow(false); // MA 0x00216ff0
    if (m_node != nullptr) {
        m_node->setCollidable(false, 1); // MA 0x0004c1c0
        m_node->setOwner(nullptr);       // MA 0x0004c160
    }
    if (m_projectileType == projectile_type::Ballistic) {
        m_body->setGravityDisabled(false); // MA 0x00216fe0
        m_body->setSteerToAngle(false);    // MA 0x00216fd0
        m_body->setDriveEnabled(false);    // MA 0x00217000
        m_body->setMass(1.0f);             // MA 0x002191c0
    }
    if (m_seeker && m_seekTurnRadius != 0.0f && m_seekTurnRadius != 0.0f) { // both tests, as the original
        const X87 rate = static_cast<X87>(m_body->maxSpeed()) / m_seekTurnRadius * kRadToDeg;
        const auto stored = static_cast<float>(rate); // FST: the test reads the unrounded value
        if (rate != 0.0) {
            m_body->setMaxRotationSpeed(stored); // MA 0x00216f90
            m_body->setMaxRotationAccel(static_cast<float>(static_cast<X87>(stored) * kRotationAccelScale));
        }
    }
    return true;
}

// MA 0x00129c00
bool MAProjectile::preActivate() {
    World& world = World::get(); // MA 0x000cb000
    bool ok = true;
    if (m_missEffect != 0) {
        MoeEntity* effect = world.spawnTemplate(m_library, m_missEffect, true, true, false); // MA 0x000cb450
        if (effect != nullptr && effect->isKindOf(classId("MAEffect"))) {                    // 0x00388de8
            ok = m_library->preActivateTree(*effect);                                        // MA 0x0006be30
            m_library->destroyEntityTree(*effect);                                           // MA 0x0006c840
        } else {
            ok = false;
        }
    }
    if (m_hitEffect != 0) {
        MoeEntity* effect = world.spawnTemplate(m_library, m_hitEffect, true, true, false);
        if (effect != nullptr && effect->isKindOf(classId("MAEffect"))) {
            const bool hit = m_library->preActivateTree(*effect);
            m_library->destroyEntityTree(*effect);
            const bool base = MAMover::preActivate(); // MA 0x00106870
            return base && ok && hit;
        }
        ok = false;
    }
    const bool base = MAMover::preActivate();
    return base && ok;
}

// --- the frame ----------------------------------------------------------------------------------

// MA 0x0012afb0 MAProjectile::Update: full throttle, no turning; a shot from
// an anti-missile barrel keeps its ground height current; then it swarms or
// homes (a seeker that has flown its seek distance has expired), tells its
// target's brain, and dies: a straight shot past 1.1 times its range, when
// expired, or when its fuse has burnt (its death effect spawned); a
// ballistic one below the ground (its impact effects and blast first).
// MAMover's update, then the hit test.
void MAProjectile::update(std::uint32_t dtMs) {
    MoePhysicsBody* body = m_body;
    if (body != nullptr) {                   // OpenMA: an active projectile has a body
        body->setThrottlePercent(100, true); // MA 0x00217690
        body->setTurnPercent(0, 0, 0, true); // MA 0x00217710
        MoeEntity* barrel = m_library != nullptr ? m_library->findByUid(m_barrelUid, true) : nullptr;
        if (barrel != nullptr && pending::MABarrel_isAntiMissile(barrel)) // +0xd8
            body->state().groundHeight =
                static_cast<float>(body->groundHeight(body->state().position)); // slot 4
    }
    const Vec3 at = position(); // MA 0x000e7700
    bool expired = false;
    if (m_swarmer)
        applySpread();
    else if (m_seeker)
        expired = !updateHoming(false);
    notifyTargetBrain();
    bool dies = false;
    if (m_projectileType == projectile_type::Straight) {
        const auto dx = static_cast<float>(static_cast<X87>(at.x) - m_startPosition.x);
        const auto dy = static_cast<float>(static_cast<X87>(at.y) - m_startPosition.y);
        const auto dz = static_cast<float>(static_cast<X87>(at.z) - m_startPosition.z);
        const X87 flown = math::fastLength3(dx, dy, dz); // MA 0x001f5900
        const X87 range = static_cast<X87>(m_projectileRange) * kRangeMargin;
        // The fuse test is ordered (TEST AH,1 on the FCOMP): a NaN fuse time
        // never burns down.
        if (range < flown || expired || (m_fused && gameTime() >= m_fuseTime)) {
            spawnDeathEffect(at, m_missEffect);
            dies = true;
        }
    } else if (m_projectileType == projectile_type::Ballistic) {
        if (MATerrain::getHeightXZ(at.x, at.z) > at.y) { // MA 0x000de970
            spawnImpactEffects(at, nullptr);
            m_blast.fire(at, this); // MA 0x0018ef00
            dies = true;
        }
    }
    if (dies)
        setPendingDelete(true); // MA 0x0006d6a0
    MAMover::update(dtMs);      // MA 0x00107410
    checkHit();
}

// MA 0x0012a130
bool MAProjectile::syncModelToBody(std::uint32_t /*dtMs*/) {
    MAGameState& state = MAGameState::get(); // MA 0x000cbff0
    if (!state.shouldSyncVisual(this))       // MA 0x00181f80
        return false;
    if (m_node == nullptr || m_body == nullptr) // OpenMA: ShouldSyncVisual asks for the node
        return false;
    m_node->setPosition(m_body->state().position); // slot 12
    Transform facing;
    facing.setDirectionUp(m_body->state().velocity, Vec3{0.0f, 1.0f, 0.0f}); // MA 0x001f56e0
    m_node->setRotation(facing);                                             // slot 13
    return true;
}

// MA 0x00128e40
void MAProjectile::notifyTargetBrain() {
    if (!m_ownerIsPlayer || m_targetUid == 0 || m_library == nullptr)
        return;
    MoeEntity* target = m_library->findByUid(m_targetUid, true);    // MA 0x0006bf50
    if (target == nullptr || !target->isKindOf(classId("MAMover"))) // 0x00388b2c
        return;
    auto* mover = static_cast<MAMover*>(target);
    if (MAAIBrain* brain = mover->brain(); brain != nullptr) // slot 42, asked twice in the original
        pending::MAAIBrain_onProjectileHit(brain, this);     // MA 0x0018acf0
}

// --- steering -----------------------------------------------------------------------------------

// MA 0x00128bc0
void MAProjectile::initAntiMissile() {
    if (m_body != nullptr)
        m_body->setGravityDisabled(false); // MA 0x00216fe0
}

// MA 0x00128ea0 MAProjectile::SetFuse
void MAProjectile::setFuse(bool fused, float time, std::uint32_t damage) {
    m_fused = fused;
    m_fuseTime = time;
    m_fuseDamage = damage;
}

// MA 0x00129ea0
void MAProjectile::setBarrel(MoeEntity* barrel) {
    if (barrel == nullptr)
        return;
    m_barrelUid = barrel->uid();                                   // +0x28
    const float range = pending::MABarrel_projectileRange(barrel); // +0xf8
    m_projectileRange = range;
    if (m_seekDistance == 0.0f || range > m_seekDistance)
        m_seekDistance = static_cast<float>(static_cast<X87>(range) * kRangeMargin);
}

// MA 0x00129f00
void MAProjectile::startSpread(const Vec3& aim) {
    MTRandom& random = GameRandom::get(); // MA 0x000c74a0
    if (m_body == nullptr)                // OpenMA
        return;
    const Vec3& at = m_body->state().position;
    const X87 dx = static_cast<X87>(aim.x) - at.x;
    const X87 dy = static_cast<X87>(aim.y) - at.y;
    const X87 dz = static_cast<X87>(aim.z) - at.z;
    const auto lengthArg = static_cast<float>((dz * dz + dy * dy) + dx * dx);
    if (math::sqrtClamped(lengthArg) < m_swarmDistance) {
        m_swarmer = false;
        return;
    }
    float heading = m_startHeading;
    if (!(m_startHeading != 0.0f))
        heading =
            static_cast<float>(random.randFloatRange(m_startHeadingMin, m_startHeadingMax)); // MA 0x001f7110
    float pitch = m_startPitch;
    if (!(m_startPitch != 0.0f))
        pitch = static_cast<float>(random.randFloatRange(m_startPitchMin, m_startPitchMax));
    m_savedMaxSpeed = m_body->maxSpeed(); // +0x114
    if (m_swarmSpeed != 0.0f)
        m_body->setMaxSpeed(m_swarmSpeed); // MA 0x00216f10
    engine::MoeMotionState& state = m_body->state();
    state.heading = static_cast<float>(static_cast<X87>(heading) + state.heading); // +0x74
    state.pitch = pitch;                                                           // +0x78
    m_spreadAim = aim;
}

// MA 0x0012ac60: while the projectile has not flown its swarm distance
// along the line from its start to the aim point, it is turned when it is
// off that line by more than the horizontal limit (sideways) or the vertical
// one (height), or when it sank 3 below its start: its heading and pitch
// become those of the line, moved by a random amount between the minimum
// and maximum deltas towards... the side the limits say (more heading when
// it is off to the right of the limit, less when within; less pitch when it
// is below the vertical limit, more when above). Past the swarm distance the
// swarm ends (EndSpread).
void MAProjectile::applySpread() {
    if (m_body == nullptr) // OpenMA
        return;
    const Vec3& at = m_body->state().position;
    const Vec3 flown{static_cast<float>(static_cast<X87>(at.x) - m_startPosition.x),
                     static_cast<float>(static_cast<X87>(at.y) - m_startPosition.y),
                     static_cast<float>(static_cast<X87>(at.z) - m_startPosition.z)};
    Vec3 line{static_cast<float>(static_cast<X87>(m_spreadAim.x) - m_startPosition.x),
              static_cast<float>(static_cast<X87>(m_spreadAim.y) - m_startPosition.y),
              static_cast<float>(static_cast<X87>(m_spreadAim.z) - m_startPosition.z)};
    line.normalize(); // MA 0x00037c50
    const X87 along = (static_cast<X87>(line.z) * flown.z + static_cast<X87>(line.x) * flown.x) +
                      static_cast<X87>(line.y) * flown.y;
    if (along > m_swarmDistance) {
        endSpread();
        return;
    }
    // The line's horizontal normal (-z, 0, x), normalized.
    const X87 sideX = static_cast<X87>(m_spreadAim.x) - m_startPosition.x;
    const auto sideZ = static_cast<float>(static_cast<X87>(m_spreadAim.z) - m_startPosition.z);
    Vec3 side{-sideZ, 0.0f, static_cast<float>(sideX)};
    side.normalize();
    const auto lateral =
        static_cast<float>((static_cast<X87>(flown.z) * side.z + static_cast<X87>(flown.x) * side.x) +
                           static_cast<X87>(flown.y) * side.y);
    bool turn = false;
    if (m_swarmMaxDeltaH != 0.0f && m_swarmLimitH != 0.0f && !(math::abs(lateral) <= m_swarmLimitH))
        turn = true;
    else if (m_swarmMaxDeltaV != 0.0f && m_swarmLimitV != 0.0f && !(math::abs(flown.y) <= m_swarmLimitV))
        turn = true;
    else if (!(flown.y > kSwarmDrop))
        turn = true;
    if (!turn)
        return;
    MTRandom& random = GameRandom::get(); // MA 0x000c74a0
    auto heading = static_cast<float>(math::atan2(line.x, line.z) * kRadToDeg);
    const auto across = static_cast<float>(math::sqrtClamped(
        static_cast<float>(static_cast<X87>(line.z) * line.z + static_cast<X87>(line.x) * line.x)));
    auto pitch = static_cast<float>(math::atan2(-line.y, across) * kRadToDeg);
    if (m_swarmLimitH != 0.0f && lateral > m_swarmLimitH) {
        heading = static_cast<float>(random.randFloatRange(m_swarmMinDeltaH, m_swarmMaxDeltaH) + heading);
    } else if (m_swarmLimitH != 0.0f && lateral < m_swarmLimitH) {
        heading = static_cast<float>(heading - random.randFloatRange(m_swarmMinDeltaH, m_swarmMaxDeltaH));
    }
    if (m_swarmLimitV != 0.0f && flown.y < m_swarmLimitV) {
        pitch = static_cast<float>(pitch - random.randFloatRange(m_swarmMinDeltaV, m_swarmMaxDeltaV));
    } else if (m_swarmLimitV != 0.0f && flown.y > m_swarmLimitV) {
        pitch = static_cast<float>(random.randFloatRange(m_swarmMinDeltaV, m_swarmMaxDeltaV) + pitch);
    }
    m_body->state().heading = heading; // +0x74
    m_body->state().pitch = pitch;     // +0x78
}

// MA 0x0012aa80
void MAProjectile::endSpread() {
    if (m_body == nullptr) // OpenMA
        return;
    const Vec3& at = m_body->state().position;
    const auto dx = static_cast<float>(static_cast<X87>(m_spreadAim.x) - at.x);
    const auto dy = static_cast<float>(static_cast<X87>(m_spreadAim.y) - at.y);
    const auto dz = static_cast<float>(static_cast<X87>(m_spreadAim.z) - at.z);
    const auto heading = static_cast<float>(math::atan2(dx, dz) * kRadToDeg);
    const auto across = static_cast<float>(
        math::sqrtClamped(static_cast<float>(static_cast<X87>(dz) * dz + static_cast<X87>(dx) * dx)));
    const auto pitch = static_cast<float>(math::atan2(-dy, across) * kRadToDeg);
    m_body->setMaxSpeed(m_savedMaxSpeed); // MA 0x00216f10
    m_swarmer = false;
    if (m_seeker && m_targetUid != 0) {
        updateHoming(false);
        return;
    }
    m_body->state().heading = heading;
    m_body->state().pitch = pitch;
}

// MA 0x0012a050
X87 MAProjectile::pitchOf(const Vec3& dir, bool flipped) {
    const float x = dir.x;
    const float y = dir.y;
    const float z = dir.z;
    const auto across = static_cast<float>(
        math::sqrtClamped(static_cast<float>(static_cast<X87>(x) * x + static_cast<X87>(z) * z)));
    if (!flipped)
        return math::atan2(-y, across) * kRadToDeg;
    // The original also wraps the heading atan2(x, z) * 57.3 to (-180, 180]
    // and drops the answer.
    return math::atan2(-y, -across) * kRadToDeg;
}

// MA 0x0012a610: a projectile with a target homes on the target's body
// (plus the target offset) when the target still exists, else on the last
// target point. A target behind it (the direction's dot with the body's
// forward below -0.8) and closer than the speed's turning distance (speed /
// (max rotation speed in radians)) ends the homing. With both a free and a
// drive velocity, the direction is the target's, at the body's speed, less
// the free velocity. Of the heading and pitch towards the target and the
// heading turned half round with the flipped pitch, the pair nearer to the
// current angles wins; the body steers to it (or snaps to it). The distance
// flown grows by the speed times the frame time; false once it is past the
// seek distance.
bool MAProjectile::updateHoming(bool snap) {
    if (m_targetUid == 0)
        return true;
    if (m_body == nullptr) // OpenMA
        return true;
    MoePhysicsBody* body = m_body;
    const auto towards = [&] {
        const Vec3& at = body->state().position;
        return Vec3{static_cast<float>(static_cast<X87>(m_targetPoint.x) - at.x),
                    static_cast<float>(static_cast<X87>(m_targetPoint.y) - at.y),
                    static_cast<float>(static_cast<X87>(m_targetPoint.z) - at.z)};
    };
    Vec3 d = towards();
    MoeEntity* target =
        m_library != nullptr ? m_library->findByUid(m_targetUid, true) : nullptr; // MA 0x0006bf50
    if (target != nullptr) {
        // MACorporal::GetPhysicsBody (MA 0x000e5e30), asked twice.
        MACorporal* corporal = asCorporal(target);
        MoePhysicsBody* targetBody = corporal != nullptr ? corporal->physicsBody() : nullptr;
        if (targetBody != nullptr) { // OpenMA: the original reads the target as a corporal
            const Vec3& p = targetBody->state().position;
            m_targetPoint = Vec3{static_cast<float>(static_cast<X87>(p.x) + m_targetOffset.x),
                                 static_cast<float>(static_cast<X87>(m_targetOffset.y) + p.y),
                                 static_cast<float>(static_cast<X87>(m_targetOffset.z) + p.z)};
            d = towards();
        }
    }
    Vec3 dir = d;
    dir.normalize(); // MA 0x00037c50
    Vec3 forward;
    body->getForward(forward); // MA 0x002191e0
    const X87 dot = (static_cast<X87>(dir.y) * forward.y + static_cast<X87>(dir.z) * forward.z) +
                    static_cast<X87>(dir.x) * forward.x;
    if (dot < kBehindDot) {
        auto turning = static_cast<float>(body->state().getSpeed()); // MA 0x0021b0b0
        if (body->maxRotationSpeed() != 0.0f)                        // +0x120
            turning = static_cast<float>(turning / (static_cast<X87>(body->maxRotationSpeed()) * kDegToRad));
        const auto lengthArg = static_cast<float>(
            (static_cast<X87>(d.z) * d.z + static_cast<X87>(d.y) * d.y) + static_cast<X87>(d.x) * d.x);
        (void)math::sqrtClamped(lengthArg); // computed twice in the original
        if (math::sqrtClamped(lengthArg) < turning) {
            m_seeker = false;
            return true;
        }
    }
    const Vec3 free = body->freeState().velocity; // +0x1ac
    const Vec3 velocity = body->state().velocity; // +0x54
    if ((static_cast<X87>(free.z) * free.z + static_cast<X87>(free.y) * free.y) +
                static_cast<X87>(free.x) * free.x !=
            0.0 &&
        (static_cast<X87>(velocity.z) * velocity.z + static_cast<X87>(velocity.y) * velocity.y) +
                static_cast<X87>(velocity.x) * velocity.x !=
            0.0) {
        d.normalize();
        const X87 speed = engine::vec3Length(velocity); // MA 0x00037c20
        const X87 x = d.x * speed;
        const auto y = static_cast<float>(d.y * speed);
        const auto z = static_cast<float>(d.z * speed);
        d.x = static_cast<float>(x - free.x);
        d.y = static_cast<float>(static_cast<X87>(y) - free.y);
        d.z = static_cast<float>(static_cast<X87>(z) - free.z);
    }
    float heading = static_cast<float>(math::atan2(d.x, d.z) * kRadToDeg);
    float pitch = static_cast<float>(pitchOf(d, false));
    const auto turned = static_cast<float>(
        math::wrapDegrees180(static_cast<float>(math::atan2(d.x, d.z) * kRadToDeg + kHalfTurn)));
    const auto turnedPitch = static_cast<float>(pitchOf(d, true));
    const float currentHeading = body->state().heading; // +0x74
    const float currentPitch = body->state().pitch;     // +0x78
    const auto headingOff = static_cast<float>(
        math::abs(static_cast<float>(pending::angleDifference(currentHeading, heading)))); // MA 0x00114070
    const auto direct =
        static_cast<float>(math::abs(static_cast<float>(pending::angleDifference(currentPitch, pitch))) +
                           static_cast<X87>(headingOff));
    const auto turnedHeadingOff =
        static_cast<float>(math::abs(static_cast<float>(pending::angleDifference(currentHeading, turned))));
    const X87 viaTurned = math::abs(static_cast<float>(pending::angleDifference(currentPitch, turnedPitch))) +
                          static_cast<X87>(turnedHeadingOff);
    if (viaTurned < direct) {
        heading = turned;
        pitch = turnedPitch;
    }
    if (!snap) {
        body->setTargetAngle(0, heading, true, 1.0f); // MA 0x002179e0
        body->setTargetAngle(1, pitch, true, 1.0f);
    } else {
        body->state().heading = heading;
        body->state().pitch = pitch;
    }
    const auto dt = static_cast<float>(frameDt());
    const X87 flown = body->state().getSpeed() * dt + m_distanceFlown;
    m_distanceFlown = static_cast<float>(flown);
    return !(flown > m_seekDistance);
}

// --- hits ---------------------------------------------------------------------------------------

// MA 0x00129cd0
void MAProjectile::buildHitRay(Ray& ray, float& length) const {
    const Vec3& last = m_body->prevState().position; // +0x04
    const Vec3& at = m_body->state().position;       // +0x48
    Vec3 move{static_cast<float>(static_cast<X87>(at.x) - last.x),
              static_cast<float>(static_cast<X87>(at.y) - last.y),
              static_cast<float>(static_cast<X87>(at.z) - last.z)};
    length = static_cast<float>(move.normalize()); // MA 0x00037c50
    ray.origin = last;
    ray.dir = move;
    const X87 backX = static_cast<X87>(move.x) * kHitRayBack;
    const X87 backY = static_cast<X87>(move.y) * kHitRayBack;
    const auto backZ = static_cast<float>(static_cast<X87>(move.z) * kHitRayBack);
    ray.origin.x = static_cast<float>(ray.origin.x - backX);
    ray.origin.y = static_cast<float>(ray.origin.y - backY);
    ray.origin.z = ray.origin.z - backZ;
    length = length + kHitRayExtra;
}

// MA 0x00129d90
bool MAProjectile::queryHit(const Ray& ray, float length, engine::SceneQueryResult& result) {
    MoeEntity* shooter = m_library != nullptr ? m_library->findByUid(m_shooterUid, true) : nullptr;
    HitFilter filter(shooter);
    engine::SceneQuery query;
    query.initRayFiltered(ray, length, &filter); // MA 0x00051fb0
    query.type = static_cast<std::int32_t>(engine::SceneQueryType::Type3);
    query.wantDetails = true;
    engine::SceneMgr* scene = World::get().sceneMgr(); // MA 0x0002fba0
    if (scene == nullptr)                              // OpenMA
        return false;
    return scene->rayQuery(query, result); // MA 0x0004b7c0
}

// MA 0x0012a330: for an executing projectile whose body has a last position
// (its squared length at least 0.01), the ray of this frame's move (from
// 0.1 of the move behind the last position, 0.2 longer) is cast through the
// scene; on a hit, the projectile gets a damage message from what it hit
// and what it hit one from the projectile, each with an impact of the
// sender's body (a corporal's; none otherwise) at the hit point with the
// hit's normal, the hit entity and the hit node; the projectile's node moves
// to the hit point. Both messages are delivered after the Execute pass; the
// projectile's own one is its impact (OnImpact).
void MAProjectile::checkHit() {
    if (!hasFlag(engine::moe_flag::ExecuteEnabled) || m_body == nullptr)
        return;
    const Vec3& last = m_body->prevState().position;
    if ((static_cast<X87>(last.x) * last.x + static_cast<X87>(last.y) * last.y) +
            static_cast<X87>(last.z) * last.z <
        kMinLastPosition2)
        return;
    Ray ray;
    float length = 0.0f;
    buildHitRay(ray, length);
    if (length < kMinHitRay)
        return;
    engine::SceneQueryResult result;
    if (!queryHit(ray, length, result))
        return;
    auto* hit = static_cast<MoeEntity*>(result.node != nullptr ? result.node->owner() : nullptr); // +0x150
    const Vec3 point = ray.pointAt(result.distance); // MA 0x001f7d50
    MoePhysicsBody* hitBody = nullptr;
    if (hit != nullptr && hit->isKindOf(classId("MACorporal"))) { // 0x00387df4 (after an unused IsExactly)
        if (MACorporal* corporal = asCorporal(hit); corporal != nullptr)
            hitBody = corporal->physicsBody(); // MA 0x000e5e30
    }
    engine::MoeImpactInfo fromHit;
    fromHit.initFromBody(hitBody); // MA 0x0021b030
    fromHit.leverArm = point;
    fromHit.normal = result.point;
    fromHit.other = hit;
    fromHit.contact = result.leaf;
    MADamageMsg toProjectile(this, hit); // MA 0x00188670 (receiver, sender)
    toProjectile.impact = fromHit;
    toProjectile.post(); // MA 0x00188760
    engine::MoeImpactInfo fromProjectile;
    fromProjectile.initFromBody(m_body);
    fromProjectile.leverArm = point;
    fromProjectile.normal = result.point;
    fromProjectile.other = hit;
    fromProjectile.contact = result.leaf;
    MADamageMsg toHit(hit, this);
    toHit.impact = fromProjectile;
    toHit.post();
    if (m_node != nullptr)          // OpenMA
        m_node->setPosition(point); // slot 12
}

// MA 0x0012af80
void MAProjectile::handleMessage(engine::MoeMsg& msg) {
    if (msg.type() == MADamageMsg::kType)
        onImpact(msg);
}

// MA 0x0012ab70: a damage message from something (the hit check's, or a
// collision's): the body takes the impact; the impact effects at the hit
// point (the impact's lever arm, which the hit check sets to the point),
// the death effect unless fused, the blast; a player's shot leaves the point
// in MAGameState; the projectile is deleted.
void MAProjectile::onImpact(const engine::MoeMsg& msg) {
    MoeEntity* sender = entityOf(msg.sender()); // the folded +0x0c getter MA 0x00071660
    if (sender == nullptr)
        return;
    const MADamageMsg* damage = MADamageMsg::from(msg);
    if (damage == nullptr) // OpenMA: the type was checked by the caller
        return;
    if (m_body != nullptr)
        m_body->applyImpact(damage->impact, true); // MA 0x00219710
    const Vec3 point = damage->impact.leverArm;    // +0x38 of the message
    spawnImpactEffects(point, sender);
    if (!m_fused)
        spawnDeathEffect(point, m_missEffect);
    m_blast.fire(point, this);               // MA 0x0018ef00
    MAGameState& state = MAGameState::get(); // MA 0x000cbff0
    if (m_ownerIsPlayer)
        state.setLastPlayerImpact(point); // +0x9f0
    setPendingDelete(true);
}

// MA 0x0012a290
void MAProjectile::spawnImpactEffects(const Vec3& point, MoeEntity* hit) {
    bool antiMissile = false;
    MoeEntity* barrel = m_library != nullptr ? m_library->findByUid(m_barrelUid, true) : nullptr;
    if (barrel != nullptr && pending::MABarrel_isAntiMissile(barrel)) // +0xd8
        antiMissile = true;
    const std::int32_t zone = zoneHitEffect(point, hit);
    if (zone > 0)
        spawnHitEffectAt(point, static_cast<std::uint32_t>(zone), hit, false, false);
    if (antiMissile || m_fused || zone < 1)
        spawnHitEffectAt(point, m_hitEffect, hit, antiMissile, m_fused);
}

// MA 0x00128ad0
std::int32_t MAProjectile::zoneHitEffect(const Vec3& point, MoeEntity* hit) {
    if (hit == nullptr || !hit->isExactly(classId("MATerrain"))) // 0x00387d30
        return 0;
    void* info = MATerrainInfo::get(); // MA 0x0013b9f0
    if (info == nullptr)
        return 0;
    const auto inZone = [&](std::int32_t zone) {
        return pending::MATerrainInfo_isInZone(info, 0, zone, point.x, point.z); // MA 0x0013baa0
    };
    if (inZone(3) || inZone(4) || inZone(5))
        return pending::MATerrainInfo_zoneEffect(info, 3, m_isLarge); // MA 0x0013ba30
    // Zones 3 and 4 asked again (no longer in them).
    if (inZone(3) || inZone(4))
        return 0;
    return pending::MATerrainInfo_zoneEffect(info, -1, m_isLarge);
}

// MA 0x00129a50: unless the template is 0, the effect is spawned and
// activated, appended to the terrain entity and placed at the point with the
// projectile node's orientation (flag 0x1000 off). On a mech, tank, flyer,
// shield or building it is attached to what was hit. An anti-missile shot's
// effect lives for the barrel's anti-missile lifetime and, when the barrel
// has a parent, moves under the barrel's carrier, which keeps its UID; the
// projectile is then deleted. A fused shot's effect does its direct damage
// on the fuse's time. The effect takes the shooter's player index.
void MAProjectile::spawnHitEffectAt(const Vec3& point, std::uint32_t templateUid, MoeEntity* hit,
                                    bool antiMissile, bool fused) {
    if (templateUid == 0 || kNoHitEffects)
        return;
    MoeEntity* effect = World::get().spawnTemplate(m_library, templateUid, true, true, true); // MA 0x000cb450
    if (effect == nullptr)
        return;
    // The original asks whether it is an MAEffect (0x00388de8) and the
    // library for its root, and uses neither answer.
    if (MoeEntity* terrain = pending::TerrainEntity(); terrain != nullptr) // 0x00387d34
        effect->attachTo(terrain, true);                                   // MA 0x00070bc0
    if (m_node != nullptr) {                                               // OpenMA
        Transform world = m_node->worldTransform();                        // MA 0x0004c220
        Vec3 placed;
        pending::placeEntity(placed, point, world, effect); // MA 0x0010a0c0
    }
    if (MACorporal* corporal = asCorporal(effect); corporal != nullptr)
        corporal->setCorporalFlags(corporal->corporalFlags() & ~kEffectFlagCleared); // +0x9c
    if (hit != nullptr && (hit->isExactly(classId("MAMech")) || hit->isExactly(classId("MATank")) ||
                           hit->isExactly(classId("MAFlyer")) || hit->isExactly(classId("MAEffectShield")) ||
                           hit->isExactly(classId("MABuilding"))))
        pending::MAEffect_attachTo(effect, hit, 0); // MA 0x00130d30
    if (antiMissile && m_library != nullptr) {
        MoeEntity* barrel = m_library->findByUid(m_barrelUid, true);
        if (barrel != nullptr) {
            pending::MAEffect_setKillTimer(effect, true,
                                           pending::MABarrel_antiMissileLifetime(barrel)); // +0xdc
            if (barrel->parent() != nullptr) {
                MoeEntity* carrier = m_library->findByUid(pending::MABarrel_ownerUid(barrel), true); // +0x98
                if (carrier != nullptr) {
                    effect->attachTo(carrier, true);
                    pending::MAMech_setAntiMissileEffect(carrier, effect->uid()); // +0x9a8
                    setPendingDelete(true);
                }
            }
        }
    }
    if (fused)
        pending::MAEffect_setDirectDamageTimer(effect, fused, m_fuseTime, m_fuseDamage); // MA 0x00130860
    pending::MAEffect_setPlayerIndex(effect, m_playerIndex);                             // +0x22c
}

// MA 0x00128be0
void MAProjectile::spawnDeathEffect(const Vec3& point, std::uint32_t templateUid) {
    if (templateUid == 0)
        return;
    MoeEntity* effect = World::get().spawnTemplate(m_library, templateUid, true, true, true); // MA 0x000cb450
    if (effect == nullptr) // OpenMA: the original assumes the spawn worked
        return;
    if (MoeEntity* terrain = pending::TerrainEntity(); terrain != nullptr) // 0x00387d34
        effect->attachTo(terrain, true);
    if (m_node != nullptr) {
        Transform world = m_node->worldTransform(); // MA 0x0004c220
        Vec3 placed;
        pending::placeEntity(placed, point, world, effect); // MA 0x0010a0c0
    }
    if (MACorporal* corporal = asCorporal(effect); corporal != nullptr)
        corporal->setCorporalFlags(corporal->corporalFlags() & ~kEffectFlagCleared);
    pending::MAEffect_setPlayerIndex(effect, m_playerIndex); // +0x22c
}

} // namespace ma::game
