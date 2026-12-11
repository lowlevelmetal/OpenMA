#include "game/hud/MAPlayerHUD.h"

#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/scene/CameraNode.h"
#include "engine/spatial/Frustum.h"
#include "engine/spatial/Sphere.h"
#include "game/hud/EngageVolumes.h"
#include "game/hud/G14Pending.h"
#include "game/hud/ReticleCaster.h"
#include "game/hud/TargetFinder.h"
#include "game/mech/MAMover.h"
#include "game/mech/MechArmor.h"
#include "game/mission/MissionState.h"
#include "game/player/MAPlayer.h"
#include "game/world/GameClassIds.h"

namespace ma::game {

namespace pending = g14_pending;
using engine::MoeEntity;

namespace {

constexpr float kDegToRad = 0.017453292f;         // MA 0x002ea128
constexpr float kRadToDeg = 57.295776f;           // MA 0x002f6cc0
constexpr float kHalf = 0.5f;                     // MA 0x002e9e64
constexpr float kNearTargetDistance = 6.0f;       // MA 0x0034da80
constexpr float kKeepLockConeScale = 1.0f;        // MA 0x0034da68
constexpr float kKeepLockCylinderScale = 1.0f;    // MA 0x0034da6c
constexpr float kAcquireScale = 1.0f;             // MA 0x001861e0 (pushed 0x3f800000)
constexpr float kCloakVisibleAbove = 0.25f;       // MA 0x0034c550
constexpr float kPitchClampRadiusSq = 225.0f;     // MA 0x00308704
constexpr float kMarkerSpinRate = math::kHalfPiF; // MA 0x002ebc70: 90 degrees a second
constexpr float kMarkerMaxDistance = 100.0f;      // MA 0x003115fc
constexpr float kLockMarkerDistance = -1.0f;      // PlaceMarker's "lock marker" distance
constexpr std::uint32_t kChargeDelayMs = 500;     // MA 0x00186c80
constexpr std::uint32_t kTargetableFlag = 0x4000; // MACorporal +0x9c bit 14 (set by its constructor)
constexpr std::uint32_t kMaxCarats = 10;
// The carat bob (MA 0x001856c0): from 1 to 3 at 4 a second.
constexpr float kBobMax = 3.0f;   // MA 0x0034da70
constexpr float kBobSpeed = 4.0f; // MA 0x0034da74
constexpr float kBobMin = 1.0f;   // MA 0x0034da7c

// GetCaratBob's statics: the value (0x00389414, set on first use), its
// first-use bit (0x00389418) and the direction (the data byte 0x0034da78,
// 1: rising).
float g_bob = 0.0f;
bool g_bobInitialised = false;
bool g_bobRising = true;

// Defense on and jammed, or cloaked to 0.25 or less (a NaN level is not).
bool isHidden(const MoeEntity* entity, bool jammerCounts) {
    const MAMover* mover = asMover(const_cast<MoeEntity*>(entity));
    if (mover == nullptr || !(mover->moverFlags() & mover_flag::DefenseOn))
        return false;
    if (jammerCounts && mover->defenseType() == defense_type::TargetJammer)
        return true;
    return mover->defenseType() == defense_type::NullSignature && mover->cloakAlpha() <= kCloakVisibleAbove;
}

} // namespace

// MA 0x00185190 MAPlayerHUD::MAPlayerHUD
MAPlayerHUD::MAPlayerHUD() = default;

// MA 0x00186eb0, MA 0x00186e20 MAPlayerHUD::~MAPlayerHUD: the finder (its
// vectors, MA 0x00186dc0) and the caster (the no-op MA 0x000117e0) deleted
// first, then the reticle (MA 0x00197d60) and the base.
MAPlayerHUD::~MAPlayerHUD() {
    m_finder.reset();
    m_caster.reset();
}

// MA 0x00185360 MAPlayerHUD::Init. OpenMA: a second Init frees the first
// finder and caster (the original leaks them).
void MAPlayerHUD::init(engine::MoeEntityLibrary* library, engine::SceneMgr* scene, std::uint32_t cameraUid,
                       MoeEntity* vehicle) {
    PlayerTargeting::init(library, scene, cameraUid, vehicle);    // MA 0x00199770
    m_finder = std::make_unique<TargetFinder>(vehicle);           // MA 0x0019a5d0
    m_caster = std::make_unique<ReticleCaster>(m_scene, vehicle); // MA 0x00197b70
    if (m_vehicle != nullptr)
        m_reticle.loadResources(m_vehicle); // MA 0x001992b0
}

// MA 0x001850d0 MAPlayerHUD::SetCamera
void MAPlayerHUD::setCamera(std::uint32_t cameraUid) {
    if (m_followCamera != nullptr && m_followCamera != m_cameraEntity)
        pending::MACameraThird_setFollowTorso(m_followCamera, false); // MA 0x000e24e0
    PlayerTargeting::setCamera(cameraUid);                            // MA 0x00199330
    if (m_cameraEntity != nullptr && m_cameraEntity->isKindOf(class_ids::MACameraThird())) {
        m_followCamera = m_cameraEntity;
        pending::MACameraThird_setFollowTorso(m_followCamera, true);
        return;
    }
    m_followCamera = nullptr;
}

// MA 0x00185140 MAPlayerHUD::SetTargetingParams
void MAPlayerHUD::setTargetingParams(float range, float arc, float cylinderRadius, bool seeker,
                                     float timeToLock, float loseLockRate) {
    m_range = range;
    m_engageArc = arc;
    m_cylinderRadius = cylinderRadius;
    m_seekerGroup = seeker;
    m_timeToLock = timeToLock;
    m_loseLockRate = loseLockRate;
}

// MA 0x00186bb0 MAPlayerHUD::Update. The pitch and near-target clamps compute
// nothing the frame keeps (camera.md 10.1).
void MAPlayerHUD::update(bool groupInRange) {
    m_groupInRange = groupInRange;
    setCamera(m_cameraUid); // slot 3 (+0x0c)
    if (m_cameraNode == nullptr)
        return;
    updateMechAimRay();
    if (!computeReticleRay())
        return;
    m_aimPoint = m_reticleRay.pointAt(m_range); // MA 0x001f7d50
    if (!m_targetingDisabled && (!m_hasTargets || !m_stickyLock || targetsNeedReacquire()))
        acquireTargets();
    updateLockTimers();
    updateTargetAimPoints();
    clampTargetPitch();
    clampNearTargets(kNearTargetDistance, m_mechAimRay);
    updateLockMarkers();
    updateObjectiveCarats();
}

// MA 0x00186c80 MAPlayerHUD::Render. The original first calls slot 3 with the
// camera's UID, which Update called at the start of the game frame; it
// changes nothing then, unless the camera was deleted since (no draw). OpenMA
// (frame rate): a drawn frame does not write the HUD's camera or the
// third-person camera's torso flag; it looks the camera up read-only and
// draws nothing when the pointers Update left are no longer the camera's (the
// next game frame's Update refreshes them).
bool MAPlayerHUD::render() {
    MoeEntity* camera = m_library != nullptr ? m_library->findInUidMap(m_cameraUid) : nullptr;
    engine::CameraNode* node = camera != nullptr && camera->isKindOf(class_ids::MACamera())
                                   ? pending::MACamera_node(camera)
                                   : nullptr;
    if (camera != m_cameraEntity || node != m_cameraNode)
        return false;
    if (m_cameraEntity == nullptr || m_cameraNode == nullptr)
        return false;
    engine::ViewportRect viewport;
    m_cameraNode->camera()->viewport(&viewport); // mgD3DCamera slot 10 (+0x28)
    const std::int32_t metric = viewportMetric(m_engageArc);
    m_reticle.setGroupInRange(m_groupInRange); // +0x254 = +0x264
    float charge = 1.0f;
    MoeEntity* loadout = m_vehicle != nullptr ? m_vehicle->weaponLoadout() : nullptr; // +0xbc
    if (loadout != nullptr) {
        const std::int32_t group = m_vehicle->selectedWeaponGroup(); // +0x104
        if (pending::MAWeaponLoadout_groupTriggerHeldMs(loadout, group) > kChargeDelayMs)
            charge = static_cast<float>(pending::MAWeaponLoadout_groupChargeFraction(loadout, group));
    }
    std::int32_t mode = Reticle::ModeNone;
    if (m_hasTargets)
        mode = Reticle::ModeTargets;
    else if (m_reticleHit && m_hitDamageable)
        mode = m_hitFriendly ? Reticle::ModeFriendly : Reticle::ModeEnemy;
    const bool drawn = m_reticle.draw(m_reticleScreen, &viewport, metric, charge, mode); // MA 0x00198b30
    drawAllTargetInfo();
    return drawn;
}

// MA 0x001850c0 MAPlayerHUD::DrawMarkers
void MAPlayerHUD::drawMarkers(bool skip) {
    m_reticle.drawMarkers(skip); // MA 0x00198420
}

// MA 0x00185cc0 MAPlayerHUD::GetLockedEntity
MoeEntity* MAPlayerHUD::lockedEntity() const {
    if (!m_hasTargets || m_library == nullptr)
        return nullptr;
    TargetRecord record;
    if (!pending::TargetList_getCurrent(m_targets, 0, &record))
        return nullptr;
    MoeEntity* entity = m_library->findInUidMap(record.uid);
    if (entity == nullptr || !entity->isKindOf(class_ids::MACorporal()))
        return nullptr;
    return entity;
}

// MA 0x00185840 MAPlayerHUD::GetReticleRay
bool MAPlayerHUD::reticleRay(Ray* out, bool refresh) {
    if (m_hasTargets) {
        if (!refresh || m_cameraNode == nullptr)
            return false;
        computeReticleRay();
    }
    *out = m_reticleRay;
    return true;
}

// MA 0x001850a0 MAPlayerHUD::GetPrimaryTarget (a jump to TargetList::GetCurrent(0, out))
bool MAPlayerHUD::primaryTarget(TargetRecord* out) const {
    return pending::TargetList_getCurrent(m_targets, 0, out);
}

// MA 0x00185430 MAPlayerHUD::BuildEngageCone
EngageCone& MAPlayerHUD::buildEngageCone(EngageCone& out, float scale) const {
    const Vec3& apex = m_cameraNode->position(); // MA 0x0004c200
    Vec3 axis{static_cast<float>(static_cast<X87>(m_aimPoint.x) - apex.x),
              static_cast<float>(static_cast<X87>(m_aimPoint.y) - apex.y),
              static_cast<float>(static_cast<X87>(m_aimPoint.z) - apex.z)};
    const auto length = static_cast<float>(axis.normalize()); // MA 0x00037c50
    const auto halfAngle = static_cast<float>(static_cast<X87>(scale) * m_engageArc);
    return out.set(m_cameraNode->position(), axis, length, halfAngle); // MA 0x0019ab10
}

// MA 0x001854b0 MAPlayerHUD::BuildEngageCylinder
EngageCylinder& MAPlayerHUD::buildEngageCylinder(EngageCylinder& out, float scale) const {
    const Vec3& apex = m_cameraNode->position(); // MA 0x0004c200
    const Vec3 axis{static_cast<float>(static_cast<X87>(m_aimPoint.x) - apex.x),
                    static_cast<float>(static_cast<X87>(m_aimPoint.y) - apex.y),
                    static_cast<float>(static_cast<X87>(m_aimPoint.z) - apex.z)};
    const auto radius = static_cast<float>(static_cast<X87>(scale) * m_cylinderRadius);
    return out.set(m_cameraNode->position(), axis, radius); // MA 0x0019ada0
}

// MA 0x00185520 MAPlayerHUD::ComputeReticleRay. The screen point's sums are
// stored as floats; the distance's squares are summed z, x, then y.
bool MAPlayerHUD::computeReticleRay() {
    engine::ViewportRect viewport;
    m_cameraNode->camera()->viewport(&viewport); // mgD3DCamera slot 10 (+0x28)
    m_reticleScreen.x = static_cast<float>(static_cast<X87>(viewport.width) * kHalf + viewport.x);
    m_reticleScreen.y = static_cast<float>(static_cast<X87>(viewport.height) * m_reticleScreenY + viewport.y);
    if (!m_cameraNode->screenToRay(m_reticleScreen.x, m_reticleScreen.y, &m_reticleRay)) // MA 0x00056770
        return false;
    const X87 a = static_cast<X87>(m_mechAimRay.origin.x) - m_reticleRay.origin.x;
    const X87 b = static_cast<X87>(m_mechAimRay.origin.y) - m_reticleRay.origin.y;
    const X87 c = static_cast<X87>(m_mechAimRay.origin.z) - m_reticleRay.origin.z;
    const auto squared = static_cast<float>((c * c + a * a) + b * b);
    const auto distance = static_cast<float>(math::sqrtClamped(squared)); // MA 0x001f5c80
    m_reticleRay.origin = m_reticleRay.pointAt(distance);
    return true;
}

// MA 0x001855f0 MAPlayerHUD::ClampNearTargets. The clamped point goes to the
// local copy of the record only.
void MAPlayerHUD::clampNearTargets(float minDistance, const Ray& ray) {
    const std::int32_t count = pending::TargetList_currentCount(m_targets);
    for (std::int32_t i = 0; i < count; ++i) {
        TargetRecord record;
        if (!pending::TargetList_getCurrent(m_targets, i, &record))
            continue;
        const auto dx = static_cast<float>(static_cast<X87>(record.point.x) - ray.origin.x);
        const auto dy = static_cast<float>(static_cast<X87>(record.point.y) - ray.origin.y);
        const auto dz = static_cast<float>(static_cast<X87>(record.point.z) - ray.origin.z);
        if (math::fastLength3(dx, dy, dz) < minDistance)
            record.point = ray.pointAt(minDistance);
    }
}

// MA 0x001856c0 MAPlayerHUD::GetCaratBob. The step is the double frame step
// times the float speed; each new value is stored as a float.
X87 MAPlayerHUD::caratBob() {
    if (!g_bobInitialised) {
        g_bobInitialised = true;
        g_bob = kBobMin;
    }
    const X87 step = engine::gameTimer().frameDt() * kBobSpeed; // 0x00364600
    if (g_bobRising) {
        g_bob = static_cast<float>(step + g_bob);
        if (!(g_bob >= kBobMax))
            return g_bob;
        g_bobRising = false;
        g_bob = kBobMax;
        return kBobMax;
    }
    g_bob = static_cast<float>(static_cast<X87>(g_bob) - step);
    if (!(g_bob <= kBobMin))
        return g_bob;
    g_bobRising = true;
    g_bob = kBobMin;
    return kBobMin;
}

void MAPlayerHUD::resetCaratBobForTests() {
    g_bob = 0.0f;
    g_bobInitialised = false;
    g_bobRising = true;
}

// MA 0x00185770 MAPlayerHUD::ComputeMechAimRay. Heading, pitch and roll are
// summed unrounded (the torso's heading and roll added when the vehicle has a
// torso), each times the float degree factor, then stored as SetEuler's
// arguments. OpenMA: no body, no ray (the original reads it unchecked).
bool MAPlayerHUD::computeMechAimRay(float range, const Vec3& origin, Vec3& outPoint, Ray& outRay) const {
    Transform rotation;
    rotation.setIdentityEuler(); // MA 0x001f56a0
    const engine::MoePhysicsBody* body = m_vehicle != nullptr ? m_vehicle->physicsBody() : nullptr;
    if (body == nullptr)
        return false;
    X87 heading = body->state().heading;   // body +0x74
    const X87 pitch = body->state().pitch; // +0x78
    X87 roll = body->state().roll;         // +0x7c
    if (m_torsoNode != nullptr && m_torsoBody != nullptr) {
        heading = heading + m_torsoBody->state().heading;
        roll = roll + m_torsoBody->state().roll;
    }
    const auto rollArg = static_cast<float>(roll * kDegToRad);
    const auto pitchArg = static_cast<float>((pitch + m_aimPitchOffset) * kDegToRad);
    const auto headingArg = static_cast<float>(heading * kDegToRad);
    rotation.setEuler(headingArg, pitchArg, rollArg); // MA 0x001f5580
    Vec3 forward;
    Vec3 up;
    rotation.getDirectionUp(&forward, &up); // MA 0x001f57d0
    outRay.set(origin, forward);            // MA 0x001f7d20
    outPoint = outRay.pointAt(range);       // MA 0x001f7d50
    return true;
}

// MA 0x00185880 MAPlayerHUD::UpdateMechAimRay. The body is asked for twice
// (the first answer unused).
bool MAPlayerHUD::updateMechAimRay() {
    const engine::MoePhysicsBody* body = m_vehicle != nullptr ? m_vehicle->physicsBody() : nullptr;
    if (body == nullptr)
        return false;                              // OpenMA: the original reads it unchecked
    const Vec3& position = body->state().position; // body +0x48
    const Vec3 origin{position.x, static_cast<float>(static_cast<X87>(position.y) + m_muzzleOffset.y),
                      position.z};
    return computeMechAimRay(m_range, origin, m_aimPoint, m_mechAimRay);
}

// MA 0x001858f0 MAPlayerHUD::InitNewTargetOffsets: a new target (one not in
// the previous list) gets its offset: its position raised by its model top,
// less its node's (local) position.
void MAPlayerHUD::initNewTargetOffsets() {
    const std::int32_t count = pending::TargetList_currentCount(m_targets);
    for (std::int32_t i = 0; i < count; ++i) {
        TargetRecord record;
        if (!pending::TargetList_getCurrent(m_targets, i, &record) ||
            pending::TargetList_copyOffsetFromPrevious(m_targets, i))
            continue;
        MoeEntity* entity = m_library != nullptr ? m_library->findInUidMap(record.uid) : nullptr;
        MACorporal* corporal = asCorporal(entity);
        if (corporal == nullptr || corporal->sceneNode() == nullptr)
            continue;
        Vec3 point = corporal->position(); // MA 0x000e7700
        point.y = static_cast<float>(static_cast<X87>(corporal->modelTop()) + point.y);
        const Vec3& nodePosition = corporal->sceneNode()->position(); // MA 0x0004c200
        const Vec3 offset{static_cast<float>(static_cast<X87>(point.x) - nodePosition.x),
                          static_cast<float>(static_cast<X87>(point.y) - nodePosition.y),
                          static_cast<float>(static_cast<X87>(point.z) - nodePosition.z)};
        pending::TargetList_setOffset(m_targets, i, offset);
    }
}

// MA 0x00185a50 (named maybe_MAPlayerHUD::GetViewportMetric)
std::int32_t MAPlayerHUD::viewportMetric(float degrees) const {
    if (m_cameraEntity == nullptr || m_cameraNode == nullptr)
        return 1;
    engine::ViewportRect viewport;
    m_cameraNode->camera()->viewport(&viewport);
    return ftol32(static_cast<X87>(viewport.width) * degrees /
                  pending::MACamera_fov(m_cameraEntity)); // +0xb4
}

// MA 0x00185aa0 MAPlayerHUD::IsHoverTargetValid: no target assigned, and the
// corporal under the reticle is an executing mover other than the vehicle,
// targetable (+0x9c bit 14), destructible, with hit points, and no projectile.
bool MAPlayerHUD::isHoverTargetValid() const {
    if (pending::TargetList_hasTargets(m_targets))
        return false;
    MoeEntity* entity = m_library != nullptr ? m_library->findInUidMap(m_hoverUid) : nullptr;
    if (entity == nullptr || !entity->hasFlag(engine::moe_flag::ExecuteEnabled))
        return false;
    MAMover* mover = asMover(entity);
    if (mover == nullptr || entity == m_vehicle)
        return false;
    if (!(mover->corporalFlags() & kTargetableFlag) || mover->indestructible() || mover->hitPoints() == 0)
        return false;
    return !entity->isKindOf(engine::classId("MAProjectile"));
}

// MA 0x00185b30 MAPlayerHUD::DrawTargetHealth: the bar above the model's top,
// the hit points over their maximum (a mech's, unless that is 0, its location
// 0's); never drawn in retail (Reticle::DrawHealthBar).
bool MAPlayerHUD::drawTargetHealth(MACorporal& entity) {
    if (entity.sceneNode() == nullptr)
        return true;
    Vec3 point = entity.position(); // MA 0x000e7700
    point.y = static_cast<float>(static_cast<X87>(entity.modelTop()) + point.y);
    Vec2 screen;
    if (!m_cameraNode->worldToScreen(point, &screen)) // MA 0x00056780
        return true;
    const X87 ratio = static_cast<X87>(entity.hitPoints()) / static_cast<X87>(entity.maxHitPoints());
    auto fraction = static_cast<float>(ratio);
    if (!(ratio == 0.0) && entity.isKindOf(class_ids::MAMech())) {
        if (const MechArmor* armor = pending::MAMech_armor(&entity)) {    // +0x1e4
            const auto current = static_cast<float>(armor->hitPoints(0)); // MA 0x00104eb0
            fraction =
                static_cast<float>(static_cast<X87>(current) / armor->maxHitPoints(0)); // MA 0x00104e70
        }
    }
    m_reticle.drawHealthBar(screen, fraction); // MA 0x00198700
    return true;
}

// MA 0x00185c20 MAPlayerHUD::DrawTargetName: the player's name above the
// model's top, friendly when the vehicle's nation is the player's.
bool MAPlayerHUD::drawTargetName(MoeEntity* player, MACorporal& entity) {
    if (m_cameraEntity == nullptr || m_cameraNode == nullptr || entity.sceneNode() == nullptr)
        return false;
    Vec3 point = entity.position(); // MA 0x000e7700
    point.y = static_cast<float>(static_cast<X87>(entity.modelTop()) + point.y);
    Vec2 screen;
    if (!m_cameraNode->worldToScreen(point, &screen)) // MA 0x00056780
        return false;
    const MAPlayer* owner = asMAPlayer(player);
    const bool friendly = owner != nullptr && m_vehicle != nullptr && m_vehicle->nation() == owner->nation();
    const std::u16string_view name =
        owner != nullptr ? std::u16string_view(owner->name()) : std::u16string_view();
    m_reticle.drawTargetName(screen, name, friendly); // MA 0x000d25d0 (the name), MA 0x001982d0
    return true;
}

// MA 0x00185d20 MAPlayerHUD::TargetsNeedReacquire: false only when every
// current target is still a corporal, neither jammed nor cloaked, inside the
// cylinder and the cone (the scales 1); true without targets.
bool MAPlayerHUD::targetsNeedReacquire() {
    bool reacquire = true;
    if (m_finder == nullptr)
        return reacquire;
    const std::int32_t count = pending::TargetList_currentCount(m_targets);
    for (std::int32_t i = 0; i < count; ++i) {
        TargetRecord record;
        pending::TargetList_getCurrent(m_targets, i, &record); // the answer not checked
        MoeEntity* entity = m_library != nullptr ? m_library->findInUidMap(record.uid) : nullptr;
        MACorporal* corporal = asCorporal(entity);
        if (corporal == nullptr || isHidden(entity, true)) {
            reacquire = true;
            break;
        }
        EngageCylinder cylinder;
        buildEngageCylinder(cylinder, kKeepLockCylinderScale);
        if (!TargetFinder::inCylinder(cylinder, *corporal)) {
            reacquire = true;
            break;
        }
        EngageCone cone;
        buildEngageCone(cone, kKeepLockConeScale);
        if (!TargetFinder::inCone(cone, *corporal, nullptr)) {
            reacquire = true;
            break;
        }
        reacquire = false;
    }
    return reacquire;
}

// MA 0x00185ef0 MAPlayerHUD::UpdateTargetAimPoints. Without targets the
// reticle's ray decides the aim point, recorded as a point target (UID 0), so
// that the weapons always have one; with targets each one's target point.
void MAPlayerHUD::updateTargetAimPoints() {
    const std::int32_t count = pending::TargetList_currentCount(m_targets);
    m_reticleHit = false;
    m_hoverUid = 0;
    if (m_targetingDisabled) {
        pending::TargetList_swapAndClear(m_targets);
        m_hasTargets = false;
        return;
    }
    if (m_caster == nullptr)
        return; // OpenMA: before Init
    if (count == 0) {
        Vec3 point;
        const bool hit = m_caster->getAimPoint(m_reticleRay, m_range, nullptr, &point, &m_hitDamageable,
                                               &m_hitFriendly, &m_hoverUid); // MA 0x00197cd0
        m_reticleHit = m_reticleHit || hit;
        pending::TargetList_add(m_targets, point, 0);
        return;
    }
    for (std::int32_t i = 0; i < count; ++i) {
        TargetRecord record;
        pending::TargetList_getCurrent(m_targets, i, &record); // the answer not checked
        MoeEntity* entity = m_library != nullptr ? m_library->findInUidMap(record.uid) : nullptr;
        Vec3 point;
        const bool hit = m_caster->getAimPoint(m_reticleRay, m_range, entity, &point, &m_hitDamageable,
                                               &m_hitFriendly, &m_hoverUid);
        m_reticleHit = m_reticleHit || hit;
        pending::TargetList_setAimPoint(m_targets, i, point);
    }
}

// MA 0x00186040 MAPlayerHUD::UpdateLockTimers. A target kept from the
// previous list gains the frame step (the double 0x00364600) up to the time
// to lock (the comparison with the unrounded sum); one that left is
// remembered; a new one starts from what is remembered of it, less the time
// since times the lose-lock rate (not below 0), and is forgotten.
void MAPlayerHUD::updateLockTimers() {
    const std::int32_t previous = pending::TargetList_previousCount(m_targets);
    for (std::int32_t i = 0; i < previous; ++i) {
        TargetRecord record;
        pending::TargetList_getPrevious(m_targets, i, &record); // the answer not checked
        if (!pending::TargetList_currentContains(m_targets, record.uid)) {
            pending::TargetList_rememberRecent(m_targets, record);
            continue;
        }
        const X87 sum = engine::gameTimer().frameDt() + record.lockTime;
        auto lock = static_cast<float>(sum);
        if (!(sum < m_timeToLock))
            lock = m_timeToLock;
        pending::TargetList_setLockState(m_targets, record.uid, lock, lock >= m_timeToLock);
    }
    const std::int32_t current = pending::TargetList_currentCount(m_targets);
    for (std::int32_t i = 0; i < current; ++i) {
        TargetRecord record;
        pending::TargetList_getCurrent(m_targets, i, &record); // the answer not checked
        if (pending::TargetList_previousContains(m_targets, record.uid))
            continue;
        float lock = 0.0f;
        RecentTarget recent;
        if (pending::TargetList_findRecent(m_targets, record.uid, &recent)) {
            const X87 value = recent.lockTime -
                              (engine::gameTimer().gameTime() - recent.time) * m_loseLockRate; // 0x00364610
            lock = static_cast<float>(value);
            if (!(value > 0.0))
                lock = 0.0f;
        }
        pending::TargetList_setLockState(m_targets, record.uid, lock, lock >= m_timeToLock);
        pending::TargetList_forgetRecent(m_targets, record.uid);
    }
}

// MA 0x001861e0 MAPlayerHUD::AcquireTargets. The Energy group (0) locks one
// target; the others one per active barrel.
void MAPlayerHUD::acquireTargets() {
    EngageCone cone;
    buildEngageCone(cone, kAcquireScale);
    EngageCylinder cylinder;
    buildEngageCylinder(cylinder, kAcquireScale);
    pending::TargetList_swapAndClear(m_targets);
    const std::int32_t maxTargets = m_selectedGroup == 0 ? 1 : m_activeBarrels;
    if (m_finder != nullptr) // OpenMA: before Init
        m_finder->findTargets(cone, cylinder, m_reticleRay, m_range, m_mechAimRay, maxTargets, m_targets,
                              &m_inputScale); // MA 0x0019aa90
    initNewTargetOffsets();
    m_hasTargets = pending::TargetList_hasTargets(m_targets);
}

// MA 0x001862c0 MAPlayerHUD::ClampTargetPitch: for each target within 15 of
// the mech's aim origin horizontally, the pitch of the direction to it
// (through a direction/up transform with the static up 0x0038941c) outside
// the aim pitch limits widened by the engage arc gives a clamped point that
// is stored only in the local copy of the record.
void MAPlayerHUD::clampTargetPitch() {
    static const Vec3 kUp{0.0f, 1.0f, 0.0f}; // 0x0038941c, set on first use
    const std::int32_t count = pending::TargetList_currentCount(m_targets);
    if (count < 1)
        return;
    Transform rotation;
    rotation.setIdentityEuler(); // MA 0x001f56a0
    for (std::int32_t i = 0; i < count; ++i) {
        TargetRecord record;
        if (!pending::TargetList_getCurrent(m_targets, i, &record))
            continue;
        const Vec3 d{static_cast<float>(static_cast<X87>(record.point.x) - m_mechAimRay.origin.x),
                     static_cast<float>(static_cast<X87>(record.point.y) - m_mechAimRay.origin.y),
                     static_cast<float>(static_cast<X87>(record.point.z) - m_mechAimRay.origin.z)};
        if (!(static_cast<X87>(d.z) * d.z + static_cast<X87>(d.x) * d.x < kPitchClampRadiusSq))
            continue;
        rotation.setDirectionUp(d, kUp); // MA 0x001f55a0
        float yaw = 0.0f;
        float pitch = 0.0f;
        float roll = 0.0f;
        rotation.getEuler(&yaw, &pitch, &roll); // MA 0x001f5750
        pitch = static_cast<float>(static_cast<X87>(pitch) * kRadToDeg);
        const bool belowMin = static_cast<X87>(m_minAimPitch) - m_engageArc >= pitch;
        const bool aboveMax = static_cast<X87>(m_maxAimPitch) + m_engageArc <= pitch;
        if (belowMin || aboveMax)
            record.point = m_mechAimRay.pointAt(m_range);
    }
}

// MA 0x00186470 MAPlayerHUD::PlaceObjectiveCarats. Up to 10 carats; when all
// are placed a nearer corporal replaces the farthest carat. The "farthest"
// the loop keeps is the largest distance while carats are added, and the
// replacing corporal's distance after.
std::uint32_t MAPlayerHUD::placeObjectiveCarats(const Transform& rotation) {
    std::uint32_t count = 0;
    std::uint32_t index = 0;
    float farthest = 0.0f;
    const auto bob = static_cast<float>(caratBob());
    const MissionState& mission = MissionState::get();
    const std::int32_t objective = mission.currentObjective(); // 0x00387ec8
    if (objective < 0 || objective >= MissionState::kObjectiveCount)
        return count; // OpenMA: the original reads past the ten records
    for (const std::uint32_t uid : mission.objective(objective).objects) { // +0x5c
        MoeEntity* entity = m_library != nullptr ? m_library->findInUidMap(uid) : nullptr;
        if (entity == nullptr || m_cameraNode == nullptr || m_cameraEntity == nullptr)
            continue;
        MACorporal* corporal = asCorporal(entity);
        if (corporal == nullptr || corporal->sceneNode() == nullptr)
            continue;
        Vec3 point = corporal->position(); // MA 0x000e7700
        point.y = static_cast<float>((static_cast<X87>(corporal->modelTop()) + point.y) + bob);
        const Vec3 camera = m_cameraNode->worldPosition(); // MA 0x0004c900
        const X87 a = static_cast<X87>(camera.x) - point.x;
        const X87 b = static_cast<X87>(camera.y) - point.y;
        const X87 c = static_cast<X87>(camera.z) - point.z;
        const X87 farPlane = pending::MACamera_farPlane(m_cameraEntity); // +0xb0
        if (farPlane * farPlane < (c * c + b * b) + a * a)
            continue;
        engine::Sphere bounds;
        if (!corporal->modelBounds(bounds))                // MA 0x000e9290
            bounds = corporal->sceneNode()->worldSphere(); // node +0xd8
        if (engine::classifySphere(bounds, *m_cameraNode->camera()->frustum()) ==
            engine::Containment::Outside)
            continue; // MA 0x001f9490 with mgD3DCamera slot 11 (+0x2c)
        const auto distance = static_cast<float>(
            math::fastLength3(static_cast<float>(a), static_cast<float>(b), static_cast<float>(c)));
        if (count < kMaxCarats) {
            if (distance > farthest)
                farthest = distance;
            index = count;
            ++count;
        } else {
            if (distance > farthest)
                continue;
            farthest = distance;
            index = static_cast<std::uint32_t>(m_reticle.findFarthestCarat()); // MA 0x00197e40
        }
        m_reticle.placeMarker(index, point, rotation, distance); // MA 0x00197f40
    }
    return count;
}

// MA 0x001866f0 MAPlayerHUD::UpdateLockMarkers. The markers turn about the
// view axis (the camera node's angles with the roll the spin, which loses 90
// degrees a second). They show the locked targets of a seeker group firing
// missiles or a PPC while targets are assigned; each sits on its target
// (a missile group's mech target on the entity its +0x9a8 names), pulled in
// to 100 from the camera.
void MAPlayerHUD::updateLockMarkers() {
    if (m_cameraNode == nullptr)
        return;
    Transform rotation = m_cameraNode->rotation(); // MA 0x0004c210, copied
    float yaw = 0.0f;
    float pitch = 0.0f;
    float roll = 0.0f;
    rotation.getEuler(&yaw, &pitch, &roll); // MA 0x001f5750
    m_markerSpin = static_cast<float>(static_cast<X87>(m_markerSpin) -
                                      engine::gameTimer().frameDt() * kMarkerSpinRate); // 0x00364600
    rotation.setEuler(yaw, pitch, m_markerSpin);                                        // MA 0x001f5580
    const std::int32_t locked = pending::TargetList_countLocked(m_targets);             // MA 0x00116040
    MoeEntity* loadout = m_vehicle != nullptr ? m_vehicle->weaponLoadout() : nullptr;
    auto missileGroup = [&] {
        return loadout != nullptr &&
               pending::MAWeaponLoadout_isGroupMissileClass(loadout, m_vehicle->selectedWeaponGroup());
    };
    const bool shown = m_seekerGroup &&
                       (missileGroup() ||
                        (loadout != nullptr &&
                         pending::MAWeaponLoadout_isGroupPpc(loadout, m_vehicle->selectedWeaponGroup()))) &&
                       m_hasTargets;
    m_reticle.setLockMarkerCount(shown ? static_cast<std::uint32_t>(locked) : 0u); // +0x20c
    for (std::int32_t i = 0; i < locked; ++i) {
        TargetRecord record;
        if (!pending::TargetList_getLocked(m_targets, i, &record))
            continue;
        Vec3 point = record.point;
        MoeEntity* entity = m_library != nullptr ? m_library->findByUid(record.uid, true) : nullptr;
        if (entity != nullptr && entity->isKindOf(class_ids::MAMech()) && missileGroup()) {
            const std::uint32_t pointUid = pending::MAMech_lockPointUid(entity); // +0x9a8
            MoeEntity* other = pointUid != 0 ? m_library->findByUid(pointUid, true) : nullptr;
            if (const MACorporal* corporal = asCorporal(other))
                point = corporal->position(); // MA 0x000e7700
        }
        const Vec3 camera = m_cameraNode->worldPosition(); // MA 0x0004c900
        const X87 dz = static_cast<X87>(point.z) - camera.z;
        const X87 dy = static_cast<X87>(point.y) - camera.y;
        const Vec3 offset{static_cast<float>(static_cast<X87>(point.x) - camera.x), static_cast<float>(dy),
                          static_cast<float>(dz)};
        const X87 distanceSquared = (static_cast<X87>(offset.x) * offset.x + dy * dy) + dz * dz;
        if (static_cast<X87>(kMarkerMaxDistance) * kMarkerMaxDistance < distanceSquared) {
            Ray toTarget;
            toTarget.set(m_cameraNode->worldPosition(), offset); // MA 0x001f7d20
            point = toTarget.pointAt(kMarkerMaxDistance);        // MA 0x001f7d50
        }
        m_reticle.placeMarker(static_cast<std::uint32_t>(i), point, rotation, kLockMarkerDistance);
    }
}

// MA 0x001869c0 MAPlayerHUD::DrawTargetInfo: for a corporal other than the
// vehicle and not cloaked, its health bar and, when a player owns it, the
// player's name.
bool MAPlayerHUD::drawTargetInfo(std::uint32_t uid) {
    MoeEntity* entity = m_library != nullptr ? m_library->findInUidMap(uid) : nullptr;
    bool drawn = true;
    MACorporal* corporal = asCorporal(entity);
    if (corporal == nullptr || entity == m_vehicle)
        return drawn;
    if (isHidden(entity, false))
        return true;
    drawn = drawTargetHealth(*corporal);
    MoeEntity* parent = entity->parent(); // +0x08
    if (parent != nullptr && parent->isKindOf(class_ids::MAPlayer()))
        drawn = drawTargetName(parent, *corporal) && drawn;
    return drawn;
}

// MA 0x00186a70 MAPlayerHUD::UpdateObjectiveCarats: with the current
// objective enabled and not complete, the carats face the camera (its heading
// and pitch, no roll). OpenMA: an objective index past the ten records (all
// complete) counts as none.
void MAPlayerHUD::updateObjectiveCarats() {
    const MissionState& mission = MissionState::get();
    const std::int32_t index = mission.currentObjective(); // 0x00387ec8
    const bool valid = index >= 0 && index < MissionState::kObjectiveCount;
    if (m_cameraNode == nullptr || !valid || !mission.objective(index).enabled ||
        mission.objective(index).complete) {
        m_reticle.setCaratCount(0); // +0x210
        return;
    }
    Transform rotation = m_cameraNode->rotation(); // MA 0x0004c210, MA 0x0011d5f0 (the copy)
    float yaw = 0.0f;
    float pitch = 0.0f;
    float roll = 0.0f;
    rotation.getEuler(&yaw, &pitch, &roll); // MA 0x001f5750
    rotation.setEuler(yaw, pitch, 0.0f);    // MA 0x001f5580
    m_reticle.setCaratCount(placeObjectiveCarats(rotation));
}

// MA 0x00186b10 MAPlayerHUD::DrawAllTargetInfo: the corporal under the
// reticle when it is a valid hover target, else every current target.
bool MAPlayerHUD::drawAllTargetInfo() {
    const std::int32_t count = pending::TargetList_currentCount(m_targets);
    bool drawn = true;
    if (isHoverTargetValid())
        return drawTargetInfo(m_hoverUid);
    for (std::int32_t i = 0; i < count; ++i) {
        TargetRecord record;
        if (pending::TargetList_getCurrent(m_targets, i, &record))
            drawn = drawTargetInfo(record.uid) && drawn;
    }
    return drawn;
}

} // namespace ma::game
