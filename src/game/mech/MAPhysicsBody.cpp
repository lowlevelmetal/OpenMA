#include "game/mech/MAPhysicsBody.h"

#include "core/Geometry.h"
#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntity.h"
#include "engine/physics/MoePhysics.h"
#include "engine/render/VectorOps.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "engine/terrain/Terrain.h"
#include "game/ai/MAAIBrain.h"
#include "game/entity/MACorporal.h"
#include "game/mech/G07Pending.h"
#include "game/mech/MAMech.h"
#include "game/mech/MAMover.h"
#include "game/player/MAPlayer.h"
#include "game/units/MATank.h"
#include "game/world/World.h"
#include "game/world/terrain/MATerrain.h"
#include "game/world/terrain/MATerrainInfo.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::SceneNode;
namespace pending = g07_pending;

namespace {

// MA 0x002e854c: the height above the terrain IsOnGround allows.
constexpr float kOnGroundHeight = 0.05f;
// MA 0x0034da84, 0x0034da88: the slide's speed per second of sliding and its
// cap.
constexpr float kSlideRamp = 50.0f;
constexpr float kSlideMax = 70.0f;
// MA 0x0034da8c: the steepest slope (degrees) a body stands on.
constexpr float kSteepSlope = 7.0f;
// MA 0x002f6cc0: radians to degrees.
constexpr float kRadToDeg = 57.29578f;
// MA 0x002eaa64: the distance within which a hit pushes, and the probe's
// reach beyond a frame's fall.
constexpr float kPushReach = 2.0f;
// MA 0x002e9e64: the height above the terrain within which a resting body
// skips the probe.
constexpr float kRestHeight = 0.5f;
// MA 0x00311620 (a double): the probe ray's start above the position.
constexpr double kProbeStart = 1.25;
// MA 0x0031161c: the vertical speed at or below which the probe reaches
// |speed| instead of 2.5.
constexpr float kProbeFastFall = -2.5f;
// MA 0x002e9de8: the probe's reach below the last ground height.
constexpr float kProbeBelow = 5.0f;
// MA 0x002e8678: the probe's landing height above its hit.
constexpr float kProbeLift = 0.1f;
// MA 0x002fc334: a hit normal's y below which the surface is a slope.
constexpr float kSlopeNormalY = 0.9f;
// MA 0x002eaa64 (the same 2.0f): the free vertical speed below which a body
// on the ground follows the terrain.
constexpr float kFreeRiseLimit = 2.0f;
// MA 0x002e8dc4: -1, the backwards sign of the animation speed.
constexpr float kMinusOne = -1.0f;

// MA 0x000628a0 Terrain::GetHeight on the terrain global (0x00387d38), which
// writes the height into the point it is given. OpenMA: 0 without a terrain
// (MATerrain, unit G17, makes it; the original has one in every level).
float terrainHeight(Vec3& probe) {
    const engine::Terrain* terrain = MATerrain::terrain();
    return terrain != nullptr ? terrain->getHeight(probe) : 0.0f;
}

bool isOwnerExactly(const MoeEntity* owner, const char* name) {
    return owner != nullptr && owner->isExactly(classId(name));
}

} // namespace

// --- MAGroundProbeFilter --------------------------------------------------------------------

// MA 0x00187210 MAGroundProbeFilter::Accept
bool MAGroundProbeFilter::accept(SceneNode* node) {
    auto* e = static_cast<MoeEntity*>(node->owner()); // node +0x150
    if (e == nullptr || e == m_owner)
        return false;
    if (e->isExactly(classId("MATerrain")) || !e->isCollidable()) // slot 6
        return false;
    if (e->isExactly(classId("MACorporal")) &&
        (static_cast<MACorporal*>(e)->corporalFlags() & corporal_flag::TreeGroup))
        return false;
    if (e->isExactly(classId("MAEffectShield")) || e->isExactly(classId("MABuildingDestroyed")))
        return false;
    if (e->isKindOf(classId("MAMover")) &&
        (static_cast<MACorporal*>(e)->corporalFlags() & corporal_flag::MechCrush))
        return false;
    return !e->isExactly(classId("MAPowerUp"));
}

