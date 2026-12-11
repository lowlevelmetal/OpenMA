#pragma once

// Road definitions as the game keeps them (unit G13, local/re/maps/world.md
// 9): what MARoad reads from a .road file (format part: fmt/RoadFile.h,
// docs/formats/road-map.md), with the rays placed in the world.
//
// The original keeps these in STLport containers; the port uses std::vector
// and std::string, which replace the containers' helpers wholesale: the
// attachment vector (0x38-byte records: MA 0x0011d230 copy, 0x0011d800
// uninitialized fill, 0x0011d830 uninitialized copy, 0x0011d860 deallocate,
// 0x0011d8a0 allocate, 0x0011d9c0 allocate and copy, 0x0011db00 copy
// constructor, 0x0011dc20 assignment, 0x0011de10 insert with reallocation),
// the int vector of a node's links (0x0011d930 allocate, 0x0011dd50 copy
// constructor), the node vector (0x54-byte records: 0x0011db90 allocate,
// 0x0011dfd0 and 0x0011e080 copy constructors, 0x0011e020 fill, 0x0011e100
// copy, 0x0011e180 backward copy, 0x0011e270 destructor, 0x0011e2e0
// allocate and copy, 0x0011e390 uninitialized copy, 0x0011e410 uninitialized
// fill, 0x0011e490 copy constructor, 0x0011e520 assignment, 0x0011e650
// insert with reallocation, 0x0011eca0 fill insert, 0x0011f940 resize), the
// definition's own members (0x0011e7b0 destructor and its thunk 0x0011ebf0,
// 0x0011e810 assignment, 0x0011ec00 copy constructor) and the exception
// unwind blocks (0x0011da4c, 0x0011dfa8, 0x0011e36c, 0x0011e777,
// 0x0011f7b6).

#include "core/Geometry.h"
#include "core/Transform.h"
#include "core/Vector.h"

#include <cstdint>
#include <string>
#include <vector>

namespace ma::fmt {
class IniFile;
struct RoadNode;
} // namespace ma::fmt

namespace ma::engine {
class MoeEntity;
}

namespace ma::game {

class MARoad;

// An attachment point of a road piece (0x38 bytes): where another piece
// may join it. Each road node carries one too.
struct RoadRay {
    Ray local;               // +0x00 the file's point and direction (normalized)
    Ray world;               // +0x18 the same placed in the world
    MARoad* owner = nullptr; // +0x30 the road piece it belongs to
    MARoad* link = nullptr;  // +0x34 the piece joined there (MA 0x0011d4a0)

    // MA 0x0011d280 (named RoadNode::Transform; it transforms one of these
    // records, the attachments' as well as the nodes'; OpenMA:
    // RoadRay::Transform): the world ray is the local one by the rotation's
    // matrix (rebuilt first when dirty) with `position` as its translation
    // row: the point by Matrix4::TransformPoint, the direction by the upper
    // 3x3.
    void transform(const Vec3& position, Transform& rotation);
    // MA 0x0011d6a0 (unnamed; OpenMA: RoadRay::PlaceByOwner): the same by the
    // owner's model node's world matrix, or by the owner's position and
    // rotation while it has no model.
    void placeByOwner();
};

// An AI path point of a road piece (0x54 bytes; the [Roads] section).
struct RoadNode {
    std::int32_t type = 0;              // +0x00 fmt::RoadNodeType
    std::int32_t flags = 0;             // +0x04 fmt::kRoadEntrance, kRoadExit
    std::uint32_t ownerUid = 0;         // +0x08 the entity whose nodes these are (0 for a road piece)
    RoadRay ray;                        // +0x0c the point, direction (0, 0, 1)
    std::vector<std::int32_t> connects; // +0x44 indices of the nodes it leads to
    std::uint32_t unknown50 = 0;        // +0x50 (0; no reader found)
};

// A road piece's definition (0x44 bytes), embedded in MARoad at +0x98 and
// cached by RoadDefinition path (MARoad::getCachedDefinition).
struct RoadDef {
    std::string modelPath; // +0x00 the model, from the .road's folder (Rainy_ prefixed when it rains)
    float length = 0.0f;   // +0x0c [params] fLength
    float width = 0.0f;    // +0x10 [params] fWidth
    std::vector<RoadRay> attachments; // +0x14 [attachments]
    std::vector<RoadNode> nodes;      // +0x20 [Roads]
    Vec3 boundaryMin;                 // +0x2c [boundary] point1
    Vec3 boundaryMax;                 // +0x38 [boundary] point2
};

// MA 0x0011faa0 RoadDef::ParseRoadsSection, one record: the point read
// (fmt::RoadNode) as a node of `ownerUid` whose ray starts there with the
// direction (0, 0, 1) (Ray::Set).
RoadNode makeRoadNode(const fmt::RoadNode& parsed, std::uint32_t ownerUid);

// MA 0x0011faa0 RoadDef::ParseRoadsSection, the game part over the format's
// (fmt::readRoadsSection): `nodes` becomes the [Roads] points, each node's
// ray at its point with the direction (0, 0, 1) and `ownerUid` as its
// owner. On a missing or malformed line the nodes are all dropped and the
// answer is false.
bool parseRoadNodes(fmt::IniFile& ini, std::vector<RoadNode>& nodes, std::uint32_t ownerUid);

// MA 0x001ff510 IniFile::Load(path), as the road code calls it: the file read
// whole through the game's file manager (World::defaultFileManager) and
// parsed; false when it cannot be opened.
bool loadIniFile(fmt::IniFile& ini, const std::string& path);

// MA 0x0011d7d0 (unnamed; OpenMA: LinkRoads, called by Game::InitLevel
// after the activation pass): every road piece's attachment links cleared
// (MA 0x0011d450), then each attachment of each piece joined to the
// attachment of another piece whose world point lies within 0.1 on every
// axis (MA 0x0011d7a0, 0x0011d4a0). Both walks are post-order from `root`.
void linkRoads(engine::MoeEntity* root);

} // namespace ma::game
