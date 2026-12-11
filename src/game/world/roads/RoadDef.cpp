#include "game/world/roads/RoadDef.h"

#include "core/Matrix.h"
#include "core/Scalar.h"
#include "engine/core/FrameHashTable.h"
#include "engine/moe/MoeEntity.h"
#include "engine/scene/SceneNode.h"
#include "fmt/IniFile.h"
#include "fmt/RoadFile.h"
#include "game/world/World.h"
#include "game/world/roads/MARoad.h"
#include "vfs/StreamIO.h"

#include <string>

namespace ma::game {

namespace {

// 0x0030319c: how close two attachment points must be, per axis, to join.
constexpr float kLinkTolerance = 0.1f;

// The ray placed by `m`: the point by Matrix4::TransformPoint (MA
// 0x001f65f0), the direction by Vec3::RotateByMatrix3 (MA 0x001f6770).
void placeRay(RoadRay& ray, const Mat44& m) {
    ray.world = ray.local;
    ray.world.origin = m.transformPoint(ray.world.origin);
    m.rotateInPlace(ray.world.dir);
}

// MA 0x0011d450 (unnamed): a road piece's attachments lose their links.
bool clearLinksCB(engine::MoeEntity& entity) {
    if (MARoad* road = asRoad(&entity)) {
        for (RoadRay& ray : road->definition().attachments)
            ray.link = nullptr;
    }
    return true;
}

// MA 0x0011d4a0 (unnamed; the callback, `entity` the visited one and `road`
// the context): each attachment of `road` joins the first attachment of
// another piece whose world point is within 0.1 of it, compared x, then z,
// then y on the differences rounded to float (Math::Abs).
bool linkAttachmentsCB(engine::MoeEntity& entity, MARoad& road) {
    MARoad* other = asRoad(&entity);
    if (other == nullptr || other == &road)
        return true;
    for (RoadRay& a : road.definition().attachments) {
        for (RoadRay& b : other->definition().attachments) {
            const float dx = static_cast<float>(static_cast<X87>(a.world.origin.x) - b.world.origin.x);
            if (!(math::abs(dx) < kLinkTolerance))
                continue;
            const float dz = static_cast<float>(static_cast<X87>(a.world.origin.z) - b.world.origin.z);
            if (!(math::abs(dz) < kLinkTolerance))
                continue;
            const float dy = static_cast<float>(static_cast<X87>(a.world.origin.y) - b.world.origin.y);
            if (!(math::abs(dy) < kLinkTolerance))
                continue;
            a.link = b.owner;
            b.link = a.owner;
            break;
        }
    }
    return true;
}

// MA 0x0011d7a0 (unnamed): for a road piece, the whole tree from `root` is
// walked (post-order) to join its attachments.
bool linkRoadCB(engine::MoeEntity& entity, engine::MoeEntity& root) {
    if (MARoad* road = asRoad(&entity))
        engine::traversePostOrder(root, [road](engine::MoeEntity& e) { return linkAttachmentsCB(e, *road); });
    return true;
}

} // namespace

// MA 0x0011d280 (named RoadNode::Transform)
void RoadRay::transform(const Vec3& position, Transform& rotation) {
    Mat44 m = rotation.matrix(); // UpdateMatrix when dirty, then +0x20
    m.m[3][0] = position.x;
    m.m[3][1] = position.y;
    m.m[3][2] = position.z;
    placeRay(*this, m);
}

// MA 0x0011d6a0 (unnamed)
void RoadRay::placeByOwner() {
    Mat44 m;
    if (engine::SceneNode* node = owner->modelNode()) {
        m = node->world(); // +0x110
    } else {
        const Vec3 position = owner->roadPosition();
        m = owner->roadRotation().matrix();
        m.m[3][0] = position.x;
        m.m[3][1] = position.y;
        m.m[3][2] = position.z;
    }
    placeRay(*this, m);
}

// MA 0x0011faa0 RoadDef::ParseRoadsSection (one record)
RoadNode makeRoadNode(const fmt::RoadNode& parsed, std::uint32_t ownerUid) {
    RoadNode node;
    node.type = static_cast<std::int32_t>(parsed.type);
    node.flags = parsed.flags;
    node.ownerUid = ownerUid;
    node.ray.local.set({parsed.point[0], parsed.point[1], parsed.point[2]},
                       {0.0f, 0.0f, 1.0f}); // MA 0x001f7d20
    node.connects = parsed.connects;
    return node;
}

// MA 0x0011faa0 RoadDef::ParseRoadsSection
bool parseRoadNodes(fmt::IniFile& ini, std::vector<RoadNode>& nodes, std::uint32_t ownerUid) {
    std::vector<fmt::RoadNode> parsed;
    std::string why;
    if (!fmt::readRoadsSection(ini, parsed, why)) {
        nodes.clear();
        return false;
    }
    nodes.clear();
    nodes.reserve(parsed.size());
    for (const fmt::RoadNode& p : parsed)
        nodes.push_back(makeRoadNode(p, ownerUid));
    return true;
}

// MA 0x001ff510 IniFile::Load (the fmt module's reader has no file layer)
bool loadIniFile(fmt::IniFile& ini, const std::string& path) {
    engine::FrameHashTable::get();
    vfs::StreamIO stream;
    if (!stream.open(World::defaultFileManager(), path, vfs::StreamIO::kRead | vfs::StreamIO::kWholeFile)) {
        engine::FrameHashTable::get();
        return false;
    }
    std::vector<std::byte> bytes(stream.size());
    if (!bytes.empty())
        stream.read(bytes);
    ini.parse(bytes);
    stream.close();
    engine::FrameHashTable::get();
    return true;
}

// MA 0x0011d7d0 (unnamed)
void linkRoads(engine::MoeEntity* root) {
    if (root == nullptr) // OpenMA: the original walks a null root only on an empty level, which faults
        return;
    engine::traversePostOrder(*root, &clearLinksCB);
    engine::traversePostOrder(*root, [root](engine::MoeEntity& e) { return linkRoadCB(e, *root); });
}

} // namespace ma::game