// --- lifetime ----------------------------------------------------------------------------------

// MA 0x001871a0 MAPhysicsBody::MAPhysicsBody
MAPhysicsBody::MAPhysicsBody(MACorporal* owner) : m_owner(owner) {}

// MA 0x001870c0, MA 0x000f10d0 (scalar deleting)
MAPhysicsBody::~MAPhysicsBody() = default;

// --- small helpers ------------------------------------------------------------------------------

// MA 0x00187110
bool MAPhysicsBody::inImpassableZone(const Vec3& pos) {
    const MATerrainInfo* info = MATerrainInfo::get(); // MA 0x0013b9f0
    // MA 0x0013baa0 MATerrainInfo::IsInZone
    return info != nullptr && info->isInZone(0, MATerrainInfo::ImpassableAll, pos.x, pos.z) != 0;
}

// MA 0x00187140 MAPhysicsBody::AddSlopeContact
void MAPhysicsBody::setSlopeContact(bool on, const Vec3& normal) {
    m_slopeContact = on;
    m_pushDir = normal;
    m_push = false;
}

// MA 0x00187170
void MAPhysicsBody::setPush(bool on, const Vec3& direction) {
    m_push = on;
    m_pushDir = direction;
    m_slopeContact = false;
}

// MA 0x00187520 MAPhysicsBody::IsOnGround
bool MAPhysicsBody::isOnGround(const Vec3& pos) {
    const float y = pos.y;
    return static_cast<X87>(y) - MATerrain::getHeight(pos) < kOnGroundHeight;
}

// MA 0x001870e0
Vec3& MAPhysicsBody::groundNormal(Vec3& out, const engine::MoeMotionState& state) {
    // MATerrain::GetNormal(out, the state, whose first field is the position).
    MATerrain::getNormal(out, state.position);
    return out;
}

// MA 0x001873e0 MAPhysicsBody::TerrainSlopeNormal: the heights at x + d,
// x - d, z + d and z - d (Terrain::GetHeight on the terrain 0x00387d38,
// each rounded but the last); with s = 2d, b = h(x+d) - h(x-d) (rounded)
// and e = h(z+d) - h(z-d), the normal (e*0 - s*b, s*s, b*0 - e*s),
// normalized.
void MAPhysicsBody::terrainSlopeNormal(const Vec3& pos, Vec3& out, float d) {
    Vec3 p{static_cast<float>(static_cast<X87>(d) + pos.x), pos.y, pos.z};
    const float hxPlus = terrainHeight(p);
    p.x = static_cast<float>(static_cast<X87>(pos.x) - d);
    const float hxMinus = terrainHeight(p);
    p.x = pos.x;
    p.z = static_cast<float>(static_cast<X87>(d) + pos.z);
    const float hzPlus = terrainHeight(p);
    p.z = static_cast<float>(static_cast<X87>(pos.z) - d);
    const auto span = static_cast<float>(static_cast<X87>(d) + d);
    const auto b = static_cast<float>(static_cast<X87>(hxPlus) - hxMinus);
    const X87 e = static_cast<X87>(hzPlus) - terrainHeight(p);
    Vec3 n{static_cast<float>(e * 0.0f - static_cast<X87>(span) * b),
           static_cast<float>(static_cast<X87>(span) * span),
           static_cast<float>(static_cast<X87>(b) * 0.0f - e * span)};
    (void)n.normalize(); // MA 0x00037c50
    out = n;
}

// --- zones ----------------------------------------------------------------------------------------

