// Unit G20 without data: the iteration lists, the window definition, the
// spawner's timing and messages, the collapse's defaults, the building's
// constructor, holes and properties, the cutter's state and geometry helpers,
// the target ray filter.
#include "core/Pending.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/core/Memory.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeMsg.h"
#include "engine/scene/SceneNode.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/mission/triggers/MAMsg.h"
#include "game/structures/BuildingDamage.h"
#include "game/structures/BuildingHoleCutter.h"
#include "game/structures/BuildingMeshCut.h"
#include "game/structures/DecalNode.h"
#include "game/structures/IterationLists.h"
#include "game/structures/MABuilding.h"
#include "game/structures/MABuildingDestroyed.h"
#include "game/structures/MASpawner.h"
#include "game/structures/MAWindow.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

#include <cmath>
#include <memory>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::MoeEntity;
using moe::Variant;

namespace {

void setGameTime(double seconds) {
    engine::gameTimer().reset(seconds);
}

// A message of a given type between two entities (MoeMsg's base).
class TypedMsg final : public engine::MoeMsg {
public:
    TypedMsg(MoeEntity* receiver, MoeEntity* sender, std::int32_t type) : MoeMsg(sender, receiver) {
        setType(type);
    }
    void post() override {}
};

} // namespace

// MA 0x00116c70, 0x00116da0, 0x00116f10 and their slots 4 and 20: the three
// markers; only MANoIteration stops the Update pass at its children.
TEST(Structures, IterationListsAreMarkers) {
    game::registerAll();
    const MANoIteration none;
    const MAModifierHolder holder;
    const MASeldomIterate seldom;
    EXPECT_FALSE(none.updatesChildren());
    EXPECT_TRUE(holder.updatesChildren());
    EXPECT_TRUE(seldom.updatesChildren());
    EXPECT_STREQ(none.typeName(), "No Iteration List");
    EXPECT_STREQ(holder.typeName(), "MAModifierHolder");
    EXPECT_STREQ(seldom.typeName(), "Seldom Iterate List");
    EXPECT_TRUE(none.isExactly(classId("MANoIteration")));
    EXPECT_TRUE(holder.isExactly(classId("MAModifierHolder")));
    EXPECT_TRUE(seldom.isExactly(classId("MASeldomIterate")));
    // The factories are the unit's.
    for (const char* name : {"MANoIteration", "MAModifierHolder", "MASeldomIterate", "MAWindow", "MASpawner",
                             "MABuilding", "MABuildingDestroyed"}) {
        engine::MoeFactory factory = engine::registry().moeFactory(classId(name));
        ASSERT_NE(factory, nullptr) << name;
        std::unique_ptr<MoeEntity> e = factory();
        ASSERT_NE(e, nullptr) << name;
        EXPECT_TRUE(e->isExactly(classId(name))) << name;
    }
}

// MA 0x00123660, 0x00123790, 0x001235f0: the two strings, "" by default; a
// copy takes them only without keepIdentity.
TEST(Structures, WindowPropertiesAndCopy) {
    game::registerAll();
    MAWindow window;
    moe::PropertyBag bag;
    bag.set("WindowDefine", Variant::makeString("glass"));
    bag.set("MeshName", Variant::makeString("win.mesh"));
    EXPECT_TRUE(window.loadProperties(bag));
    EXPECT_EQ(window.windowDefine(), "glass");
    EXPECT_EQ(window.meshName(), "win.mesh");
    moe::PropertyBag saved;
    EXPECT_TRUE(window.saveProperties(saved));
    EXPECT_EQ(saved.get("MeshName", Variant::makeString("")).asString(), "win.mesh");
    MAWindow copy;
    copy.copyFrom(window, true);
    EXPECT_TRUE(copy.meshName().empty());
    copy.copyFrom(window, false);
    EXPECT_EQ(copy.windowDefine(), "glass");
    EXPECT_STREQ(window.typeName(), "Window Definition");
    // A window without a mesh name activates without the renderer.
    MAWindow plain;
    EXPECT_TRUE(plain.activate());
}

