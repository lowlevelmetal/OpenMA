#pragma once

// The player's target acquisition (unit G14, local/re/maps/camera.md 10.3):
// the movers near the line from the camera to the aim point, kept when they
// are valid targets inside the engage cone and cylinder, scored by their
// squared distance to the line (a former target scored a little better), plus
// the mover directly under the reticle (score 0), sorted, then assigned to the
// target list while the weapons have a line of fire, up to the number of
// targets the weapon group locks. The HUD owns one (0x28 bytes, MA
// 0x0019a5d0), made in its Init.

#include "core/Math.h"

#include <cstdint>
#include <vector>

namespace ma::engine {
class MoeEntity;
} // namespace ma::engine

namespace ma::game {

class MACorporal;
class MAMover;
class TargetList;
struct EngageCone;
struct EngageCylinder;

// One candidate (0x1c bytes).
struct TargetCandidate {
    std::uint32_t uid = 0;     // +0x00
    MAMover* entity = nullptr; // +0x04
    float score = 0.0f;        // +0x08 (not set by the cone filter; the cylinder filter sets it)
    Vec3 aimPoint;             // +0x0c the target point (MACorporal slot 36), else the body's position
    float radius = 0.0f;       // +0x18 MACorporal +0xe4 (not read)
};

class TargetFinder {
public:
    // MA 0x0019a5d0 TargetFinder::TargetFinder: the vehicle, three empty vectors.
    explicit TargetFinder(engine::MoeEntity* vehicle) : m_vehicle(vehicle) {}

    // MA 0x0019aa90 TargetFinder::FindTargets: both candidate lists cleared,
    // gather (cone, cylinder, reticle hit, sort), the input scale set to 1,
    // then the targets assigned.
    void findTargets(const EngageCone& cone, const EngageCylinder& cylinder, const Ray& reticleRay,
                     float range, const Ray& mechRay, std::int32_t maxTargets, TargetList* targets,
                     float* inputScale);

    // MA 0x0019a9c0 TargetFinder::Gather: the candidates (nodes near the cone)
    // through the cone filter into +0x10, the cylinder filter into `out`, the
    // reticle hit appended, `out` sorted by score. Answers the cylinder's
    // count, plus one for a reticle hit.
    std::int32_t gather(const EngageCone& cone, const EngageCylinder& cylinder, const Ray& reticleRay,
                        float range, std::vector<TargetCandidate>& out, TargetList* targets);
    // MA 0x00199910 TargetFinder::QueryCandidates: the spatial database's
    // sphere query (slot 5) about apex + axis * (length * 0.5) with radius
    // length * 0.6.
    void queryCandidates(const EngageCone& cone, std::vector<void*>& nodes) const;
    // MA 0x0019a790 TargetFinder::FilterByCone: each node's owner that is a
    // valid target with its target point in the cone becomes a candidate (no
    // score). Answers how many.
    std::int32_t filterByCone(const EngageCone& cone, float range, const std::vector<void*>& nodes,
                              std::vector<TargetCandidate>& out) const;
    // MA 0x0019a6a0 TargetFinder::FilterByCylinder: each candidate whose aim
    // point is in the cylinder goes to `out` with its squared distance to the
    // axis as its score, times 0.9995 for a UID in the previous target list.
    // The original takes the cylinder by value. Answers how many.
    std::int32_t filterByCylinder(EngageCylinder cylinder, std::vector<TargetCandidate>& candidates,
                                  std::vector<TargetCandidate>& out, TargetList* targets) const;
    // MA 0x0019a8b0 TargetFinder::AddReticleHit: the reticle ray cast to
    // range * 1.2 through the targeting filter; an MAEntity hit that is not
    // listed yet and is a valid target is appended with score 0. The cone's
    // apex is passed (by value) and not used.
    bool addReticleHit(const Ray& ray, float range, Vec3 apex, std::vector<TargetCandidate>& out) const;
    // MA 0x00199e10 TargetFinder::AssignTargets: in score order, each
    // candidate the weapons have a line of fire to (MAWpnGrp::HasLineOfFire,
    // mode 3) goes to the target list, until `maxTargets` are assigned (one
    // at least); with any assigned the input scale becomes 0.3. Answers how
    // many.
    std::int32_t assignTargets(const Ray& mechRay, const std::vector<TargetCandidate>& candidates,
                               std::int32_t maxTargets, TargetList* targets, float* inputScale) const;

    // MA 0x00199cd0 TargetFinder::IsValidTarget: executing, a mover other than
    // the vehicle, flag 0x4000 (+0x9c), hit points left, destructible, not
    // jammed nor cloaked to 0.25 or less, no projectile, an enemy, not a mech
    // of type 0x16, within `range` of the vehicle and in front of it.
    bool isValidTarget(engine::MoeEntity* entity, float range) const;
    // MA 0x001997e0 TargetFinder::IsEnemy: a nation other than 0 and 6 that is
    // not the vehicle's (none without a vehicle).
    bool isEnemy(const MAMover& entity) const;
    // MA 0x00199990 TargetFinder::IsInFront: the entity's target point is not
    // behind the vehicle's torso node (or its node): the dot product of the
    // offset with the node's forward is not negative. False without a node.
    bool isInFront(MAMover& entity) const;
    // MA 0x00199a50 TargetFinder::MakeCandidate: UID, entity, radius and the
    // aim point (the target point, else the body's position).
    static void makeCandidate(MAMover& entity, TargetCandidate& out);
    // MA 0x00199aa0 TargetFinder::InCone and MA 0x00199b10 InCylinder: the
    // entity's target point (else its body's position; false without a body)
    // in the volume. Static in the original (the first argument is the
    // volume).
    static bool inCone(const EngageCone& cone, MACorporal& entity, float* outCos);
    static bool inCylinder(const EngageCylinder& cylinder, MACorporal& entity);
    // MA 0x00199b80 TargetFinder::ContainsUID
    static bool containsUid(const std::vector<TargetCandidate>& candidates, std::uint32_t uid);
    // MA 0x0019a640 TargetFinder::SortCandidates: STLport's sort by score.
    static void sortCandidates(std::vector<TargetCandidate>& candidates);

    engine::MoeEntity* vehicle() const { return m_vehicle; }
    const std::vector<TargetCandidate>& candidates() const { return m_candidates; }
    const std::vector<TargetCandidate>& coneCandidates() const { return m_coneCandidates; }

private:
    // The candidate vectors are STLport's vector of the 0x1c-byte records in
    // the original: MA 0x00199810 (the copy that clears them, named
    // CandidateVector::Erase), 0x0019a600 (push_back), 0x0019a2e0 (the
    // insert that grows them, its unwind funclet 0x0019a478), 0x00199fe0
    // (uninitialized_copy), 0x0019a010 (uninitialized_fill_n), 0x00186d80
    // (the deallocation); std::vector here (its growth is not observable).
    engine::MoeEntity* m_vehicle = nullptr;        // +0x00
    std::vector<TargetCandidate> m_candidates;     // +0x04 the sorted output
    std::vector<TargetCandidate> m_coneCandidates; // +0x10 the cone filter's
    std::vector<void*> m_nodes;                    // +0x1c the spatial query's scene nodes
};

} // namespace ma::game