// MA 0x00187550: the layer of zone 0 (impassable) always; a player's also
// layer 8; a mover that is not a flyer also layer 1, layers 4 (not for a
// tank with +0x8a5) and 7 unless a player's, and, unless a 'Mech, layers 6
// (unless a player's), 2 and 3 (not for a tank with +0x8a5). The mask is
// then valid, also without terrain info (0).
void MAPhysicsBody::computeZoneMask() {
    std::uint32_t mask = 0;
    if (const MATerrainInfo* info = MATerrainInfo::get()) { // MA 0x0013b9f0
        // MA 0x0013ba70: the channel's bitfield; its mask (+0x10).
        const auto layerBits = [info](std::int32_t n, std::uint32_t& into) {
            if (const TerrainBitfield* layer = info->channel(0, n))
                into |= layer->mask;
        };
        if (const TerrainBitfield* layer = info->channel(0, 0))
            mask = layer->mask;
        // OpenMA: the original asks the owner's parent for its class even
        // when there is none (a crash); no parent is no player.
        MoeEntity* parent = m_owner->parent();
        const bool player = parent != nullptr && parent->isExactly(classId("MAPlayer"));
        if (player)
            layerBits(8, mask);
        if (!m_owner->isKindOf(classId("MAFlyer")) && m_owner->isKindOf(classId("MAMover"))) {
            bool tankFlag = false;
            if (m_owner->isExactly(classId("MATank")))
                tankFlag = static_cast<const MATank*>(m_owner)->isBoat(); // MATank +0x8a5 (unit G10)
            layerBits(1, mask);
            if (const TerrainBitfield* layer = info->channel(0, 4); layer && !tankFlag && !player)
                mask |= layer->mask;
            if (const TerrainBitfield* layer = info->channel(0, 7); layer && !player)
                mask |= layer->mask;
            if (!m_owner->isKindOf(classId("MAMech"))) {
                if (const TerrainBitfield* layer = info->channel(0, 6); layer && !player)
                    mask |= layer->mask;
                layerBits(2, mask);
                if (const TerrainBitfield* layer = info->channel(0, 3); layer && !tankFlag)
                    mask |= layer->mask;
            }
        }
    }
    m_zoneMask = mask;
    m_zoneMaskValid = true;
}

// MA 0x001880b0
std::uint32_t MAPhysicsBody::zoneMask() {
    if (!m_zoneMaskValid)
        computeZoneMask();
    return m_zoneMask;
}

// MA 0x001880d0
bool MAPhysicsBody::isZoneAllowed(const Vec3& pos) {
    bool tankFlag = false;
    if (m_owner->isExactly(classId("MATank")))
        tankFlag = static_cast<const MATank*>(m_owner)->isBoat(); // MATank +0x8a5 (unit G10)
    if (const MATerrainInfo* info = MATerrainInfo::get()) {
        if (!m_zoneMaskValid)
            computeZoneMask();
        const std::uint32_t mask = m_zoneMask;
        const std::uint32_t zone = info->zoneBitsAt(pos.x, pos.z); // MA 0x0013bb00
        if ((mask & zone) != 0 || (tankFlag && zone == 0))
            return false;
    }
    return true;
}

// --- the drive -----------------------------------------------------------------------------------

// MA 0x001872d0 MAPhysicsBody::ComputeDriveVelocity
Vec3& MAPhysicsBody::computeDriveVelocity(Vec3& out, std::uint32_t dtMs) {
    Vec3 drive;
    MoePhysicsBody::computeDriveVelocity(drive, dtMs); // MA 0x00219360
    if (isOwnerExactly(m_owner, "MAMech") && m_driveEnabled && m_slideTime == 0.0f &&
        m_targetState.getSpeed() != 0.0) {
        auto speed = static_cast<float>(engine::vec3Length(drive)); // MA 0x00037c20
        Vec3 forward;
        getForward(forward); // MA 0x002191e0
        const X87 along = (static_cast<X87>(forward.z) * drive.z + static_cast<X87>(forward.y) * drive.y) +
                          static_cast<X87>(forward.x) * drive.x;
        if (along < 0.0f)
            speed = static_cast<float>(static_cast<X87>(speed) * kMinusOne);
        asMech(m_owner)->applyAnimSpeed(speed, forward); // MA 0x000f25f0
        out = forward;
        return out;
    }
    out = drive;
    return out;
}