// MA 0x00119610, 0x0011a580, 0x00119a10: the spawner's keys and defaults.
TEST(Structures, SpawnerProperties) {
    game::registerAll();
    MASpawner spawner;
    EXPECT_TRUE(spawner.enabled());
    EXPECT_FALSE(spawner.updatesChildren());
    EXPECT_TRUE(spawner.hasFlag(engine::moe_flag::Group));
    moe::PropertyBag bag;
    bag.set("MaxSpawners", Variant::makeUInt32(3));
    bag.set("SpawnRate", Variant::makeFloat(2.5f));
    bag.set("SpawnDelay", Variant::makeFloat(1.25f));
    bag.set("Heading", Variant::makeFloat(90.0f));
    bag.set("IsAnimated", Variant::makeInt32(1));
    bag.set("AnimTime", Variant::makeFloat(4.0f));
    bag.set("MaxActiveSpawners", Variant::makeUInt32(2));
    bag.set("TriggerEnableID", Variant::makeUInt32(0x1234));
    EXPECT_TRUE(spawner.loadProperties(bag));
    EXPECT_EQ(spawner.maxSpawners(), 3u);
    EXPECT_EQ(spawner.spawnRate(), 2.5f);
    EXPECT_EQ(spawner.spawnDelay(), 1.25f);
    EXPECT_EQ(spawner.heading(), 90.0f);
    EXPECT_TRUE(spawner.isAnimated());
    EXPECT_FALSE(spawner.isGameCritical()); // absent: 0
    EXPECT_EQ(spawner.animTime(), 4.0f);
    EXPECT_EQ(spawner.maxActiveSpawners(), 2u);
    EXPECT_EQ(spawner.triggerEnableId(), 0x1234u);
    moe::PropertyBag saved;
    EXPECT_TRUE(spawner.saveProperties(saved));
    EXPECT_EQ(saved.get("SpawnRate", Variant::makeFloat(0.0f)).asFloat(), 2.5f);
    EXPECT_EQ(saved.get("IsAnimated", Variant::makeInt32(0)).asInt32(), 1);
    // CopyFrom copies all but IsGameCritical, and only without keepIdentity.
    MASpawner copy;
    copy.copyFrom(spawner, false);
    EXPECT_EQ(copy.maxSpawners(), 3u);
    EXPECT_EQ(copy.triggerEnableId(), 0x1234u);
}

// MA 0x00119280 SetEnabled and MA 0x001195a0 (the receiver): on (when off)
// with the first spawn SpawnDelay from now; a trigger message does the same;
// a destroyed unit frees its place and, at the limit, delays the next one.
TEST(Structures, SpawnerTimingAndMessages) {
    game::registerAll();
    engine::MoeEntityLibrary lib;
    std::unique_ptr<MoeEntity> made = engine::registry().moeFactory(classId("MASpawner"))();
    auto* spawner = static_cast<MASpawner*>(made.get());
    moe::PropertyBag bag;
    bag.set("SpawnRate", Variant::makeFloat(3.0f));
    bag.set("SpawnDelay", Variant::makeFloat(1.5f));
    bag.set("MaxActiveSpawners", Variant::makeUInt32(1));
    spawner->loadProperties(bag);
    setGameTime(10.0);
    spawner->setEnabled(true); // already on: nothing changes
    EXPECT_EQ(spawner->nextSpawnTime(), 0.0f);
    spawner->setEnabled(false);
    EXPECT_FALSE(spawner->enabled());
    spawner->setEnabled(true);
    EXPECT_TRUE(spawner->enabled());
    EXPECT_EQ(spawner->nextSpawnTime(), static_cast<float>(10.0 + 1.5f));

    spawner->setEnabled(false);
    TypedMsg trigger(spawner, spawner, 0x6a);
    spawner->handleMessage(trigger);
    EXPECT_TRUE(spawner->enabled());
    EXPECT_EQ(spawner->nextSpawnTime(), static_cast<float>(10.0 + 1.5f));

    // With nothing alive the limit is not met and the count wraps (unsigned);
    // then it is, and the next spawn waits SpawnRate.
    TypedMsg destroyed(spawner, spawner, 0x66);
    spawner->handleMessage(destroyed);
    EXPECT_EQ(spawner->activeCount(), 0xffffffffu);
    EXPECT_EQ(spawner->nextSpawnTime(), static_cast<float>(10.0 + 1.5f));
    spawner->handleMessage(destroyed);
    EXPECT_EQ(spawner->activeCount(), 0xfffffffeu);
    EXPECT_EQ(spawner->nextSpawnTime(), static_cast<float>(10.0 + 3.0f));
    setGameTime(0.0);
}

