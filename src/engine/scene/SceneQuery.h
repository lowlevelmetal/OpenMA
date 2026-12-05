#pragma once

// The records of a scene query (local/re/maps/scene.md 9): what is asked
// (SceneQuery, 0x34 bytes) and what was hit (SceneQueryResult, 0x40 bytes),
// and the records of the node-against-node collision query
// (SceneCollisionRequest, 0x14 bytes, and SceneCollisionHit, 0x28 bytes).
// The query objects that run them over the spatial database and the
// initialisers are unit E08's (engine/scene/SceneQueries.h); the scene nodes
// read and fill the records in their Intersect slots (unit E07) and Object3D
// fills the triangle of a mesh hit (unit E08).

#include "core/Math.h"

#include <cstdint>

namespace ma::engine {

class BoundingVolume;
class SceneNode;

// The kinds of query: SceneNode::DispatchQuery sends each to its own node
// slot (43..46).
enum class SceneQueryType : std::int32_t {
    Type0 = 0, // the node's bounding sphere only (slots 43 and 44)
    Type1 = 1,
    Type2 = 2, // the bounding sphere, then the node's volume (slot 45)
    Type3 = 3, // the bounding sphere, never a hit itself (slot 46); Object3D: its meshes' triangles
};

// A filter the caller can give: true lets the node be tested
// (SceneQuery +0x2c, called through its vtable slot 0).
class SceneQueryFilter {
public:
    virtual bool accept(SceneNode* node) = 0;

protected:
    ~SceneQueryFilter() = default;
};

struct SceneQuery {
    std::int32_t type = 0;              // +0x00 SceneQueryType
    Vec3 origin;                        // +0x04 the ray or segment start
    Vec3 dir;                           // +0x10 its direction
    float length = 0;                   // +0x1c the ray's length or the sphere's radius
    std::int32_t findNearest = 1;       // +0x20 0: the first hit ends the search
    SceneNode* exclude = nullptr;       // +0x24 a node the query skips
    bool wantDetails = false;           // +0x28 fill SceneQueryResult::point
    SceneQueryFilter* filter = nullptr; // +0x2c
    bool collidablesOnly = true;        // +0x30 skip nodes without the collidable bit (3)

    // MA 0x00051f70 SceneQuery::InitRay: a ray query (type 2) from `ray`
    // (copied as it is, the direction not normalized) of `length`: nearest
    // hit, nothing excluded, no details, no filter, collidables only.
    void initRay(const Ray& ray, float length);
    void initRay(const Vec3 (&ray)[2], float length);
    // MA 0x00051fb0 SceneQuery::InitRayFiltered: the same with a filter.
    void initRayFiltered(const Ray& ray, float length, SceneQueryFilter* filter);
};

struct SceneQueryResult {
    std::int32_t type = 0;     // +0x00 the query's type (the ray query object's Run sets it)
    SceneNode* node = nullptr; // +0x04 the node whose Intersect reported the hit (the top of the hit chain)
    SceneNode* leaf = nullptr; // +0x08 the node whose own test hit
    float distance = 0;        // +0x0c along the ray
    Vec3 triangle[3];          // +0x10, +0x1c, +0x28 the mesh triangle hit (Object3D, world space)
    Vec3 point; // +0x34 the volume's detail, or the triangle's normal (SceneQuery::wantDetails)
};

// The question of the node-against-node collision query (SceneMgr +0x18,
// MA 0x00051c00 and 0x00051bb0).
struct SceneCollisionRequest {
    std::int32_t type = 0;      // +0x00 0: bounding spheres only; 1, 2: down the trees to the volumes
                                //       (2 tests the volumes precisely)
    SceneNode* nodeA = nullptr; // +0x04 the node asking
    SceneNode* nodeB = nullptr; // +0x08 the node tested (each candidate in turn for the nearby query)
    bool wantContacts = false;  // +0x0c record the hits (SceneCollisionHit)
    std::int32_t findAll = 0;   // +0x10 0: a tree pair stops at its first hit
};

// One recorded hit of the collision query (0x28 bytes).
struct SceneCollisionHit {
    std::uint32_t unknown00 = 0;             // +0x00 not written by the query (left as it was)
    SceneNode* topA = nullptr;               // +0x04 the request's nodeA
    SceneNode* nodeA = nullptr;              // +0x08 the node of A's tree that hit
    const BoundingVolume* volumeA = nullptr; // +0x0c 0 (volume tests), not written (sphere tests)
    SceneNode* topB = nullptr;               // +0x10 the request's nodeB
    SceneNode* nodeB = nullptr;              // +0x14 the node of B's tree that hit
    const BoundingVolume* volumeB = nullptr; // +0x18 the volume part the contact names (volume tests)
    Vec3 direction;                          // +0x1c from B to A (the spheres' centres, or the contact's)
};

} // namespace ma::engine