// MA 0x001876f0
void MAPhysicsBody::applyCorrectionSpeed(float speed, Vec3& vel) {
    if (!isOwnerExactly(m_owner, "MAMech") || !m_driveEnabled)
        return;
    if (m_targetState.getSpeed() == 0.0)
        return;
    Vec3 forward;
    getForward(forward);
    const X87 along = (static_cast<X87>(forward.y) * vel.y + static_cast<X87>(forward.z) * vel.z) +
                      static_cast<X87>(forward.x) * vel.x;
    if (along < 0.0f)
        speed = static_cast<float>(static_cast<X87>(speed) * kMinusOne);
    asMech(m_owner)->applyAnimSpeed(speed, forward); // MA 0x000f25f0
}

// --- the ground probe ------------------------------------------------------------------------------

// MA 0x00187b80 MAPhysicsBody::PushOffMover
bool MAPhysicsBody::pushOffMover(const engine::SceneQueryResult& hit) {
    if (hit.node == nullptr)
        return false;
    auto* e = static_cast<MoeEntity*>(hit.node->owner());
    if (e == nullptr || !e->isKindOf(classId("MAMover")))
        return false;
    if (!(hit.distance < kPushReach))
        return false;
    const bool tankHeld =
        e->isExactly(classId("MATank")) && static_cast<const MATank*>(e)->isBoat(); // +0x8a5
    auto* other = static_cast<MACorporal*>(e);
    if (!tankHeld && !(other->corporalFlags() & corporal_flag::MechCrush)) {
        engine::MoePhysicsBody* theirs = other->physicsBody();
        if (theirs != nullptr) { // OpenMA: a mover without a body pushes nothing
            m_pushDir = m_state.position - theirs->state().position; // MA 0x000300e0 Vec3::Sub
            m_pushDir.y = 0.0f;
            (void)m_pushDir.normalize();
            setPush(true, m_pushDir);
        }
    }
    return true;
}

// MA 0x00187c60 MAPhysicsBody::PushOffBuilding
bool MAPhysicsBody::pushOffBuilding(const engine::SceneQueryResult& hit) {
    if (!isOwnerExactly(m_owner, "MAMech") || !m_steerToAngle)
        return false;
    MoeEntity* parent = m_owner->parent();
    if (parent != nullptr && parent->isExactly(classId("MAPlayer")))
        return false;
    if (hit.node == nullptr)
        return false;
    auto* e = static_cast<MoeEntity*>(hit.node->owner());
    // OpenMA: the original asks a missing owner for its class (a crash).
    bool building = e != nullptr && e->isKindOf(classId("MABuilding"));
    if (building && static_cast<MACorporal*>(e)->isBridge()) // +0x16d
        building = false;
    if (e == nullptr || !building)
        return false;
    if (!(hit.distance < kPushReach))
        return false;
    engine::MoePhysicsBody* theirs = static_cast<MACorporal*>(e)->physicsBody();
    if (theirs == nullptr) // OpenMA: no body, no push
        return false;
    m_pushDir = m_state.position - theirs->state().position;
    m_pushDir.y = 0.0f;
    (void)m_pushDir.normalize();
    setPush(true, m_pushDir);
    return true;
}

