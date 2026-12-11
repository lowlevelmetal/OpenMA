#include "game/structures/BuildingHoleCutter.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntity.h"
#include "engine/render/VectorOps.h"
#include "engine/render/mgMesh.h"
#include "engine/scene/Object3D.h"
#include "engine/scene/SceneNode.h"
#include "engine/spatial/BoundingVolume.h"
#include "engine/spatial/Intersect.h"
#include "engine/spatial/Sphere.h"
#include "game/structures/BuildingMeshCut.h"
#include "game/structures/MABuilding.h"
#include "game/structures/MABuildingDestroyed.h"

#include <cstdint>
#include <utility>

namespace ma::game::building_cutter {

using engine::SceneNode;

namespace {

// The node tags MABuilding::Activate gives its windows (+0x154).
constexpr std::uintptr_t kWindowIn = 0x65;
constexpr std::uintptr_t kWindowOut = 0x66;
constexpr std::int32_t kMaxSteps = 6;
constexpr int kPasses = 7;    // 0x389484 clear
constexpr int kFewPasses = 3; // 0x389484 set

using MeshList = std::vector<std::pair<engine::Object3D*, engine::mgMesh*>>;

// MA 0x0018dda0 (unnamed; OpenMA: CollectMeshesRec): below `node`, the
// meshes of every Object3D (type 3, with bounds, its volume not cleared)
// whose mesh bounds, as a world sphere (the box's centre through the world
// matrix, half its diagonal), touch the hole's sphere; the nodes the cutter
// skips and those whose world sphere misses it are not entered. A mesh kept
// keeps the reference GetMesh gave; one left is released.
bool collect(const Vec3& centre, float radius, SceneNode* node, MeshList& out) {
    State& s = state();
    if (node == s.skipA || node == s.skipB)
        return true;
    engine::Sphere hole;
    hole.set(centre, radius);                               // MA 0x001fac70
    if (!engine::spheresOverlap(hole, node->worldSphere())) // MA 0x001f8eb0
        return true;
    if (node->type() == engine::SceneNodeType::Object3D &&
        (node->flags() & engine::node_flags::kNoVolume) == 0 &&
        (node->flags() & engine::node_flags::kHasBounds) != 0) {
        auto* object = static_cast<engine::Object3D*>(node);
        const engine::BoundingVolume* volume = node->volume();
        if (volume != nullptr && engine::spheresOverlap(hole, volume->bounds())) {
            for (std::size_t i = 0; i < object->meshes().size(); ++i) {
                engine::mgMesh* mesh = object->mesh(static_cast<std::uint32_t>(i)); // MA 0x00054310
                if (mesh == nullptr)
                    continue;
                Vec3 min;
                Vec3 max;
                mesh->bounds(&min, &max); // slot 16
                const float sumZ = static_cast<float>(static_cast<X87>(min.z) + max.z);
                Vec3 meshCentre;
                meshCentre.x = static_cast<float>((static_cast<X87>(min.x) + max.x) * 0.5f);
                meshCentre.y = static_cast<float>((static_cast<X87>(min.y) + max.y) * 0.5f);
                meshCentre.z = static_cast<float>(static_cast<X87>(sumZ) * 0.5f);
                node->world().transformPointInPlace(meshCentre); // MA 0x001f6670
                Vec3 diagonal;
                diagonal.x = static_cast<float>(static_cast<X87>(max.x) - min.x);
                diagonal.y = static_cast<float>(static_cast<X87>(max.y) - min.y);
                diagonal.z = static_cast<float>(static_cast<X87>(max.z) - min.z);
                engine::Sphere meshSphere;
                meshSphere.set(meshCentre,
                               static_cast<float>(engine::vec3Length(diagonal) * 0.5)); // MA 0x00037c20
                if (!engine::spheresOverlap(hole, meshSphere))
                    mesh->release(); // slot 29
                else
                    out.emplace_back(object, mesh); // MA 0x0018dd60 (push_back), 0x0018dbd0
            }
        }
    }
    engine::ChildIterator it;
    node->childBegin(it, 1); // slot 17
    for (SceneNode* child = node->childNext(it, 1); child != nullptr; child = node->childNext(it, 1))
        collect(centre, radius, child, out);
    return true;
}

} // namespace

State& state() {
    static State s; // 0x389454..0x38949c
    return s;
}

// MA 0x0018d9a0 BuildingHoleCutter::Begin
bool begin(engine::SceneMgr* scene, const Vec3& centre, SceneNode* model, engine::mgMesh* shardMesh,
           engine::MoeEntityLibrary* library, bool building) {
    end();
    State& s = state();
    s.scene = scene;
    s.centre = centre;
    s.library = library;
    s.shardMesh = shardMesh;
    s.model = model;
    s.building = building;
    auto* owner = model != nullptr ? static_cast<engine::MoeEntity*>(model->owner()) : nullptr; // +0x150
    if (!building) {
        if (MABuildingDestroyed* collapse = asBuildingDestroyed(owner))
            s.skipA = collapse->interiorNode(); // +0x1a8 (0x389478 keeps its value)
    } else if (MABuilding* b = asBuilding(owner)) {
        s.skipA = b->interiorNode(); // +0x244
        s.skipB = b->lightsNode();   // +0x250
    }
    return true;
}

// MA 0x0018e1c0 BuildingHoleCutter::Cut
bool cut(SceneNode* model, float radius, const Vec3& /*centre*/) {
    State& s = state();
    s.radius = radius;
    collectMeshes(radius, model);
    for (int pass = s.fewPasses ? kFewPasses : kPasses; pass != 0; --pass) {
        if (s.collected && s.steps < kMaxSteps) {
            for (const std::unique_ptr<BuildingMeshCut>& cutter : s.cutters)
                cutter->step(); // MA 0x001a4fb0
            ++s.steps;
        }
    }
    return !s.cutters.empty();
}

// MA 0x0018d940 BuildingHoleCutter::End
bool end() {
    State& s = state();
    s.cutters.clear(); // MA 0x001a3de0 and delete, each
    s.steps = 0;
    s.collected = false;
    s.unknown454 = 0.0f;
    return true;
}

// MA 0x0018dfb0 BuildingHoleCutter::CollectMeshes
bool collectMeshes(float radius, SceneNode* model) {
    State& s = state();
    s.collected = false;
    s.model = model;
    MeshList meshes;
    s.collected = model != nullptr && collect(s.centre, radius, model, meshes);
    if (!s.collected)
        return false;
    for (const auto& [node, mesh] : meshes) {
        float meshRadius = radius;
        bool glass = false;
        bool fire = false;
        bool concrete = false;
        if (s.building) {
            const auto tag = reinterpret_cast<std::uintptr_t>(node->userData154()); // +0x154
            if (tag == kWindowIn)
                meshRadius = static_cast<float>(static_cast<X87>(radius) + radius);
            else if (tag == kWindowOut)
                glass = true;
            else
                concrete = true;
            fire = true;
        }
        s.cutters.push_back(std::make_unique<BuildingMeshCut>(s.centre, meshRadius, node, mesh, s.shardMesh,
                                                              s.library, model->owner(), glass, fire,
                                                              concrete)); // MA 0x001a3cb0
    }
    return true;
}

} // namespace ma::game::building_cutter