// MA 0x001198e0: without either limit MaxSpawners becomes 10; the next spawn
// is SpawnDelay itself; the corporal children are the units.
TEST(Structures, SpawnerActivateDefaults) {
    game::registerAll();
    engine::MoeEntityLibrary lib;
    MoeEntity* spawner = lib.createEntity(classId("MASpawner"));
    ASSERT_NE(spawner, nullptr);
    auto* s = static_cast<MASpawner*>(spawner);
    moe::PropertyBag bag;
    bag.set("SpawnDelay", Variant::makeFloat(7.0f));
    s->loadProperties(bag);
    MoeEntity* unit = lib.createEntity(classId("MACorporal"));
    MoeEntity* other = lib.createEntity(classId("MoeEntity"));
    unit->attachTo(spawner, true);
    other->attachTo(spawner, true);
    EXPECT_TRUE(s->activate());
    EXPECT_EQ(s->maxSpawners(), 10u);
    EXPECT_EQ(s->nextSpawnTime(), 7.0f);
    ASSERT_EQ(s->units().size(), 1u);
    EXPECT_EQ(s->units()[0], unit->uid());
    EXPECT_TRUE(s->spawnPoints().empty());
    EXPECT_TRUE(s->isValidParent(lib.createEntity(classId("MACorporal"))));
    EXPECT_FALSE(s->isValidParent(other));
}

// MA 0x00126fd0, 0x001278c0, 0x00126f70, 0x00126f50: the collapse's
// defaults, keys, copy and impact direction.
TEST(Structures, BuildingDestroyedDefaultsAndProperties) {
    game::registerAll();
    MABuildingDestroyed d;
    EXPECT_EQ(d.damageDuration(), 5000u);
    EXPECT_EQ(d.damageRate(), 500.0f);
    EXPECT_FALSE(d.indestructible());
    EXPECT_EQ(d.corporalFlags() & corporal_flag::Flag4, 0u);
    EXPECT_STREQ(d.typeName(), "Building (Destroyed)");
    moe::PropertyBag bag;
    bag.set("DamageRate", Variant::makeFloat(250.0f));
    bag.set("DamageDuration", Variant::makeUInt32(3000));
    EXPECT_TRUE(d.loadProperties(bag));
    EXPECT_EQ(d.damageRate(), 250.0f);
    EXPECT_EQ(d.damageDuration(), 3000u);
    MABuildingDestroyed copy;
    copy.copyFrom(d, true); // whatever keepIdentity says
    EXPECT_EQ(copy.damageRate(), 250.0f);
    EXPECT_EQ(copy.damageDuration(), 3000u);
    copy.setImpactDir(Vec3{0.0f, 0.0f, 1.0f});
    EXPECT_EQ(copy.impactDir().z, 1.0f);
}

// MA 0x00117e80, 0x00118bc0, 0x001171e0: the building's constructor, keys
// and copy.
TEST(Structures, BuildingConstructorAndProperties) {
    game::registerAll();
    MABuilding b;
    namespace cf = corporal_flag;
    EXPECT_EQ(b.shadowCasterType(), 1);
    EXPECT_EQ(b.corporalFlags() & 0x4004u, 0u);
    EXPECT_NE(b.corporalFlags() & cf::TransparentBlockingCamera, 0u);
    EXPECT_TRUE(b.isCollidable());
    EXPECT_TRUE(b.hasFlag(engine::moe_flag::Group));
    EXPECT_EQ(b.holeNormal().x, 0.01f);
    EXPECT_EQ(b.unknown254(), 1.0f);
    EXPECT_EQ(b.windowCutParams().value18, 20.0f);
    EXPECT_EQ(b.windowCutParams().value20, 50);
    EXPECT_STREQ(b.typeName(), "Building");
    moe::PropertyBag bag;
    bag.set("DestroyedBuilding", Variant::makeUInt32(0x77));
    bag.set("MinDamThres", Variant::makeUInt32(40));
    EXPECT_TRUE(b.loadProperties(bag));
    EXPECT_EQ(b.destroyedTemplate(), 0x77u);
    EXPECT_EQ(b.damageThreshold(), 40u);
    MABuilding copy;
    copy.copyFrom(b, true);
    EXPECT_EQ(copy.destroyedTemplate(), 0x77u);
    EXPECT_EQ(copy.damageThreshold(), 40u);
}

