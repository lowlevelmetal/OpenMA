#include "game/world/BlobShadow.h"

#include "core/Transform.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgTexture.h"
#include "engine/scene/CameraNode.h"
#include "engine/scene/LightNode.h"
#include "engine/scene/RootNode.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "engine/spatial/SDS.h"
#include "engine/terrain/Terrain.h"
#include "game/camera/CameraManager.h"
#include "game/camera/MACamera.h"
#include "game/camera/MACameraNode.h"
#include "engine/terrain/TerrainSceneNode.h"
#include "game/world/EntityAccess.h"
#include "game/world/G02Pending.h"
#include "game/world/Game.h"
#include "game/world/GameClassIds.h"
#include "game/world/World.h"
#include "game/world/roads/MARoad.h"
#include "game/world/terrain/MATerrain.h"
#include "game/world/environment/MAEnvironment.h"

#include <bit>

namespace ma::game {

namespace pending = g02_pending;
using engine::MoeEntity;
using engine::SceneNode;

namespace {

std::vector<SceneNode*> g_queryScratch;    // 0x387c08
std::vector<BlobShadow::Record> g_records; // 0x387c14
std::vector<SceneNode*> g_casters;         // 0x387c20
std::uint32_t g_casterCount = 0;           // 0x3849c4
std::uint32_t g_stat3849c0 = 0;            // 0x3849c0

constexpr float kOne = 1.0f;           // 0x2e8dc0
constexpr float kHalf = 0.5f;          // 0x2e9e64
constexpr float kQueryRadius = 0.625f; // 0x2f9d90
constexpr float kFarAlpha = 96.0f;     // 0x2f9d94
constexpr std::uint8_t kNearAlpha = 0x60;

} // namespace

std::vector<SceneNode*>& BlobShadow::queryScratch() {
    return g_queryScratch;
}
std::vector<BlobShadow::Record>& BlobShadow::records() {
    return g_records;
}
std::vector<SceneNode*>& BlobShadow::casters() {
    return g_casters;
}
std::uint32_t BlobShadow::lastCasterCount() {
    return g_casterCount;
}
std::uint32_t BlobShadow::stat3849c0() {
    return g_stat3849c0;
}

// MA 0x00235240 StaticInit_Object_387c08, MA 0x000cd1e0: 512 null entries.
void BlobShadow::constructQueryScratch() {
    g_queryScratch.assign(0x200, nullptr);
}

// MA 0x00235260 StaticInit_Object_387c14, MA 0x000cd290 (with MA 0x000cd100
// and MA 0x000cd040): 512 zero records. The other record helpers (MA
// 0x000ccdd0, 0x000cce20, 0x000ccfc0, 0x000cd0c0, 0x000cd190, 0x000cd500,
// 0x000cd691) are STLport's vector of the 0x1c-byte records.
void BlobShadow::constructRecords() {
    g_records.assign(0x200, Record{});
}

// MA 0x000cbd30
bool BlobShadow::setShadowTypeCB(MoeEntity& entity, bool alternate) {
    if (!entity.isKindOf(class_ids::MAEntity()) || entity_access::shadowReceiverType(&entity) != 1)
        return true;
    if (entity.isKindOf(class_ids::MARoad())) {
        if (SceneNode* node = static_cast<MARoad&>(entity).modelNode()) // MA 0x0011d1c0
            node->setShadowType(alternate ? 1 : 5);
    }
    if (entity.isKindOf(class_ids::MACorporal())) {
        if (SceneNode* node = entity_access::sceneNode(&entity)) {
            if (alternate) {
                entity_access::applyShadowType(&entity);
                return true;
            }
            node->setShadowType(5);
        }
    }
    return true;
}

// MA 0x000cbcd0
bool BlobShadow::setReceiveTypeCB(MoeEntity& entity, bool alternate) {
    if (!entity.isKindOf(class_ids::MAEntity()) || entity_access::shadowCasterType(&entity) == 0)
        return true;
    if (entity.isKindOf(class_ids::MACorporal())) {
        if (SceneNode* node = entity_access::sceneNode(&entity)) {
            if (alternate) {
                entity_access::applyShadowType(&entity);
                return true;
            }
            node->setShadowType(1);
        }
    }
    return true;
}

// MA 0x000ccba0
SceneNode* BlobShadow::findShadowLight(SceneNode* root) {
    if (root == nullptr)
        return nullptr;
    engine::ChildIterator it = 0;
    root->childBegin(it, engine::kActiveChildren);
    for (SceneNode* node = root->childNext(it, engine::kActiveChildren); node != nullptr;
         node = root->childNext(it, engine::kActiveChildren)) {
        if (node->type() == engine::SceneNodeType::Light &&
            (node->flags() & engine::node_flags::kVisible) != 0 &&
            static_cast<engine::LightNode*>(node)->kind() == engine::LightNode::kDirectional) // slot 47
            return node;
    }
    return nullptr;
}

// MA 0x000ccc00 BlobShadow::Init
bool BlobShadow::init() {
    World& world = World::get();
    engine::SceneMgr* scene = world.sceneMgr();
    // MA 0x000d4ee0 MAEnvironment::Get: an environment with a LightMapName.
    const MAEnvironment* environment = MAEnvironment::get();
    if (environment == nullptr || environment->lightMapName().empty()) {
        if (scene != nullptr) // OpenMA: the original has a scene by now
            scene->setLightmapPassEnabled(false);
        game_state::setBlobShadows(game_state::shadowTexture(), false);
        return true;
    }
    if (engine::MoeEntityLibrary* library = world.levelLibrary();
        library != nullptr && library->root() != nullptr) {
        engine::traversePostOrder(*library->root(), [](MoeEntity& e) { return setShadowTypeCB(e, false); });
        engine::traversePostOrder(*library->root(), [](MoeEntity& e) { return setReceiveTypeCB(e, false); });
    }
    engine::mgTexture* texture = nullptr;
    engine::mgD3DRenderer::get()->findTexture("Terrain/spot.tif", &texture); // MA 0x00033620, slot 16
    SceneNode* light = scene != nullptr ? findShadowLight(scene->root()) : nullptr;
    // The terrain entity (MA 0x00387d34): its node (+0x98) takes the light
    // (+0x168). OpenMA: nothing without a terrain entity and node (the
    // original has both in every level).
    if (MATerrain* terrain = MATerrain::instance(); terrain != nullptr && terrain->sceneNode() != nullptr)
        terrain->sceneNode()->setShadowLight(light);
    if (scene != nullptr)
        scene->setLightmapPassEnabled(true);
    game_state::setBlobShadows(texture, true);
    return true;
}

// MA 0x000cdd60
bool BlobShadow::collectCasters(SceneNode* node, std::vector<SceneNode*>& out) {
    if (node->type() == engine::SceneNodeType::Light &&
        static_cast<engine::LightNode*>(node)->castsLightmap()) // +0x174
        out.push_back(node);
    engine::ChildIterator it = 0;
    node->childBegin(it, engine::kActiveChildren);
    for (SceneNode* child = node->childNext(it, engine::kActiveChildren); child != nullptr;
         child = node->childNext(it, engine::kActiveChildren))
        collectCasters(child, out);
    return true;
}

// MA 0x000cde00 (assembly checked): the camera's direction (the first
// vector of Transform::GetPosDir, normalised) times its view distance b; the
// centre is the camera's position plus half of it, x from the rounded half,
// y from the unrounded one, z from half of the rounded product.
bool BlobShadow::gatherCasters(engine::SceneMgr* scene, SceneNode* camera, std::vector<SceneNode*>& out) {
    engine::SDS* sds = scene->sds();
    Vec3 position = camera->position();
    Vec3 direction;
    Vec3 unused;
    camera->rotation().getDirectionUp(&direction, &unused);
    direction.normalize();
    float a = 0.0f;
    float b = 0.0f;
    float c = 0.0f;
    // The camera node's camera (+0x168), its slot 9.
    if (engine::mgD3DCamera* d3d = static_cast<engine::CameraNode*>(camera)->camera())
        d3d->projection(&a, &b, &c);
    g_queryScratch.clear();
    const X87 dx = static_cast<X87>(direction.x) * b;
    const X87 dy = static_cast<X87>(direction.y) * b;
    const float dz = static_cast<float>(static_cast<X87>(direction.z) * b);
    const float halfX = static_cast<float>(dx * kHalf);
    const X87 halfY = dy * kHalf;
    const X87 halfZ = static_cast<X87>(dz) * kHalf;
    position.x = static_cast<float>(static_cast<X87>(halfX) + position.x);
    position.y = static_cast<float>(position.y + halfY);
    position.z = static_cast<float>(position.z + halfZ);
    const float radius = static_cast<float>(static_cast<X87>(b) * kQueryRadius);
    if (sds != nullptr) {
        std::vector<void*> hits;
        sds->querySphere(position, radius, hits);
        for (void* hit : hits)
            g_queryScratch.push_back(static_cast<SceneNode*>(hit));
    }
    for (SceneNode* node : g_queryScratch)
        collectCasters(node, out);
    return true;
}

// MA 0x000cdf20 (assembly checked)
void BlobShadow::buildRecords(const std::vector<SceneNode*>& casters, std::vector<Record>& records,
                              void* terrain, float alpha) {
    // MA 0x00061280 Terrain::GetWorldSizeX, 0x000612a0 GetWorldSizeZ and
    // 0x000628a0 Terrain::GetHeight on the terrain given. OpenMA: without one
    // (MATerrain, unit G17, makes it) the sizes and the height read as 0.
    auto* ground = static_cast<engine::Terrain*>(terrain);
    const float invX = static_cast<float>(kOne / (ground != nullptr ? ground->worldSizeX() : 0.0));
    const float invZ = static_cast<float>(kOne / (ground != nullptr ? ground->worldSizeZ() : 0.0));
    records.clear();
    for (SceneNode* node : casters) {
        // OpenMA (frame rate): between game frames, the blended position.
        const Vec3 world = alpha >= 1.0f ? node->worldPosition() : node->drawWorld(alpha).row(3);
        Vec3 probe = world; // GetHeight writes the height into the copy's y
        const X87 h = world.y - (ground != nullptr ? ground->getHeight(probe) : 0.0f);
        const float hf = static_cast<float>(h);
        if (!(h > 0.0))
            continue;
        const auto* light = static_cast<const engine::LightNode*>(node);
        const float maxHeight = light->lightmapMaxHeight(); // +0x17c
        if (!(hf <= maxHeight))
            continue;
        Record record;
        record.u = static_cast<float>(static_cast<X87>(world.x) * invX);
        record.height = hf;
        record.used = true;
        record.v = static_cast<float>(kOne - static_cast<X87>(world.z) * invZ);
        const float minHeight = light->lightmapMinHeight();      // +0x178
        const float nearSize = light->lightmapMinRadius();       // +0x180
        const float farSize = light->lightmapMaxRadius();        // +0x184
        const std::uint8_t* nearRgb = light->lightmapMinColor(); // +0x188
        const std::uint8_t* farRgb = light->lightmapMaxColor();  // +0x18c
        if (hf <= minHeight) {
            // At or below the minimum height (ordered: a NaN height or
            // minimum takes the blend, as the original's test does).
            record.sizeU = static_cast<float>(static_cast<X87>(invX) * nearSize);
            record.rgba[0] = nearRgb[0];
            record.rgba[1] = nearRgb[1];
            record.rgba[2] = nearRgb[2];
            record.rgba[3] = kNearAlpha;
            record.sizeV = static_cast<float>(static_cast<X87>(invZ) * nearSize);
        } else {
            const X87 t = (static_cast<X87>(hf) - minHeight) / (static_cast<X87>(maxHeight) - minHeight);
            const X87 size = (static_cast<X87>(farSize) - nearSize) * t + nearSize;
            record.sizeU = static_cast<float>(static_cast<X87>(invX) * size);
            record.sizeV = static_cast<float>(size * invZ);
            auto blend = [t](std::uint8_t from, std::uint8_t to) {
                const std::int32_t delta = static_cast<std::int32_t>(to) - static_cast<std::int32_t>(from);
                return static_cast<std::uint8_t>(
                    ftol32(static_cast<X87>(delta) * t + static_cast<X87>(from)));
            };
            record.rgba[2] = blend(nearRgb[2], farRgb[2]);
            record.rgba[1] = blend(nearRgb[1], farRgb[1]);
            record.rgba[0] = blend(nearRgb[0], farRgb[0]);
            record.rgba[3] = static_cast<std::uint8_t>(ftol32((static_cast<X87>(kOne) - t) * kFarAlpha));
        }
        records.push_back(record);
    }
}

// MA 0x000ce1a0
void BlobShadow::drawSpots(engine::SceneMgr* /*scene*/, void* terrain, engine::mgTexture* texture,
                           float alpha) {
    g_casterCount = static_cast<std::uint32_t>(g_casters.size());
    g_stat3849c0 = 0;
    buildRecords(g_casters, g_records, terrain, alpha);
    // The renderer's DrawScreenOverlays (slot 47, +0xbc) reads the records
    // as its ScreenOverlay: the same 0x1c bytes, the colour bytes a D3DCOLOR.
    std::vector<engine::ScreenOverlay> spots(g_records.size());
    for (std::size_t i = 0; i < g_records.size(); ++i) {
        const Record& r = g_records[i];
        engine::ScreenOverlay& spot = spots[i];
        spot.x = r.u;
        spot.unknown4 = std::bit_cast<std::uint32_t>(r.height);
        spot.y = r.v;
        spot.color = static_cast<std::uint32_t>(r.rgba[0]) | static_cast<std::uint32_t>(r.rgba[1]) << 8 |
                     static_cast<std::uint32_t>(r.rgba[2]) << 16 |
                     static_cast<std::uint32_t>(r.rgba[3]) << 24;
        spot.scaleX = r.sizeU;
        spot.scaleY = r.sizeV;
        spot.enabled = r.used;
    }
    engine::mgD3DRenderer::get()->drawScreenOverlays(spots.data(), static_cast<std::int32_t>(spots.size()),
                                                     texture); // MA 0x00033620, slot 47
}

// MA 0x000ce220
bool BlobShadow::render(float alpha) {
    if (!game_state::blobShadowsOn() || game_state::shadowTexture() == nullptr)
        return false;
    engine::SceneMgr* scene = World::get().sceneMgr();
    void* terrain = MATerrain::terrain(); // MA 0x00387d38
    g_casters.clear();
    CameraManager& cameras = CameraManager::get();                 // MA 0x00011820
    for (int i = 0; i < cameras.cameraCount(); ++i) {              // MA 0x000dce30
        const MACamera* camera = cameras.cameraAt(i);              // MA 0x000dce40
        if (camera->viewEnabled())                                 // +0xba
            gatherCasters(scene, camera->renderNode(), g_casters); // +0x9c
    }
    drawSpots(scene, terrain, game_state::shadowTexture(), alpha);
    return true;
}

} // namespace ma::game