// MA 0x00187d60 MAPhysicsBody::GetGroundHeight(pos): the terrain's height
// for anything but a mover, a power-up or a falling wreck, and for those
// when resting within 0.5 of the terrain without contacts. Otherwise a ray
// is cast down from 1.25 above the position, as far as the larger of 2.5
// (|vy| when falling faster than 2.5) and 5 below the last ground height,
// through the nodes MAGroundProbeFilter accepts. A hit lands 0.1 above its
// point; a slope (normal y below 0.9) within this frame's fall + 2 makes a
// slope contact while not rising; a corporal hit within that reach is
// stomped by a 'Mech; a bridge marks the body on a bridge, any other mover
// may push this one off (and then the ground is no higher than the
// position); a building may push an AI 'Mech off. The body rests when no
// surface was found above the terrain; the higher of the two is the ground.
X87 MAPhysicsBody::groundHeight(const Vec3& pos) {
    const auto terrain = static_cast<float>(MATerrain::getHeight(pos));
    if (m_owner == nullptr) // OpenMA: the original has no ownerless body
        return terrain;
    if (!m_owner->isKindOf(classId("MAMover")) && !m_owner->isExactly(classId("MAPowerUp")) &&
        !m_owner->isExactly(classId("MACorporalDestroyed")))
        return terrain;
    m_onBridge = false;
    if (static_cast<X87>(pos.y) - terrain < kRestHeight && m_contactCount == 0 && m_resting)
        return terrain;

    float ground = -1000.0f;                           // 0xc47a0000
    engine::SceneMgr* scene = World::get().sceneMgr(); // MA 0x0002fba0
    const Vec3 origin{pos.x, static_cast<float>(static_cast<X87>(pos.y) + kProbeStart), pos.z};
    const Vec3 down{0.0f, -1.0f, 0.0f};
    const float vy = m_state.velocity.y;
    float reach = vy > kProbeFastFall ? 2.5f : static_cast<float>(math::abs(vy));
    const X87 belowLast = (static_cast<X87>(pos.y) - m_state.groundHeight) + kProbeBelow;
    if (reach < belowLast)
        reach = static_cast<float>(belowLast);
    Ray ray;
    ray.set(origin, down); // MA 0x001f7d20
    MAGroundProbeFilter filter(m_owner);
    engine::SceneQuery query;
    query.initRayFiltered(ray, reach, &filter); // MA 0x00051fb0
    query.wantDetails = true;
    engine::SceneQueryResult hit;
    if (scene != nullptr && scene->rayQuery(query, hit)) { // MA 0x0004b7c0
        const Vec3 at = ray.pointAt(hit.distance);         // MA 0x001f7d50
        ground = static_cast<float>(static_cast<X87>(at.y) + kProbeLift);
        const auto dt = static_cast<float>(engine::gameTimer().frameDt());
        const auto fallReach = static_cast<float>(math::abs(vy) * dt + kPushReach);
        if (hit.point.y < kSlopeNormalY && hit.distance < fallReach && vy <= 0.0f)
            setSlopeContact(true, hit.point); // MA 0x00187140 with +0x294 set first
        bool blocker = false;
        auto* e = hit.node ? static_cast<MoeEntity*>(hit.node->owner()) : nullptr;
        if (e != nullptr && e->isKindOf(classId("MACorporal"))) {
            if (hit.distance < fallReach && isOwnerExactly(m_owner, "MAMech"))
                asMech(m_owner)->stomp(e); // MA 0x000f15d0
            if (static_cast<MACorporal*>(e)->isBridge())
                m_onBridge = true;
            else
                blocker = pushOffMover(hit);
            (void)pushOffBuilding(hit);
        }
        if (ground > pos.y && blocker)
            ground = pos.y;
    }
    m_resting = !(ground > terrain);
    return terrain > ground ? terrain : ground;
}

// --- the move ------------------------------------------------------------------------------------

