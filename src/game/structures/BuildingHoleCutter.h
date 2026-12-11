#pragma once

// The building hole cutter (unit G20, local/re/maps/subobj.md 6.2,
// _critic2.md 2.5 #3): the process-wide state at 0x00389454..0x0038949c
// that MABuilding::CutHole drives as Begin, Cut, End. Begin records the
// hole's centre, the model, the shard mesh, the library and whether the
// model belongs to a building (rather than its collapse), and the model's
// nodes the cutter must leave alone (its INTERIOR and LIGHTS). Cut gathers
// the meshes of the model's objects whose bounds touch the hole's sphere
// (one mesh cutter each, BuildingMeshCut.h) and runs each cutter through its
// steps: 3 passes, or 7 when 0x00389484 is clear (nothing sets it), at most
// 6 steps per Cut. End deletes the mesh cutters.

#include "core/Math.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace ma::engine {
class MoeEntityLibrary;
class SceneMgr;
class SceneNode;
class mgMesh;
} // namespace ma::engine

namespace ma::game {

class BuildingMeshCut;

namespace building_cutter {

// The cutter's statics, as the original keeps them (0x00389454..0x0038949c).
struct State {
    float unknown454 = 0.0f;                     // 0x389454 (End clears it; no reader found)
    engine::MoeEntityLibrary* library = nullptr; // 0x389458 Begin's library
    float radius = 0.0f;                         // 0x38945c Cut's radius
    bool collected = false;                      // 0x389460 CollectMeshes found meshes
    engine::SceneMgr* scene = nullptr;           // 0x389464
    engine::SceneNode* model = nullptr;          // 0x389468
    std::int32_t steps = 0;                      // 0x38946c the steps run since Begin
    // 0x389470: no reader found.
    engine::SceneNode* skipA = nullptr;  // 0x389474 the INTERIOR node to leave alone
    engine::SceneNode* skipB = nullptr;  // 0x389478 the LIGHTS node (not reset for a collapse model)
    bool building = false;               // 0x38947c the model belongs to an MABuilding
    engine::mgMesh* shardMesh = nullptr; // 0x389480 the World's shard mesh
    bool fewPasses = false;              // 0x389484 (3 passes instead of 7; never set)
    Vec3 centre;                         // 0x389488 the hole's centre (world)
    std::vector<std::unique_ptr<BuildingMeshCut>> cutters; // 0x389494 (StaticInit_Object_389494)
};
State& state();

// MA 0x0018d9a0 BuildingHoleCutter::Begin(scene, centre, model, shardMesh,
// library, building): End first; the arguments recorded; the nodes to skip
// taken from the model's owner (a building's INTERIOR and LIGHTS, a collapse
// model's INTERIOR only). True.
bool begin(engine::SceneMgr* scene, const Vec3& centre, engine::SceneNode* model, engine::mgMesh* shardMesh,
           engine::MoeEntityLibrary* library, bool building);
// MA 0x0018e1c0 BuildingHoleCutter::Cut(model, radius, centre): the meshes
// collected, then the passes; whether any mesh cutter exists.
bool cut(engine::SceneNode* model, float radius, const Vec3& centre);
// MA 0x0018d940 BuildingHoleCutter::End: the mesh cutters deleted, the step
// count, the collected flag and 0x389454 cleared. True.
bool end();
// MA 0x0018dfb0 BuildingHoleCutter::CollectMeshes(radius, model): the meshes
// touching the sphere (MA 0x0018dda0), one mesh cutter each, its radius
// doubled for an "_in" window (node type 0x65) and its glass flag set for an
// "_out" one (0x66) when the model is a building's. True when meshes were
// found.
bool collectMeshes(float radius, engine::SceneNode* model);

} // namespace building_cutter
} // namespace ma::game
