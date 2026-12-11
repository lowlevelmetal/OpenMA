#include "game/hud/TargetFinder.h"

#include "engine/core/StlSort.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "engine/spatial/SDS.h"
#include "game/hud/EngageVolumes.h"
#include "game/hud/G14Pending.h"
#include "game/hud/ReticleCaster.h"
#include "game/mech/MAMech.h"
#include "game/mech/MAMover.h"
#include "game/structures/DecalNode.h"
#include "game/weapons/MAWpnGrp.h"
#include "game/weapons/TargetList.h"
#include "game/world/GameClassIds.h"
#include "game/world/World.h"

namespace ma::game {

namespace pending = g14_pending;
using engine::MoeEntity;
using engine::SceneNode;

namespace {

constexpr float kQueryCentreFraction = 0.5f;     // MA 0x002e9e64
constexpr float kQueryRadiusFactor = 0.6f;       // MA 0x00302a58
constexpr float kReticleRangeFactor = 1.2f;      // MA 0x002ecff0
constexpr float kPreviousTargetFactor = 0.9995f; // MA 0x0034e188 (0x3f7fdf3b)
constexpr float kInputScaleWithTargets = 0.3f;   // MA 0x0034e17c
constexpr float kCloakVisibleAbove = 0.25f;      // MA 0x0034c550
constexpr std::int32_t kNeutralNation = 6;
constexpr std::int32_t kPersonMechType = 0x16;
// MAWpnGrp::HasLineOfFire's query mode for the targeting (MA 0x00199e10).
constexpr std::int32_t kLineOfFireMode = 3;

// The entity's target point (MACorporal slot 36), else its body's position.
// `bodyRequired`: InCone and InCylinder fail without a body; the candidate
// makers read the body unchecked (OpenMA: zero without one).
bool targetPointOrBody(MACorporal& entity, Vec3& out, bool bodyRequired) {
    if (entity.getTargetPoint(out)) // slot 36 (+0x90)
        return true;
    const engine::MoePhysicsBody* body = entity.physicsBody(); // MA 0x000e5e30
    if (body == nullptr) {
        if (!bodyRequired)
            out = Vec3{};
        return !bodyRequired;
    }
    out = body->state().position; // body +0x48
    return true;
}

} // namespace

// MA 0x0019aa90 TargetFinder::FindTargets. Both lists are cleared by a copy
// of their (empty) tails over their heads (MA 0x00199810), the cone list
// first.
void TargetFinder::findTargets(const EngageCone& cone, const EngageCylinder& cylinder, const Ray& reticleRay,
                               float range, const Ray& mechRay, std::int32_t maxTargets, TargetList* targets,
                               float* inputScale) {
    m_coneCandidates.clear();
    m_candidates.clear();
    gather(cone, cylinder, reticleRay, range, m_candidates, targets);
    *inputScale = 1.0f;
    assignTargets(mechRay, m_candidates, maxTargets, targets, inputScale);
}

// MA 0x0019a9c0 TargetFinder::Gather
std::int32_t TargetFinder::gather(const EngageCone& cone, const EngageCylinder& cylinder,
                                  const Ray& reticleRay, float range, std::vector<TargetCandidate>& out,
                                  TargetList* targets) {
    m_nodes.clear();
    queryCandidates(cone, m_nodes);
    filterByCone(cone, range, m_nodes, m_coneCandidates);
    std::int32_t count = filterByCylinder(cylinder, m_coneCandidates, out, targets);
    if (addReticleHit(reticleRay, range, cone.apex, out))
        ++count;
    sortCandidates(out);
    return count;
}

// MA 0x00199910 TargetFinder::QueryCandidates. The centre's x product is added
// unrounded, its y and z products are spilled as floats. OpenMA: no spatial
// database (no level scene), no candidates.
void TargetFinder::queryCandidates(const EngageCone& cone, std::vector<void*>& nodes) const {
    engine::SDS* sds = World::get().sds(); // MA 0x00070b30 (World +0x18)
    const X87 half = static_cast<X87>(cone.length) * kQueryCentreFraction;
    const auto hy = static_cast<float>(half * cone.axis.y);
    const auto hz = static_cast<float>(half * cone.axis.z);
    const Vec3 centre{static_cast<float>(half * cone.axis.x + cone.apex.x),
                      static_cast<float>(static_cast<X87>(hy) + cone.apex.y),
                      static_cast<float>(static_cast<X87>(hz) + cone.apex.z)};
    const auto radius = static_cast<float>(static_cast<X87>(cone.length) * kQueryRadiusFactor);
    if (sds != nullptr)
        sds->querySphere(centre, radius, nodes); // slot 5 (+0x14)
}

// MA 0x0019a790 TargetFinder::FilterByCone. The original passes the address of
// its own argument slot as InCone's cosine output and never reads it.
std::int32_t TargetFinder::filterByCone(const EngageCone& cone, float range, const std::vector<void*>& nodes,
                                        std::vector<TargetCandidate>& out) const {
    std::int32_t count = 0;
    for (void* object : nodes) {
        auto* owner = static_cast<MoeEntity*>(static_cast<SceneNode*>(object)->owner()); // node +0x150
        if (owner == nullptr || !isValidTarget(owner, range))
            continue;
        MAMover* mover = asMover(owner); // a mover: isValidTarget checked it
        float unusedCos = 0.0f;
        if (!inCone(cone, *mover, &unusedCos))
            continue;
        // The score is left as it was on the stack; the cylinder filter sets it.
        TargetCandidate candidate;
        candidate.uid = mover->uid();
        candidate.entity = mover;
        candidate.radius = mover->modelRadius();
        targetPointOrBody(*mover, candidate.aimPoint, false);
        out.push_back(candidate); // MA 0x0019a2e0 when full
        ++count;
    }
    return count;
}

// MA 0x0019a6a0 TargetFinder::FilterByCylinder. The score is written into the
// cone list's record, which is then appended to `out`.
std::int32_t TargetFinder::filterByCylinder(EngageCylinder cylinder, std::vector<TargetCandidate>& candidates,
                                            std::vector<TargetCandidate>& out, TargetList* targets) const {
    std::int32_t count = 0;
    float distanceSquared = 0.0f;
    for (TargetCandidate& candidate : candidates) {
        if (!cylinder.contains(candidate.aimPoint, &distanceSquared))
            continue;
        if (!targets->previousContains(candidate.uid))
            candidate.score = distanceSquared;
        else
            candidate.score = static_cast<float>(static_cast<X87>(kPreviousTargetFactor) * distanceSquared);
        out.push_back(candidate);
        ++count;
    }
    return count;
}

// MA 0x0019a8b0 TargetFinder::AddReticleHit. The record reuses the stack of
// the ray filter; only its score (0) is set before MakeCandidate. OpenMA: no
// scene, no hit.
bool TargetFinder::addReticleHit(const Ray& ray, float range, Vec3 /*apex*/,
                                 std::vector<TargetCandidate>& out) const {
    engine::SceneMgr* scene = World::get().sceneMgr(); // MA 0x0002fba0 (World +0x14)
    TargetRayFilter filter(m_vehicle);
    engine::SceneQuery query;
    query.initRayFiltered(ray, static_cast<float>(static_cast<X87>(range) * kReticleRangeFactor), &filter);
    query.type = static_cast<std::int32_t>(engine::SceneQueryType::Type3);
    engine::SceneQueryResult result;
    if (scene == nullptr || !scene->rayQuery(query, result) || result.node == nullptr)
        return false;
    auto* owner = static_cast<MoeEntity*>(result.node->owner()); // node +0x150
    if (owner == nullptr || !owner->isKindOf(class_ids::MAEntity()))
        return false;
    if (containsUid(out, owner->uid()) || !isValidTarget(owner, range))
        return false;
    TargetCandidate candidate;
    candidate.score = 0.0f;
    makeCandidate(*asMover(owner), candidate);
    out.push_back(candidate); // MA 0x0019a600 CandidateVector::PushBack
    return true;
}

// MA 0x00199e10 TargetFinder::AssignTargets. The count is tested after each
// assignment, so a maximum below one still assigns the first.
std::int32_t TargetFinder::assignTargets(const Ray& mechRay, const std::vector<TargetCandidate>& candidates,
                                         std::int32_t maxTargets, TargetList* targets,
                                         float* inputScale) const {
    std::int32_t count = 0;
    for (const TargetCandidate& candidate : candidates) {
        if (!MAWpnGrp::hasLineOfFire(mechRay.origin, candidate.aimPoint, asCorporal(m_vehicle),
                                     candidate.entity, kLineOfFireMode))
            continue;
        ++count;
        targets->add(TargetRec{candidate.aimPoint, candidate.uid});
        if (count >= maxTargets)
            break;
    }
    if (count != 0)
        *inputScale = kInputScaleWithTargets;
    return count;
}

// MA 0x00199cd0 TargetFinder::IsValidTarget. The cloak test passes a NaN
// level (the original's flags test).
bool TargetFinder::isValidTarget(MoeEntity* entity, float range) const {
    if (!entity->hasFlag(engine::moe_flag::ExecuteEnabled))
        return false;
    MAMover* mover = asMover(entity); // IsKindOf(MAMover)
    if (mover == nullptr || m_vehicle == entity)
        return false;
    if (!(mover->corporalFlags() & 0x4000u) || mover->hitPoints() == 0 || mover->indestructible())
        return false;
    if (mover->moverFlags() & mover_flag::DefenseOn) {
        if (mover->defenseType() == defense_type::TargetJammer)
            return false;
        if (mover->defenseType() == defense_type::NullSignature && mover->cloakAlpha() <= kCloakVisibleAbove)
            return false;
    }
    if (entity->isKindOf(engine::classId("MAProjectile")) || !isEnemy(*mover))
        return false;
    if (entity->isExactly(class_ids::MAMech()) && asMech(entity)->mechType() == kPersonMechType)
        return false;
    // OpenMA: the vehicle is the HUD's corporal; the original reads it
    // unchecked.
    const MACorporal* vehicle = asCorporal(m_vehicle);
    if (vehicle == nullptr)
        return false;
    const Vec3 own = vehicle->position();                                  // MA 0x000e7700
    const X87 distanceSquared = (mover->position() - own).lengthSquared(); // MA 0x000300e0, 0x00053e50
    if (static_cast<X87>(range) * range < distanceSquared)
        return false;
    return isInFront(*mover);
}

// MA 0x001997e0 TargetFinder::IsEnemy
bool TargetFinder::isEnemy(const MAMover& entity) const {
    const std::int32_t nation = entity.nation();
    if (nation == kNeutralNation || nation == 0 || m_vehicle == nullptr)
        return false;
    // OpenMA: the vehicle is an MAEntity (a corporal); the original reads
    // its +0x90 unchecked.
    const MAEntity* vehicle = asMAEntity(m_vehicle);
    return vehicle == nullptr || nation != vehicle->nation();
}

// MA 0x00199990 TargetFinder::IsInFront. The target point's answer is not
// checked (OpenMA: the point starts at zero, the original's is the stack).
bool TargetFinder::isInFront(MAMover& entity) const {
    const MACorporal* vehicle = asCorporal(m_vehicle);
    if (vehicle == nullptr)
        return false;
    SceneNode* node = nullptr;
    if (m_vehicle->isKindOf(class_ids::MAMech()))
        node = asMech(m_vehicle)->torsoNode(); // +0x4b0
    if (node == nullptr)
        node = vehicle->sceneNode(); // +0xa8
    if (node == nullptr)
        return false;
    Transform world = node->worldTransform(); // MA 0x0004c220
    Vec3 forward;
    Vec3 up;
    world.getDirectionUp(&forward, &up); // MA 0x001f57d0
    Vec3 aim;
    (void)entity.getTargetPoint(aim);            // slot 36 (+0x90)
    const Vec3 position = node->worldPosition(); // MA 0x0004c900
    const X87 a = static_cast<X87>(aim.x) - position.x;
    const X87 b = static_cast<X87>(aim.y) - position.y;
    const X87 c = static_cast<X87>(aim.z) - position.z;
    const X87 dot = (static_cast<X87>(forward.z) * c + static_cast<X87>(forward.y) * b) + a * forward.x;
    return !(dot < 0.0);
}

// MA 0x00199a50 TargetFinder::MakeCandidate. OpenMA: a body is read
// unchecked in the original; without one the point is zero.
void TargetFinder::makeCandidate(MAMover& entity, TargetCandidate& out) {
    out.uid = entity.uid();
    out.entity = &entity;
    out.radius = entity.modelRadius();
    targetPointOrBody(entity, out.aimPoint, false);
}

// MA 0x00199aa0 TargetFinder::InCone
bool TargetFinder::inCone(const EngageCone& cone, MACorporal& entity, float* outCos) {
    Vec3 point;
    if (!targetPointOrBody(entity, point, true))
        return false;
    return cone.contains(point, outCos);
}

// MA 0x00199b10 TargetFinder::InCylinder
bool TargetFinder::inCylinder(const EngageCylinder& cylinder, MACorporal& entity) {
    Vec3 point;
    if (!targetPointOrBody(entity, point, true))
        return false;
    return cylinder.contains(point, nullptr);
}

// MA 0x00199b80 TargetFinder::ContainsUID
bool TargetFinder::containsUid(const std::vector<TargetCandidate>& candidates, std::uint32_t uid) {
    for (const TargetCandidate& candidate : candidates)
        if (candidate.uid == uid)
            return true;
    return false;
}

// MA 0x0019a640 TargetFinder::SortCandidates: STLport's introsort with the
// score comparison inlined (MA 0x0019a4a0 __introsort_loop, 0x0019a1c0
// __final_insertion_sort, 0x0019a040 __insertion_sort, 0x00199bb0
// __unguarded_insertion_sort, 0x00199860 __unguarded_linear_insert,
// 0x00199ec0 __unguarded_partition, 0x0019a220 partial_sort, 0x0019a110
// sort_heap, 0x00199f30 make_heap, 0x00199c20 __adjust_heap, 0x001998a0
// __push_heap): equal scores keep the order STLport leaves them in.
void TargetFinder::sortCandidates(std::vector<TargetCandidate>& candidates) {
    engine::stlport::sort(
        candidates.begin(), candidates.end(),
        [](const TargetCandidate& a, const TargetCandidate& b) { return a.score < b.score; });
}

} // namespace ma::game