// MA 0x00187790 MAPhysicsBody::ResolveSteepSlope(pos, vel, slideTime, dt): the
// slope at the position (TerrainSlopeNormal over 6, or the slope contact's
// normal); a slope steeper than 7 degrees (or any slope contact) whose
// downhill direction the velocity does not climb (or, again, a contact)
// slides the position downhill at min(50 * slideTime, 70) per second,
// through the contacts, onto the terrain unless on a contact; the slide time
// grows by dt, and goes back to 0 when the contacts stopped the slide. The
// slope contact is cleared.
void MAPhysicsBody::resolveSteepSlope(Vec3& pos, Vec3& vel, float slideTime, float dt) {
    // The terrain's normal (MA 0x00062ad0 Terrain::GetHeightAndNormal on the
    // terrain global with a copy of the position, the height dropped) is
    // replaced by TerrainSlopeNormal's at once. OpenMA: without a terrain
    // (unit G17) nothing is asked.
    Vec3 normal;
    if (const engine::Terrain* terrain = MATerrain::terrain()) {
        Vec3 probe = pos;
        (void)terrain->getHeightAndNormal(probe, normal);
    }
    terrainSlopeNormal(pos, normal, 6.0f);
    if (m_slopeContact)
        normal = m_pushDir;
    const float nx = normal.x;
    const float ny = normal.y;
    const float nz = normal.z;
    const auto horizontal = static_cast<float>(
        math::sqrtClamped(static_cast<float>(static_cast<X87>(nx) * nx + static_cast<X87>(nz) * nz)));
    const auto slope = static_cast<float>(math::atan2(horizontal, ny) * kRadToDeg);
    if (!(math::abs(slope) > kSteepSlope) && !m_slopeContact) {
        m_slopeContact = false;
        return;
    }
    // (0, ny, horizontal) turned a quarter turn about x (Math::SinCos of
    // pi/2, both rounded), then about y by the normal's heading.
    float s = 0.0f;
    float c = 0.0f;
    math::sinCos(math::kHalfPiF, &s, &c); // MA 0x001f5dc0
    const float rx = 0.0f;
    const auto ry = static_cast<float>(static_cast<X87>(c) * ny - static_cast<X87>(s) * horizontal);
    const auto rz = static_cast<float>(static_cast<X87>(c) * horizontal + static_cast<X87>(s) * ny);
    const auto heading = static_cast<float>(math::atan2(nx, nz));
    float sh = 0.0f;
    float ch = 0.0f;
    math::sinCos(heading, &sh, &ch);
    const X87 qz = static_cast<X87>(rz) * ch - static_cast<X87>(rx) * sh; // kept unrounded for the dot
    Vec3 slide{static_cast<float>(static_cast<X87>(rz) * sh + static_cast<X87>(rx) * ch), ry,
               static_cast<float>(qz)};
    const X87 climb = (static_cast<X87>(slide.y) * vel.y + qz * vel.z) + static_cast<X87>(slide.x) * vel.x;
    if (!(climb <= 0.0f) && !m_slopeContact) {
        m_slopeContact = false;
        return;
    }
    m_slideTime = slideTime;
    const X87 ramp = static_cast<X87>(kSlideRamp) * slideTime;
    auto speed = static_cast<float>(ramp);
    if (!(ramp < kSlideMax))
        speed = kSlideMax;
    (void)slide.normalize();
    const X87 sx = static_cast<X87>(slide.x) * speed;
    const X87 sy = static_cast<X87>(slide.y) * speed;
    slide.z = static_cast<float>(static_cast<X87>(slide.z) * speed);
    slide.x = static_cast<float>(sx * dt);
    slide.y = static_cast<float>(sy * dt);
    slide.z = static_cast<float>(static_cast<X87>(slide.z) * dt);
    const bool moved = math::fastLength3(slide.x, 0.0f, slide.z) != 0.0; // MA 0x001f5900
    resolveContacts(pos, slide);                                         // MA 0x00218d50
    pos.x = static_cast<float>(static_cast<X87>(slide.x) + pos.x);
    pos.y = static_cast<float>(static_cast<X87>(slide.y) + pos.y);
    pos.z = static_cast<float>(static_cast<X87>(slide.z) + pos.z);
    if (!m_slopeContact)
        pos.y = static_cast<float>(MATerrain::getHeight(pos));
    m_slideTime = static_cast<float>(static_cast<X87>(dt) + m_slideTime);
    if (!moved) {
        m_slopeContact = false;
        return;
    }
    const X87 after = math::fastLength3(slide.x, 0.0f, slide.z);
    m_slopeContact = false;
    if (after == 0.0)
        m_slideTime = 0.0f;
}