// MA 0x00117380: with free memory short the cut answers true without
// cutting; MA 0x001175d0 with no hole is false.
TEST(Structures, BuildingCutHoleNeedsMemory) {
    game::registerAll();
    MABuilding b;
    const auto saved = engine::mem::memoryStatus();
    auto low = saved;
    low.availablePhysical = 0x1f3fff;
    engine::mem::setMemoryStatus(low);
    engine::mem::newFrame();
    EXPECT_TRUE(b.cutHole(nullptr, BuildingHole{}));
    engine::mem::setMemoryStatus(saved);
    engine::mem::newFrame();
    EXPECT_FALSE(b.cutHole(nullptr, BuildingHole{})); // OpenMA: no model, no cut
    EXPECT_FALSE(b.isNearLastHole(BuildingHole{}));
    EXPECT_FALSE(b.isNearHoleSmoke(Vec3{}));
}

// MA 0x0018d9a0 / 0x0018d940: Begin records its arguments and End clears
// the step state.
TEST(Structures, CutterBeginEnd) {
    engine::SceneNode model;
    const Vec3 centre{1.0f, 2.0f, 3.0f};
    EXPECT_TRUE(building_cutter::begin(nullptr, centre, &model, nullptr, nullptr, true));
    const building_cutter::State& s = building_cutter::state();
    EXPECT_EQ(s.model, &model);
    EXPECT_EQ(s.centre.y, 2.0f);
    EXPECT_TRUE(s.building);
    // A model with no Object3D below collects nothing: no cutter, no cut.
    EXPECT_FALSE(building_cutter::cut(&model, 5.0f, centre));
    EXPECT_TRUE(building_cutter::end());
    EXPECT_EQ(s.steps, 0);
    EXPECT_FALSE(s.collected);
}

// MA 0x001a2e00: (base + s A) + t B, each operation in float.
TEST(Structures, EvalBasisIsFloatArithmetic) {
    alignas(16) float base[12];
    alignas(16) float sRows[12];
    alignas(16) float tRows[12];
    alignas(16) float out[12];
    for (int j = 0; j < 12; ++j) {
        base[j] = 0.1f * static_cast<float>(j + 1);
        sRows[j] = 1.0f / static_cast<float>(j + 3);
        tRows[j] = -0.3f * static_cast<float>(j);
    }
    const float st[2] = {0.7f, 0.2f};
    building_damage::evalBasis3x4(st, base, tRows, sRows, out);
    for (int j = 0; j < 12; ++j) {
        const float sPart = st[0] * sRows[j];
        const float withS = base[j] + sPart;
        const float tPart = st[1] * tRows[j];
        EXPECT_EQ(out[j], withS + tPart) << j;
    }
}

// MA 0x001a8b00, 0x001a8c00, 0x001a3130, 0x001a2d90: the vertex helpers.
TEST(Structures, CutVertexHelpers) {
    CutVertex a;
    a.position = Vec3{0.0f, 0.0f, 0.0f};
    a.uv0 = Vec2{0.0f, 1.0f};
    CutVertex b;
    b.position = Vec3{2.0f, 4.0f, 6.0f};
    b.uv0 = Vec2{1.0f, 0.0f};
    CutVertex m;
    building_damage::midpoint(a, b, m);
    EXPECT_EQ(m.position.y, 2.0f);
    EXPECT_EQ(m.uv0.x, 0.5f);
    CutVertex l;
    building_damage::lerp(a, b, 0.25f, l);
    EXPECT_EQ(l.position.z, 1.5f);
    CutVertex d;
    EXPECT_TRUE(vertexDifference(b, a, d, 0x1002));
    EXPECT_EQ(d.position.x, 2.0f);
    EXPECT_EQ(d.uv0.y, -1.0f);
    // Position, normal, one texture coordinate pair.
    const float memory[8] = {1, 2, 3, 0, 1, 0, 0.25f, 0.75f};
    const CutVertex v = unpackVertex(reinterpret_cast<const std::uint8_t*>(memory), 0x1002);
    EXPECT_EQ(v.position.z, 3.0f);
    EXPECT_EQ(v.normal.y, 1.0f);
    EXPECT_EQ(v.uv0.y, 0.75f);
}

