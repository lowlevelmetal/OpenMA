#pragma once

// The records of a scene query (local/re/maps/scene.md 9): what is asked
// (SceneQuery, 0x34 bytes) and what was hit (SceneQueryResult, 0x40 bytes).
// The query objects that run them over the spatial database, and the
// initialisers, are unit E08's (MA 0x00051f70 SceneQuery::InitRay and the
// classes of SceneMgr +0x18/+0x1c); the scene nodes read and fill the
// records in their Intersect slots (unit E07), so the layout is defined here.

#include "core/Math.h"

#include <cstdint>

namespace ma::engine {

class SceneNode;

// The kinds of query: SceneNode::DispatchQuery sends each to its own node
// slot (43..46).
enum class SceneQueryType : std::int32_t {
    Type0 = 0, // the node's bounding sphere only (slots 43 and 44)
    Type1 = 1,
    Type2 = 2, // the bounding sphere, then the node's volume (slot 45)
    Type3 = 3, // the bounding sphere, never a hit itself (slot 46)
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
};

struct SceneQueryResult {
    std::int32_t type = 0;     // +0x00
    SceneNode* node = nullptr; // +0x04 the node whose Intersect reported the hit (the top of the hit chain)
    SceneNode* leaf = nullptr; // +0x08 the node whose own test hit
    float distance = 0;        // +0x0c along the ray
    std::uint8_t unknown10[0x24] = {}; // +0x10 (not written by unit E07)
    Vec3 point;                        // +0x34 the volume's detail (SceneQuery::wantDetails)
};

} // namespace ma::engine