// MA 0x00187aa0: the x step is rounded before its sum, y and z are not.
void MAPhysicsBody::applyPush(Vec3& pos, Vec3& /*vel*/, float slideTime, float dt) {
    Vec3 dir = m_pushDir;
    if (m_push) {
        m_slideTime = slideTime;
        const X87 ramp = static_cast<X87>(kSlideRamp) * slideTime;
        auto speed = static_cast<float>(ramp);
        if (!(ramp < kSlideMax))
            speed = kSlideMax;
        (void)dir.normalize();
        const X87 ax = static_cast<X87>(dir.x) * speed;
        const X87 ay = static_cast<X87>(dir.y) * speed;
        const auto az = static_cast<float>(static_cast<X87>(dir.z) * speed);
        const auto tx = static_cast<float>(ax * dt);
        const X87 ty = ay * dt;
        const X87 tz = static_cast<X87>(az) * dt;
        pos.x = static_cast<float>(static_cast<X87>(tx) + pos.x);
        pos.y = static_cast<float>(ty + pos.y);
        pos.z = static_cast<float>(tz + pos.z);
        m_slideTime = static_cast<float>(static_cast<X87>(dt) + m_slideTime);
    }
    m_push = false;
}

// MA 0x00188150 MAPhysicsBody::Move(pos, vel, dtMs): MoePhysicsBody's move,
// then (not for projectiles, flyers or bodies without gravity) the game's
// ground rules:
//  1. A body standing on something above the terrain (its ground height
//     above the terrain's, at or below its height) with no push, slope
//     contact or impassable zone keeps the move.
//  2. A 'Mech in animation 0x15 climbing terrain above both positions
//     follows the slope at its horizontal step's length; any other body on
//     the ground (free vertical speed below 2) moves its velocity's length
//     along the rise to the new position's terrain, horizontally.
//  3. The zones: an impassable zone (or zone 8 for a player) blocks; a zone
//     in the mask blocks when steering to an angle (stop) or on the ground
//     (slide), unless a 'Mech in animation 0x15. An AI 'Mech steering to an
//     angle whose brain is in mode 2 and slot 57 answers is never blocked.
//  4. A slope contact or a blocked slide resolves the steep slope; a push
//     applies; a blocked stop takes the horizontal move back and stops the
//     horizontal velocity.
void MAPhysicsBody::move(Vec3& pos, Vec3& vel, std::uint32_t dtMs) {
    MoePhysicsBody::move(pos, vel, dtMs); // MA 0x00218380
    if (m_owner != nullptr && m_owner->isKindOf(classId("MAProjectile")))
        return;
    if (m_owner == nullptr) // OpenMA: the original has no ownerless body
        return;
    const X87 dt = engine::MoePhysics::msToSeconds(dtMs); // 0.001f (MA 0x002e9b94)
    const float slideTime = m_slideTime;
    m_slideTime = 0.0f;
    const auto dts = static_cast<float>(dt);
    const bool flyer = m_owner->isExactly(classId("MAFlyer"));
    if (m_gravityDisabled || flyer)
        return;

    Vec3& statePos = m_state.position;
    const auto terrain = static_cast<float>(MATerrain::getHeight(statePos));
    const float stateY = statePos.y;
    if (!m_push && !m_slopeContact && !inImpassableZone(pos) && m_state.groundHeight > terrain &&
        stateY >= m_state.groundHeight)
        return;

    bool climbingMech = false;
    if (m_owner->isExactly(classId("MAMech")) && asMech(m_owner)->animationIndex() == 0x15) {
        climbingMech = true;
        const X87 h = MATerrain::getHeight(pos);
        if (h - pos.y > 0.0f && h > m_state.position.y) {
            const auto rise = static_cast<float>(MATerrain::getHeight(pos) - m_state.position.y);
            Vec3 step = vel * dts; // MA 0x0004c6a0
            step.y = 0.0f;
            const auto across =
                static_cast<float>(math::fastLength3(step.x, step.y, step.z)); // MA 0x00030110
            Vec3 up{0.0f, rise, across};
            (void)up.normalize();
            const X87 a = static_cast<X87>(up.x) * across;
            const X87 b = static_cast<X87>(across) * up.y;
            const X87 c = static_cast<X87>(up.z) * across;
            auto length = static_cast<float>(math::abs(static_cast<float>((a + b) * 0.0f + c)));
            const Vec3 moveStep = vel * dts;
            const float stepY = moveStep.y;
            Vec3 dir{moveStep.x, 0.0f, moveStep.z};
            (void)dir.normalize();
            if (length < 0.0f)
                length = 0.0f;
            const auto dx = static_cast<float>(static_cast<X87>(length) * dir.x);
            X87 dy = static_cast<X87>(length) * dir.y;
            const auto dz = static_cast<float>(static_cast<X87>(length) * dir.z);
            if (stepY < 0.0f)
                dy = stepY;
            pos = Vec3{static_cast<float>(static_cast<X87>(dx) + statePos.x),
                       static_cast<float>(dy + statePos.y),
                       static_cast<float>(static_cast<X87>(dz) + statePos.z)};
        }
    } else if (isOnGround(statePos) && m_freeState.velocity.y < kFreeRiseLimit) {
        const auto rise = static_cast<float>(MATerrain::getHeight(pos) - m_state.position.y);
        Vec3 n = vel * dts;
        n.y = rise;
        (void)n.normalize();
        const X87 length = engine::vec3Length(vel) * dts; // MA 0x00037c20
        const X87 nx = static_cast<X87>(n.x) * length;
        const auto zeroY = static_cast<float>(length * 0.0f);
        const auto nz = static_cast<float>(static_cast<X87>(n.z) * length);
        pos = Vec3{static_cast<float>(nx + statePos.x),
                   static_cast<float>(static_cast<X87>(zeroY) + statePos.y),
                   static_cast<float>(static_cast<X87>(nz) + statePos.z)};
    }

    bool inZone = false;
    if (const MATerrainInfo* info = MATerrainInfo::get()) {
        inZone = inImpassableZone(pos);
        // OpenMA: the original asks a missing parent for its class (a crash).
        MoeEntity* parent = m_owner->parent();
        if (parent != nullptr && parent->isExactly(classId("MAPlayer")) &&
            info->isInZone(0, MATerrainInfo::ImpassablePlayer, pos.x, pos.z) != 0)
            inZone = true;
    }
    bool blocked = false;
    bool slides = false;
    if (inZone) {
        blocked = true;
    } else if (isZoneAllowed(pos)) {
        // free
    } else if (m_steerToAngle) {
        blocked = true;
    } else if (!climbingMech && isOnGround(statePos)) {
        blocked = true;
        slides = true;
    }
    if (isOwnerExactly(m_owner, "MAMech") && m_steerToAngle && asMech(m_owner)->isThrusting()) {
        MAMover* mover = asMover(m_owner);
        MAAIBrain* ai = mover ? mover->brain() : nullptr; // slot 42
        if (ai != nullptr && ai->m_moveMode == move_mode::Waypoints) // MAAIBrain +0x100
            blocked = false;
    }
    if (m_slopeContact || (blocked && slides)) {
        resolveSteepSlope(pos, vel, slideTime, dts);
        return;
    }
    if (m_push) {
        applyPush(pos, vel, slideTime, dts);
        return;
    }
    if (blocked && !slides && vel.lengthSquared() != 0.0) { // MA 0x00053e50
        pos.x = statePos.x;
        pos.z = statePos.z;
        vel.x = 0.0f;
        vel.z = 0.0f;
    }
}

} // namespace ma::game