// MA 0x001a8d70, 0x001a9270, 0x001a9570: a well-shaped triangle far from the
// hole is emitted as it is; one around the hole's centre is split in four
// until small.
TEST(Structures, SubdividerSplitsNearTheHole) {
    std::vector<CutVertex> vertices(3);
    vertices[0].position = Vec3{0.0f, 0.0f, 0.0f};
    vertices[1].position = Vec3{8.0f, 0.0f, 0.0f};
    vertices[2].position = Vec3{4.0f, 6.0f, 0.0f};
    std::vector<std::uint16_t> indices;
    building_damage::Subdivider sub;
    sub.setLists(&vertices, &indices);
    sub.minArea = 6.0f;
    sub.radiusSq = 4.0f;
    sub.scale = Vec3{1.0f, 1.0f, 1.0f};
    EXPECT_EQ(sub.shape(0, 1, 2), 0);
    const float area =
        static_cast<float>(sub.area(vertices[0].position, vertices[1].position, vertices[2].position));
    // FastLength3 of the cross product (0, 0, 48): 48 * 0.9398, halved.
    EXPECT_NEAR(area, 22.5552f, 1e-4f);

    sub.centre = Vec3{100.0f, 0.0f, 0.0f};
    sub.split(0, 1, 2, area);
    EXPECT_EQ(indices.size(), 3u);
    EXPECT_EQ(vertices.size(), 3u);

    indices.clear();
    sub.centre = Vec3{4.0f, 2.0f, 0.0f};
    sub.split(0, 1, 2, area);
    EXPECT_GT(vertices.size(), 3u);
    EXPECT_EQ(indices.size() % 3, 0u);
    EXPECT_GT(indices.size(), 3u);
    for (const std::uint16_t i : indices)
        EXPECT_LT(i, vertices.size());
}

// MA 0x001a8c00 (read in assembly): the position is weighted by 1 - t as the
// x87 stack keeps it, the normal and texture coordinates by its stored float.
// With t = 0.1f the two differ: 0.9 * 3 rounds to 2.7f, float(0.9) * 3 to
// the float below it.
TEST(Structures, LerpWeightsThePositionUnrounded) {
    CutVertex a;
    a.position = Vec3{3.0f, 0.0f, 0.0f};
    a.normal = Vec3{3.0f, 0.0f, 0.0f};
    CutVertex b;
    CutVertex l;
    building_damage::lerp(a, b, 0.1f, l);
    EXPECT_EQ(l.position.x, 2.7f);
    EXPECT_EQ(l.normal.x, std::nextafter(2.7f, 0.0f));
}

// MA 0x001a9570 (read in assembly): only an area below minArea (ordered) is
// emitted at once, so a NaN area goes on to the distance test and, near the
// hole, to the shape: this sliver (middle edge 10 times the shortest) is
// split at two midpoints into three triangles small enough to be emitted.
TEST(Structures, SubdividerSplitsANaNArea) {
    std::vector<CutVertex> vertices(3);
    vertices[0].position = Vec3{0.0f, 0.0f, 0.0f};
    vertices[1].position = Vec3{10.0f, 0.0f, 0.0f};
    vertices[2].position = Vec3{10.0f, 1.0f, 0.0f};
    std::vector<std::uint16_t> indices;
    building_damage::Subdivider sub;
    sub.setLists(&vertices, &indices);
    sub.minArea = 6.0f;
    sub.radiusSq = 4.0f;
    sub.scale = Vec3{1.0f, 1.0f, 1.0f};
    sub.centre = Vec3{9.0f, 0.5f, 0.0f};
    EXPECT_EQ(sub.shape(0, 1, 2), 1);
    sub.split(0, 1, 2, std::nanf(""));
    EXPECT_EQ(vertices.size(), 5u);
    EXPECT_EQ(indices.size(), 9u);
}

// MA 0x001a8990: the terrain and collidable corporals other than the
// shooter, plain corporals and buildings; movers but not projectiles.
TEST(Structures, TargetRayFilter) {
    game::registerAll();
    engine::MoeEntityLibrary lib;
    MoeEntity* building = lib.createEntity(classId("MABuilding"));
    MoeEntity* shooter = lib.createEntity(classId("MACorporal"));
    MoeEntity* other = lib.createEntity(classId("MACorporal"));
    other->setCollidable(true);
    shooter->setCollidable(true);
    TargetRayFilter filter(shooter);
    engine::SceneNode node;
    EXPECT_FALSE(filter.accept(&node)); // no owner
    node.setOwner(building);
    EXPECT_TRUE(filter.accept(&node));
    node.setOwner(other);
    EXPECT_TRUE(filter.accept(&node));
    node.setOwner(shooter);
    EXPECT_FALSE(filter.accept(&node));
    other->setCollidable(false);
    node.setOwner(other);
    EXPECT_FALSE(filter.accept(&node));
}
