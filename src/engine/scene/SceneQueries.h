#pragma once

// The scene manager's two query objects (local/re/maps/scene.md 9), each
// 0x14 bytes: the spatial database, the scene's root and a candidate vector
// (256 reserved):
//
//   SceneCollisionQuery (SceneMgr +0x18, constructor MA 0x000516a0): a node
//     tree against other trees, by bounding spheres or down to the volumes
//     (MACorporal::ProcessCollisions and the physics bodies).
//   SceneRayQuery (SceneMgr +0x1c, constructor MA 0x00051e00): a ray
//     against the nodes the database puts near it, the nearest hit or every
//     hit sorted by distance (MAPhysicsBody::GetGroundHeight, the cameras,
//     picking).
//
// The analysis's names had the two constructors crossed (0x516a0 was
// "SceneRayQuery", 0x51e00 "SceneSphereQuery"); what they run decides here.
// Queries are gameplay: the order the database returns the candidates in and
// the order of the trees' children decide which hit is found first.

#include "engine/scene/SceneQuery.h"

#include <cstdint>
#include <list>
#include <vector>

namespace ma::engine {

class SDS;
class SceneNode;

class SceneCollisionQuery {
public:
    // MA 0x000516a0 (named SceneRayQuery::SceneRayQuery)
    SceneCollisionQuery(SDS* sds, SceneNode* root);
    // MA 0x0004bb10 (the candidate vector's destructor; operator delete in
    // SceneMgr::Shutdown)
    ~SceneCollisionQuery() = default;
    SceneCollisionQuery(const SceneCollisionQuery&) = delete;
    SceneCollisionQuery& operator=(const SceneCollisionQuery&) = delete;

    // MA 0x00051c00 (unnamed; SceneMgr::QueryA): request.nodeA (collidable
    // with bounds) against every node the database files near it (its
    // QueryHandle), each as request.nodeB. Returns the number of hits;
    // `hits` gets the recorded ones.
    std::int32_t queryNearby(const SceneCollisionRequest& request, std::vector<SceneCollisionHit>& hits);
    // MA 0x00051bb0 (unnamed; SceneMgr::QueryB): request.nodeA against
    // request.nodeB.
    std::int32_t queryPair(const SceneCollisionRequest& request, std::vector<SceneCollisionHit>& hits);
    // MA 0x000519e0 (unnamed): two trees, their spheres first; a tree whose
    // node has children (and whose volume does not cover them) is descended
    // into, its own volume first; two leaves test their volumes. `leaves`
    // bit 0 (A) and bit 1 (B) treat a node as a leaf. Without
    // request.findAll the first hit ends the walk.
    std::int32_t testTrees(const SceneCollisionRequest& request, SceneNode* a, SceneNode* b,
                           std::vector<SceneCollisionHit>& hits, std::uint32_t leaves);
    // MA 0x00051740 (unnamed): the two nodes' bounding spheres (both need the
    // collidable-children and bounds bits); with `record` and a hit, one hit
    // recorded (its direction, when contacts are wanted, from B's centre to
    // A's).
    static std::int32_t testSpheres(const SceneCollisionRequest& request, SceneNode* a, SceneNode* b,
                                    bool record, std::vector<SceneCollisionHit>& hits);
    // MA 0x00051820 (unnamed): the two nodes' own volumes (both collidable
    // with a volume of their own); precise for request types above 1; with
    // contacts wanted, one hit recorded per contact.
    static std::int32_t testVolumes(const SceneCollisionRequest& request, SceneNode* a, SceneNode* b,
                                    std::vector<SceneCollisionHit>& hits);

    SDS* sds() const { return m_sds; }
    SceneNode* root() const { return m_root; }

private:
    SDS* m_sds = nullptr;            // +0x00
    SceneNode* m_root = nullptr;     // +0x04
    std::vector<void*> m_candidates; // +0x08
};

class SceneRayQuery {
public:
    // MA 0x00051e00 (named SceneSphereQuery::SceneSphereQuery)
    SceneRayQuery(SDS* sds, SceneNode* root);
    // MA 0x0004bb10
    ~SceneRayQuery() = default;
    SceneRayQuery(const SceneRayQuery&) = delete;
    SceneRayQuery& operator=(const SceneRayQuery&) = delete;

    // MA 0x00051cf0 SceneRayQuery::Run (SceneMgr::RayQuery): the database's
    // nodes along the ray, each (not excluded, accepted by the filter) asked
    // to Intersect; each hit shortens the ray to its distance unless the
    // first hit is enough. On a hit result.type is the query's.
    bool run(const SceneQuery& query, SceneQueryResult& result);
    // MA 0x00051ec0 (named SceneSphereQuery::Run; SceneMgr's +0x1c through MA
    // 0x0004b7d0): every node's hit, the ray never shortened, inserted into
    // `results` by distance.
    bool runAll(const SceneQuery& query, std::list<SceneQueryResult>& results);
    // MA 0x00051e60 (unnamed, its list node made by MA 0x00051dd0): before
    // the first entry at the same or a greater distance, else at the end.
    static bool insertByDistance(const SceneQueryResult& result, std::list<SceneQueryResult>& results);

    SDS* sds() const { return m_sds; }
    SceneNode* root() const { return m_root; }

private:
    SDS* m_sds = nullptr;            // +0x00
    SceneNode* m_root = nullptr;     // +0x04
    std::vector<void*> m_candidates; // +0x08
};

} // namespace ma::engine
