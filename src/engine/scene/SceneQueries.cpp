#include "engine/scene/SceneQueries.h"

#include "engine/scene/SceneNode.h"
#include "engine/spatial/BoundingVolume.h"
#include "engine/spatial/SDS.h"

namespace ma::engine {

using namespace node_flags;

namespace {

// The candidate vectors' reservation (MA 0x00036290 on 0x100).
constexpr std::size_t kCandidateReserve = 0x100;

bool collidableWithBounds(const SceneNode* node) {
    return (node->flags() & kCollidableChildren) != 0 && (node->flags() & kHasBounds) != 0;
}

// A node with a collision volume of its own: collidable (bit 2), a volume
// (bit 10 clear) and bounds (bit 4).
bool hasOwnVolume(const SceneNode* node) {
    const std::uint32_t f = node->flags();
    return (f & kCollidable) != 0 && (f & kNoVolume) == 0 && (f & kHasBounds) != 0;
}

} // namespace

// --- SceneQuery's initialisers -----------------------------------------------------------------

// MA 0x00051f70 SceneQuery::InitRay
void SceneQuery::initRay(const Ray& ray, float rayLength) {
    origin = ray.origin;
    dir = ray.dir;
    length = rayLength;
    findNearest = 1;
    exclude = nullptr;
    type = static_cast<std::int32_t>(SceneQueryType::Type2);
    wantDetails = false;
    filter = nullptr;
    collidablesOnly = true;
}

void SceneQuery::initRay(const Vec3 (&ray)[2], float rayLength) {
    Ray r;
    r.origin = ray[0];
    r.dir = ray[1];
    initRay(r, rayLength);
}

// MA 0x00051fb0 SceneQuery::InitRayFiltered
void SceneQuery::initRayFiltered(const Ray& ray, float rayLength, SceneQueryFilter* queryFilter) {
    origin = ray.origin;
    dir = ray.dir;
    length = rayLength;
    exclude = nullptr;
    wantDetails = false;
    findNearest = 1;
    type = static_cast<std::int32_t>(SceneQueryType::Type2);
    filter = queryFilter;
    collidablesOnly = true;
}

// --- SceneCollisionQuery -----------------------------------------------------------------------

// MA 0x000516a0
SceneCollisionQuery::SceneCollisionQuery(SDS* sds, SceneNode* root) : m_sds(sds), m_root(root) {
    m_candidates.reserve(kCandidateReserve);
}

// MA 0x00051740
std::int32_t SceneCollisionQuery::testSpheres(const SceneCollisionRequest& request, SceneNode* a,
                                              SceneNode* b, bool record,
                                              std::vector<SceneCollisionHit>& hits) {
    if (!collidableWithBounds(a) || !collidableWithBounds(b))
        return 0;
    if (a->boundsVolume().intersect(b->boundsVolume(), 0, nullptr, false) == 0) // SphereVolume slot 4
        return 0;
    if (record) {
        // MA 0x00051700 (the record's push_back; MA 0x000514e0 its growth with
        // MA 0x00051480, 0x000514b0, 0x00051440 and the unwinding 0x0005167a).
        // The original leaves +0x00, +0x0c, +0x18 (and the direction when
        // no contacts are wanted) as its stack had them; zero here.
        SceneCollisionHit hit;
        hit.topA = request.nodeA;
        hit.nodeA = a;
        hit.topB = request.nodeB;
        hit.nodeB = b;
        if (request.wantContacts)
            hit.direction = a->worldSphere().center - b->worldSphere().center; // MA 0x000300e0 Vec3::Sub
        hits.push_back(hit);
    }
    return 1;
}

// MA 0x00051820. The contacts are gathered in a static vector (MA
// 0x003683bc, made on first use and freed at exit by MA 0x00237fe0), cleared
// when wanted (MA 0x000513f0).
std::int32_t SceneCollisionQuery::testVolumes(const SceneCollisionRequest& request, SceneNode* a,
                                              SceneNode* b, std::vector<SceneCollisionHit>& hits) {
    if (!hasOwnVolume(a) || !hasOwnVolume(b))
        return 0;
    static std::vector<VolumeContact> contacts;
    std::vector<VolumeContact>* wanted = nullptr;
    if (request.wantContacts) {
        contacts.clear();
        wanted = &contacts;
    }
    const std::int32_t count = a->volume()->intersect(*b->volume(), request.type > 1 ? 1 : 0, wanted, false);
    if (count != 0 && request.wantContacts) {
        for (const VolumeContact& contact : contacts) {
            SceneCollisionHit hit;
            hit.topA = request.nodeA;
            hit.nodeA = a;
            hit.volumeA = nullptr;
            hit.topB = request.nodeB;
            hit.nodeB = b;
            hit.volumeB = contact.volume;
            hit.direction = contact.direction;
            hits.push_back(hit);
        }
    }
    return count;
}

// MA 0x000519e0
std::int32_t SceneCollisionQuery::testTrees(const SceneCollisionRequest& request, SceneNode* a, SceneNode* b,
                                            std::vector<SceneCollisionHit>& hits, std::uint32_t leaves) {
    if (testSpheres(request, a, b, false, hits) == 0)
        return 0;
    std::int32_t count = 0;
    const bool leafA =
        a->children().empty() || (a->flags() & kVolumeCoversChildren) != 0 || (leaves & 1u) != 0;
    const bool leafB =
        b->children().empty() || (b->flags() & kVolumeCoversChildren) != 0 || (leaves & 2u) != 0;
    if (!leafA) {
        if ((a->flags() & kNoVolume) == 0 && (a->flags() & kHasBounds) != 0) {
            count = testTrees(request, a, b, hits, leaves | 1u);
            if (count > 0 && request.findAll == 0)
                return count;
        }
        ChildIterator it = 0;
        a->childBegin(it, kActiveChildren);
        for (SceneNode* child = a->childNext(it, kActiveChildren); child != nullptr;
             child = a->childNext(it, kActiveChildren)) {
            count += testTrees(request, child, b, hits, 0);
            if (count > 0 && request.findAll == 0)
                return count;
        }
        return count;
    }
    if (!leafB) {
        if ((b->flags() & kNoVolume) == 0 && (b->flags() & kHasBounds) != 0) {
            count = testTrees(request, a, b, hits, leaves | 2u);
            if (count > 0 && request.findAll == 0)
                return count;
        }
        ChildIterator it = 0;
        b->childBegin(it, kActiveChildren);
        for (SceneNode* child = b->childNext(it, kActiveChildren); child != nullptr;
             child = b->childNext(it, kActiveChildren)) {
            count += testTrees(request, a, child, hits, 0);
            if (count > 0 && request.findAll == 0)
                return count;
        }
        return count;
    }
    return testVolumes(request, a, b, hits);
}

// MA 0x00051bb0
std::int32_t SceneCollisionQuery::queryPair(const SceneCollisionRequest& request,
                                            std::vector<SceneCollisionHit>& hits) {
    if (request.type == 0)
        return testSpheres(request, request.nodeA, request.nodeB, true, hits);
    if (request.type > 0 && request.type <= 2)
        return testTrees(request, request.nodeA, request.nodeB, hits, 0);
    return 0;
}

// MA 0x00051c00. The candidates come from the database's QueryHandle of the
// node's handle (slot 7), in the database's order, the node itself left
// out; the request is copied and each candidate becomes its nodeB.
std::int32_t SceneCollisionQuery::queryNearby(const SceneCollisionRequest& request,
                                              std::vector<SceneCollisionHit>& hits) {
    SceneNode* node = request.nodeA;
    if (!collidableWithBounds(node))
        return 0;
    m_candidates.clear();
    // OpenMA: a node that is not filed in the database (not a root child) has
    // no handle; the original would dereference it.
    if (node->sdsHandle() == nullptr)
        return 0;
    m_sds->queryHandle(node->sdsHandle(), m_candidates);
    SceneCollisionRequest local = request;
    std::int32_t total = 0;
    for (void* candidate : m_candidates) {
        local.nodeB = static_cast<SceneNode*>(candidate);
        std::int32_t count = 0;
        if (local.type == 0)
            count = testSpheres(local, local.nodeA, local.nodeB, true, hits);
        else if (local.type > 0 && local.type <= 2)
            count = testTrees(local, local.nodeA, local.nodeB, hits, 0);
        total += count;
    }
    return total;
}

// --- SceneRayQuery -----------------------------------------------------------------------------

// MA 0x00051e00
SceneRayQuery::SceneRayQuery(SDS* sds, SceneNode* root) : m_sds(sds), m_root(root) {
    m_candidates.reserve(kCandidateReserve);
}

// MA 0x00051cf0 SceneRayQuery::Run
bool SceneRayQuery::run(const SceneQuery& query, SceneQueryResult& result) {
    m_candidates.clear();
    Ray ray;
    ray.origin = query.origin;
    ray.dir = query.dir;
    m_sds->queryRay(ray, query.length, m_candidates); // slot 6
    SceneQuery local = query;
    SceneQueryFilter* filter = query.filter;
    bool hit = false;
    for (void* candidate : m_candidates) {
        auto* node = static_cast<SceneNode*>(candidate);
        if (node == query.exclude)
            continue;
        if (filter != nullptr && !filter->accept(node)) // filter slot 0
            continue;
        if (!node->intersect(local, result)) // node slot 26
            continue;
        hit = true;
        if (query.findNearest == 0)
            break;
        local.length = result.distance;
    }
    if (hit)
        result.type = query.type;
    return hit;
}

// MA 0x00051e60 (the node, 0x48 bytes from the node allocator, MA 0x00051dd0)
bool SceneRayQuery::insertByDistance(const SceneQueryResult& result, std::list<SceneQueryResult>& results) {
    auto it = results.begin();
    while (it != results.end() && !(result.distance <= it->distance))
        ++it;
    results.insert(it, result);
    return true;
}

// MA 0x00051ec0. The result record is the same for every candidate (the
// original's is on its stack, not cleared between them).
bool SceneRayQuery::runAll(const SceneQuery& query, std::list<SceneQueryResult>& results) {
    m_candidates.clear();
    Ray ray;
    ray.origin = query.origin;
    ray.dir = query.dir;
    m_sds->queryRay(ray, query.length, m_candidates);
    SceneQueryFilter* filter = query.filter;
    bool any = false;
    SceneQueryResult result;
    for (void* candidate : m_candidates) {
        auto* node = static_cast<SceneNode*>(candidate);
        if (node == query.exclude)
            continue;
        if (filter != nullptr && !filter->accept(node))
            continue;
        if (node->intersect(query, result)) {
            insertByDistance(result, results);
            any = true;
        }
    }
    return any;
}

} // namespace ma::engine
