// Unit G27's entities without game data (docs/parity/G27-mission.md): the
// constructors' values, the properties (load, save, defaults), parents,
// validation, the activation lists, the resource zones' hand-outs, the marker
// list, the art test marker and the resource cache's sub-objects. Each test
// names the original function whose rule it checks.
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoeSubObject.h"
#include "game/entity/MADummyObj.h"
#include "game/mission/ArtTestEntity.h"
#include "game/mission/MAGroup.h"
#include "game/mission/MALevelChange.h"
#include "game/mission/MALevelStart.h"
#include "game/mission/MAObjectiveType.h"
#include "game/mission/MAResourceUpdate.h"
#include "game/mission/MARoot.h"
#include "game/mission/MATemplate.h"
#include "game/mission/MarkerInfo.h"
#include "game/mission/MissionState.h"
#include "game/mission/ResourceCache.h"
#include "game/world/WorldTestSupport.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

#include <string>
#include <string_view>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::MoeEntity;
using engine::MoeEntityLibrary;
using moe::Variant;

namespace {

class MissionEntities : public game::test::WorldTest {
protected:
    void SetUp() override {
        WorldTest::SetUp();
        MissionState::get().reset();
    }
    void TearDown() override {
        MissionState::get().reset();
        WorldTest::TearDown();
    }

    // An entity of the class made by the library (its factory), with a UID.
    template <class T>
    T* make(std::string_view className, MoeEntity* parent = nullptr) {
        MoeEntity* e = m_lib.createEntity(classId(className));
        e->setUid(m_lib.allocateUid());
        m_lib.registerUid(*e);
        if (parent != nullptr)
            e->attachTo(parent, true);
        EXPECT_TRUE(e->isExactly(classId(className))) << className;
        return static_cast<T*>(e);
    }

    static void setGameMs(std::uint32_t ms) {
        engine::gameTimer().reset((static_cast<double>(ms) + 0.5) / 1000.0);
        ASSERT_EQ(engine::gameTimer().gameTimeMs(), ms);
    }

    MoeEntityLibrary m_lib;
};

} // namespace

// MA 0x000fe5c0 MARoot::MARoot, 0x000fdea0, 0x0021cca0
TEST_F(MissionEntities, RootConstructor) {
    MARoot r;
    EXPECT_TRUE(r.allowedMechs().empty());
    EXPECT_EQ(r.briefingText(), 0xffffffffu);
    EXPECT_EQ(r.titleText(), 0xffffffffu);
    EXPECT_EQ(r.missionNumber(), 0u);
    EXPECT_EQ(r.feObjectiveCount(), 1u);
    EXPECT_EQ(r.missionType(), 0);
    EXPECT_EQ(r.musicType(), 0);
    EXPECT_EQ(r.flags(), ((engine::moe_flag::ConstructorDefault & ~ma_flag::Flag400) & 0xfffffb5fu) | 0x100u);
    EXPECT_STREQ(r.typeName(), "Root");
    MAGroup g;
    EXPECT_FALSE(r.isValidParent(&g));
    EXPECT_EQ(r.classInfo()->name, "MARoot");
}

// MA 0x001007c0 MARoot::LoadProperties: the header keys into the root, the
// variables and objectives into the mission state.
TEST_F(MissionEntities, RootLoadsTheHeaderAndTheMissionState) {
    moe::PropertyBag bag;
    bag.set("MissionNumber", Variant::makeUInt32(7));
    bag.set("NumberFEMissionObjectives", Variant::makeUInt32(3));
    bag.set("MissionImage", Variant::makeString("\\Sprites\\image.tif"));
    bag.set("MissionType", Variant::makeInt32(2));
    bag.set("BriefingSound", Variant::makeString("legacy"));
    bag.set("BriefingSound1", Variant::makeString("task1"));
    bag.set("BriefingText", Variant::makeUInt32(0x7000));
    bag.set("AllowableMechs", Variant::makeInt32(3));
    bag.set("am0", Variant::makeUInt32(0x100));
    bag.set("am1", Variant::makeUInt32(0)); // skipped
    bag.set("am2", Variant::makeUInt32(0x102));
    bag.set("NumMissionFlags", Variant::makeInt32(2));
    bag.set("mf0", Variant::makeUInt32(0));
    bag.set("mf1", Variant::makeUInt32(5));
    bag.set("mfname1", Variant::makeString("Gate open"));
    bag.set("NumObjectiveItems", Variant::makeInt32(1));
    bag.set("ObjectiveEditorName0", Variant::makeString("Destroy"));
    bag.set("ObjectiveEnabledBool0", Variant::makeBool(true));
    bag.set("ObjectiveItemText0", Variant::makeUInt32(0x7100));
    bag.set("NumObjectiveVars0", Variant::makeInt32(2));
    bag.set("ob0var0", Variant::makeInt32(1));
    bag.set("ob0var1", Variant::makeInt32(4));
    bag.set("NumObjectiveObjects0", Variant::makeInt32(3));
    bag.set("ob0obj0", Variant::makeInt32(0x300));
    bag.set("ob0obj1", Variant::makeInt32(-1)); // skipped
    bag.set("ob0obj2", Variant::makeInt32(0x302));

    MARoot r;
    ASSERT_TRUE(r.loadProperties(bag));
    EXPECT_EQ(r.missionNumber(), 7u);
    EXPECT_EQ(r.feObjectiveCount(), 3u);
    EXPECT_EQ(r.missionImage(), "\\Sprites\\image.tif");
    EXPECT_EQ(r.missionType(), 2);
    EXPECT_EQ(r.briefingSound(0), "legacy");
    EXPECT_EQ(r.briefingSound(1), "task1");
    EXPECT_EQ(r.briefingText(), 0x7000u);
    EXPECT_EQ(r.titleText(), 0xffffffffu) << "missing keys keep the current value";
    EXPECT_EQ(r.allowedMechs(), (std::vector<std::uint32_t>{0x100, 0x102}));

    const MissionState& s = MissionState::get();
    EXPECT_EQ(s.variable(0), 0);
    EXPECT_EQ(s.variable(1), 1);
    EXPECT_EQ(s.variable(2), 1) << "beyond NumMissionFlags: Reset's value";
    EXPECT_EQ(s.variableName(1), "Gate open");
    EXPECT_EQ(s.variableName(0), "Variable 0");
    const MissionObjective& o = s.objective(0);
    EXPECT_EQ(o.editorName, "Destroy");
    EXPECT_TRUE(o.enabled);
    EXPECT_EQ(o.textId, 0x7100u);
    EXPECT_EQ(o.variables[0], 1);
    EXPECT_EQ(o.variables[1], 4);
    EXPECT_EQ(o.variables[2], -1);
    EXPECT_EQ(o.objects, (std::vector<std::uint32_t>{0x300, 0x302}));
    EXPECT_EQ(s.objective(1).editorName, "Objective 1");

    // A missing ObjectiveEnabledBool disables the objective.
    moe::PropertyBag again;
    again.set("NumObjectiveItems", Variant::makeInt32(1));
    ASSERT_TRUE(r.loadProperties(again));
    EXPECT_FALSE(s.objective(0).enabled);
    EXPECT_TRUE(s.objective(0).objects.empty());
}

// MA 0x000fedd0 MARoot::SaveProperties: the header keys, thirty variables,
// ten objectives whose object lists come from the library's MAObjectiveType
// entities (MA 0x000fe510); a save then loads back to the same root.
TEST_F(MissionEntities, RootSavesWhatItLoads) {
    MARoot* root = make<MARoot>("MARoot");
    m_lib.setRoot(root);
    MAGroup* group = make<MAGroup>("MAGroup", root);
    MAObjectiveType* tag = make<MAObjectiveType>("MAObjectiveType", group);
    tag->setObjectiveNumber(2);
    MAObjectiveType* outOfRange = make<MAObjectiveType>("MAObjectiveType", root);
    outOfRange->setObjectiveNumber(10);

    moe::PropertyBag in;
    in.set("MissionNumber", Variant::makeUInt32(12));
    in.set("AllowableMechs", Variant::makeInt32(1));
    in.set("am0", Variant::makeUInt32(0x111));
    ASSERT_TRUE(root->loadProperties(in));
    MissionState::get().objective(2).objects = {0x999};

    moe::PropertyBag out;
    ASSERT_TRUE(root->saveProperties(out));
    EXPECT_EQ(out.get("MissionNumber", Variant()).asUInt32(), 12u);
    EXPECT_EQ(out.get("AllowableMechs", Variant()).asInt32(), 1);
    EXPECT_EQ(out.get("am0", Variant()).asUInt32(), 0x111u);
    EXPECT_EQ(out.get("NumMissionFlags", Variant()).asInt32(), 30);
    EXPECT_EQ(out.get("mfname29", Variant()).asString(), "Variable 29");
    EXPECT_EQ(out.get("NumObjectiveItems", Variant()).asInt32(), 10);
    EXPECT_EQ(out.get("NumObjectiveVars9", Variant()).asInt32(), 10);
    EXPECT_EQ(out.get("ob9var9", Variant()).asInt32(), -1);
    EXPECT_EQ(out.get("ObjectiveEnabledBool0", Variant()).type(), moe::VariantType::Bool);
    // The objects were rebuilt: the tag's parent, not 0x999.
    EXPECT_EQ(out.get("NumObjectiveObjects2", Variant()).asInt32(), 1);
    EXPECT_EQ(out.get("ob2obj0", Variant()).asUInt32(), group->uid());
    EXPECT_EQ(out.get("NumObjectiveObjects0", Variant()).asInt32(), 0);
    EXPECT_EQ(out.get("MACurHitPoints", Variant()).asInt32(), 1) << "then MAEntity's keys";

    MARoot copy;
    ASSERT_TRUE(copy.loadProperties(out));
    EXPECT_EQ(copy.missionNumber(), 12u);
    EXPECT_EQ(copy.allowedMechs(), root->allowedMechs());
    EXPECT_EQ(MissionState::get().objective(2).objects, (std::vector<std::uint32_t>{group->uid()}));
}

// MA 0x000febe0 MARoot::CopyFrom: the header unless keepIdentity.
TEST_F(MissionEntities, RootCopiesItsHeader) {
    moe::PropertyBag bag;
    bag.set("MissionNumber", Variant::makeUInt32(4));
    bag.set("MissionMapImage", Variant::makeString("map.tif"));
    MARoot src;
    ASSERT_TRUE(src.loadProperties(bag));
    MARoot a;
    a.copyFrom(src, true);
    EXPECT_EQ(a.missionNumber(), 0u);
    MARoot b;
    b.copyFrom(src, false);
    EXPECT_EQ(b.missionNumber(), 4u);
    EXPECT_EQ(b.mapImage(), "map.tif");
    const MissionHeader h = MARoot::headerOf(&b);
    EXPECT_EQ(h.missionNumber, 4u);
    EXPECT_EQ(h.mapImage, "map.tif");
    MAGroup notRoot;
    EXPECT_EQ(MARoot::headerOf(&notRoot).missionNumber, 0u);
}

// MA 0x000fe6f0 (named maybe_MARoot::PostLoad): the root must be the root, the
// only one, and the library must hold a player.
TEST_F(MissionEntities, RootValidation) {
    MARoot* root = make<MARoot>("MARoot");
    m_lib.setRoot(root);
    std::string error;
    EXPECT_FALSE(root->validate(nullptr, error));
    EXPECT_EQ(error, "There are no players in this database!  There should be at least one.");

    MAGroup* group = make<MAGroup>("MAGroup", root);
    MARoot* second = make<MARoot>("MARoot", group);
    error.clear();
    EXPECT_FALSE(second->validate(nullptr, error));
    EXPECT_EQ(error, "MARoot can only be the root node");
    error.clear();
    EXPECT_FALSE(root->validate(nullptr, error));
    EXPECT_EQ(error, "Only one MARoot can exist in the database");
}

// MA 0x001222a0, 0x00122290, 0x001222f0 MAGroup::IsValidParent
TEST_F(MissionEntities, GroupParents) {
    MAGroup* group = make<MAGroup>("MAGroup");
    EXPECT_TRUE(group->hasFlag(engine::moe_flag::Group));
    EXPECT_FALSE(group->hasFlag(engine::moe_flag::Templated));
    EXPECT_STREQ(group->typeName(), "Entity Group");
    MARoot* root = make<MARoot>("MARoot");
    MADummyObj* dummy = make<MADummyObj>("MADummyObj");
    EXPECT_FALSE(group->isValidParent(nullptr));
    EXPECT_TRUE(group->isValidParent(root));
    EXPECT_FALSE(group->isValidParent(dummy)) << "an empty group goes under a root, group or terrain";
    make<MADummyObj>("MADummyObj", group);
    EXPECT_TRUE(group->isValidParent(dummy)) << "a group with children goes anywhere";
}

// MA 0x00177b20, 0x00177ed0, 0x00177e70, 0x00177d00: the active tags are
// listed by UID; the count per nation reads the level's library.
TEST_F(MissionEntities, ObjectiveTypesListThemselves) {
    MAObjectiveType::activeList().clear();
    MAObjectiveType* a = make<MAObjectiveType>("MAObjectiveType");
    MAObjectiveType* b = make<MAObjectiveType>("MAObjectiveType");
    EXPECT_EQ(a->flags() & 0x508u, 0x108u);
    EXPECT_STREQ(a->typeName(), "Objective Type");
    a->setNation(3);
    b->setNation(4);
    EXPECT_EQ(MAObjectiveType::countForNation(3), 0) << "no level library";
    World::get().setLevelLibrary(&m_lib);
    ASSERT_TRUE(a->activate());
    ASSERT_TRUE(b->activate());
    EXPECT_EQ(MAObjectiveType::activeList(), (std::vector<std::uint32_t>{a->uid(), b->uid()}));
    EXPECT_EQ(MAObjectiveType::countForNation(3), 1);
    EXPECT_EQ(MAObjectiveType::countForNation(5), 0);
    a->onRemove();
    EXPECT_EQ(MAObjectiveType::activeList(), (std::vector<std::uint32_t>{b->uid()}));
    EXPECT_EQ(MAObjectiveType::countForNation(3), 0);
    World::get().setLevelLibrary(nullptr);
    MAObjectiveType::activeList().clear();

    MAGroup* group = make<MAGroup>("MAGroup");
    MARoot* root = make<MARoot>("MARoot");
    EXPECT_TRUE(a->isValidParent(group));
    EXPECT_FALSE(a->isValidParent(root));

    moe::PropertyBag bag;
    bag.set("ObjectiveType", Variant::makeInt32(2));
    bag.set("ObjectiveNumber", Variant::makeInt32(5));
    ASSERT_TRUE(a->loadProperties(bag));
    EXPECT_EQ(a->objectiveType(), 2);
    EXPECT_EQ(a->objectiveNumber(), 5);
    b->copyFrom(*a, true);
    EXPECT_EQ(b->objectiveNumber(), 5) << "copied whatever keepIdentity says";
}

// MA 0x00178460 MAResourceUpdate::MAResourceUpdate and 0x001795e0
// LoadProperties.
TEST_F(MissionEntities, ResourceZoneDefaultsAndKeys) {
    MAResourceUpdate z;
    EXPECT_EQ(z.resourceType(), 0);
    EXPECT_TRUE(z.movementStop());
    EXPECT_FALSE(z.weaponStop());
    EXPECT_EQ(z.rate(), 10);
    EXPECT_EQ(z.maxResources(), 0u);
    EXPECT_EQ(z.maxUsage(), 1000u);
    EXPECT_EQ(z.radius(), 3.0f);
    EXPECT_STREQ(z.typeName(), "Resource Update Modifier");

    moe::PropertyBag bag;
    bag.set("ResourceType", Variant::makeInt32(2));
    bag.set("MovementStop", Variant::makeInt32(0));
    bag.set("ResourceRate2", Variant::makeInt32(-25));
    bag.set("MaxResources", Variant::makeUInt32(100));
    bag.set("ResourceRadius", Variant::makeFloat(12.5f));
    bag.set("CurrentResources", Variant::makeInt32(60));
    bag.set("ResourcesSupportCollision", Variant::makeBool(true));
    ASSERT_TRUE(z.loadProperties(bag));
    EXPECT_EQ(z.resourceType(), 2);
    EXPECT_FALSE(z.movementStop());
    EXPECT_EQ(z.rate(), -25);
    EXPECT_EQ(z.maxResources(), 100u);
    EXPECT_EQ(z.radius(), 12.5f);
    EXPECT_EQ(z.currentResources(), 60);
    EXPECT_TRUE(z.supportsCollision());

    moe::PropertyBag out;
    ASSERT_TRUE(z.saveProperties(out));
    MAResourceUpdate back;
    ASSERT_TRUE(back.loadProperties(out));
    EXPECT_EQ(back.rate(), -25);
    EXPECT_EQ(back.radius(), 12.5f);
    EXPECT_TRUE(back.supportsCollision());
}

// MA 0x00178f30 Activate, 0x001789d0 Enter, 0x00178a50 Inside, 0x00178980
// Update, 0x001782e0 Leave, 0x00178d40 Deactivate: the pool, the 250 ms
// hand-outs and the refills (the occupant is no mech, so nothing reaches
// it).
TEST_F(MissionEntities, ResourceZoneHandsOutItsPool) {
    MAResourceUpdate::activeList().clear();
    moe::PropertyBag bag;
    bag.set("MaxResources", Variant::makeUInt32(100));
    bag.set("MaxUsage", Variant::makeUInt32(50));
    bag.set("UsageWait", Variant::makeUInt32(1000));
    bag.set("CurrentResources", Variant::makeInt32(15));
    bag.set("ResourceRate2", Variant::makeInt32(-10));
    MAResourceUpdate* z = make<MAResourceUpdate>("MAResourceUpdate");
    ASSERT_TRUE(z->loadProperties(bag));
    setGameMs(1000);
    ASSERT_TRUE(z->activate());
    EXPECT_EQ(MAResourceUpdate::activeList(), (std::vector<MAResourceUpdate*>{z}));

    MADummyObj* user = make<MADummyObj>("MADummyObj");
    z->enter(user);
    EXPECT_EQ(z->occupants(), 1);
    EXPECT_EQ(z->available(), 15) << "the pool holds less than MaxUsage";
    EXPECT_FALSE(z->inside(user)) << "250 ms since activation have not passed";
    setGameMs(1250);
    EXPECT_TRUE(z->inside(user));
    EXPECT_EQ(z->available(), 5);
    EXPECT_EQ(z->currentResources(), 5);
    EXPECT_FALSE(z->inside(user));
    setGameMs(1500);
    EXPECT_TRUE(z->inside(user));
    EXPECT_EQ(z->available(), -5);
    EXPECT_EQ(z->currentResources(), 0) << "the pool is kept at 0";
    setGameMs(1750);
    EXPECT_TRUE(z->inside(user)) << "a negative amount is something available";
    EXPECT_EQ(z->available(), -15);
    setGameMs(1999);
    z->update(16);
    EXPECT_EQ(z->available(), -15) << "UsageWait has not passed since Enter";
    setGameMs(2000);
    z->update(16);
    EXPECT_EQ(z->available(), 0) << "refilled from the empty pool";
    setGameMs(2600);
    EXPECT_FALSE(z->inside(user)) << "nothing available";
    z->leave(user);
    EXPECT_EQ(z->occupants(), 0);
    z->onRemove();
    EXPECT_TRUE(MAResourceUpdate::activeList().empty());
}

// MA 0x00178c00: the zone's position is its parent's.
TEST_F(MissionEntities, ResourceZonePositionIsItsParents) {
    MADummyObj* pad = make<MADummyObj>("MADummyObj");
    pad->setPosition(Vec3{1.0f, 2.0f, 3.0f});
    MAResourceUpdate* z = make<MAResourceUpdate>("MAResourceUpdate", pad);
    const Vec3 p = z->position();
    EXPECT_EQ(p.x, 1.0f);
    EXPECT_EQ(p.y, 2.0f);
    EXPECT_EQ(p.z, 3.0f);
    EXPECT_TRUE(z->isValidParent(pad));
    MAResourceUpdate orphan;
    EXPECT_EQ(orphan.position().x, 0.0f);
}

// MA 0x0017a480, 0x0017a7c0, 0x0017a760, 0x0017aa50: start points.
TEST_F(MissionEntities, StartPointsListThemselvesInActivationOrder) {
    MALevelStart::spawnPoints().clear();
    MALevelStart* a = make<MALevelStart>("MALevelStart");
    MALevelStart* b = make<MALevelStart>("MALevelStart");
    EXPECT_EQ(a->randomDistance(), 25.0f);
    EXPECT_EQ(a->startOrientation(), 0.0f);
    EXPECT_EQ(a->teamIndex(), 0);
    EXPECT_EQ(a->byte80(), 0);
    EXPECT_EQ(a->flags() & 0x588u, 0x508u);
    EXPECT_STREQ(a->typeName(), "Level Start Point (Multiplayer)");

    moe::PropertyBag bag;
    bag.set("StartOrientation", Variant::makeFloat(1.5f));
    bag.set("RandomDistance", Variant::makeFloat(8.0f));
    bag.set("TeamIndex", Variant::makeInt32(2));
    bag.set("ObjPosition", Variant::makeVec3(Vec3{5.0f, 0.0f, -5.0f}));
    ASSERT_TRUE(b->loadProperties(bag));
    EXPECT_EQ(b->position().x, 5.0f);

    ASSERT_TRUE(b->activate());
    ASSERT_TRUE(a->activate());
    EXPECT_EQ(MALevelStart::spawnPoints(), (std::vector<std::uint32_t>{b->uid(), a->uid()}));
    EXPECT_EQ(MALevelStart::orientationOf(b), 1.5f);
    EXPECT_EQ(MALevelStart::randomDistanceOf(b), 8.0f);
    EXPECT_EQ(MALevelStart::teamIndexOf(b), 2);
    MAGroup notAStart;
    EXPECT_EQ(MALevelStart::teamIndexOf(&notAStart), 0);
    b->onRemove();
    EXPECT_EQ(MALevelStart::spawnPoints(), (std::vector<std::uint32_t>{a->uid()}));
    a->copyFrom(*b, true);
    EXPECT_EQ(a->teamIndex(), 0) << "kept with keepIdentity";
    a->copyFrom(*b, false);
    EXPECT_EQ(a->teamIndex(), 2);
    MALevelStart::spawnPoints().clear();
}

// MA 0x0017b8a0, 0x0017bcc0, 0x0017b880, 0x0017b830, 0x0017b790: the level
// change point; without an MAInput there is no vehicle and Update requests
// nothing.
TEST_F(MissionEntities, LevelChangeKeys) {
    MALevelChange* c = make<MALevelChange>("MALevelChange");
    EXPECT_EQ(c->changeRadius(), 5.0f);
    EXPECT_TRUE(c->nextMission().empty());
    EXPECT_FALSE(c->hasFlag(engine::moe_flag::Group));
    EXPECT_EQ(c->flags() & 0x500u, 0x500u);
    EXPECT_STREQ(c->typeName(), "Level Change Trigger");
    moe::PropertyBag bag;
    bag.set("RadiusChange", Variant::makeFloat(30.0f));
    bag.set("NextMission", Variant::makeString(std::string("Mission06b\0junk", 15)));
    ASSERT_TRUE(c->loadProperties(bag));
    EXPECT_EQ(c->changeRadius(), 30.0f);
    EXPECT_EQ(c->nextMission(), "Mission06b");
    moe::PropertyBag out;
    ASSERT_TRUE(c->saveProperties(out));
    EXPECT_EQ(out.get("NextMission", Variant()).asString(), "Mission06b");

    m_lib.setRoot(make<MARoot>("MARoot"));
    c->attachTo(m_lib.root(), true);
    EXPECT_TRUE(c->activate());
    EXPECT_EQ(c->vehicle(), nullptr);
    c->update(33);
    EXPECT_FALSE(game_state::levelChangeRequested());
}

// MA 0x0017be80, 0x0017bfa0, 0x0017c050: one template, under the root.
TEST_F(MissionEntities, TemplateMarker) {
    MARoot* root = make<MARoot>("MARoot");
    m_lib.setRoot(root);
    MATemplate* t = make<MATemplate>("MATemplate"); // not in the tree
    EXPECT_FALSE(t->hasFlag(engine::moe_flag::Templated));
    EXPECT_FALSE(t->hasFlag(engine::moe_flag::SetLike));
    EXPECT_TRUE(t->isValidParent(root));
    MAGroup* group = make<MAGroup>("MAGroup", root);
    EXPECT_FALSE(t->isValidParent(group)) << "only the root";
    MATemplate* placed = make<MATemplate>("MATemplate", root);
    EXPECT_FALSE(t->isValidParent(root)) << "a template exists";
    std::string error;
    EXPECT_TRUE(placed->validate(nullptr, error)) << error;
    make<MATemplate>("MATemplate", group);
    EXPECT_FALSE(placed->validate(nullptr, error));
    EXPECT_EQ(error, "Only one MATemplate can exist in the database");
}

// MA 0x0017c880, 0x0017cdb0, 0x0017d1b0: the marker list.
TEST_F(MissionEntities, MarkerListRoundTrips) {
    MarkerInfo m;
    EXPECT_FALSE(m.hasFlag(engine::moe_flag::Templated));
    EXPECT_STREQ(m.typeName(), "Markers");
    m.markers().push_back({Vec3{1.0f, 2.0f, 3.0f}, "Gate"});
    m.markers().push_back({Vec3{-4.0f, 0.0f, 8.5f}, "Bridge"});
    moe::PropertyBag bag;
    ASSERT_TRUE(m.saveProperties(bag));
    EXPECT_EQ(bag.get("NumMarkers", Variant()).asUInt32(), 2u);
    MarkerInfo back;
    back.markers().push_back({});
    ASSERT_TRUE(back.loadProperties(bag));
    ASSERT_EQ(back.markers().size(), 2u) << "the old markers are erased";
    EXPECT_EQ(back.markers()[1].name, "Bridge");
    EXPECT_EQ(back.markers()[1].position.z, 8.5f);
}

// MA 0x000fd320, 0x000fd800, 0x000fda40: with the art test list empty (it
// always is in retail) the marker answers true and stays inactive.
TEST_F(MissionEntities, ArtTestMarkerWithoutModels) {
    ArtTestEntity::artList() = {"\\TestArt\\a\\a.node"};
    ArtTestEntity::artIndex() = 1;
    EXPECT_EQ(ArtTestEntity::buildArtList(), 0);
    EXPECT_TRUE(ArtTestEntity::artList().empty());
    EXPECT_EQ(ArtTestEntity::artIndex(), 0u);
    ArtTestEntity* e = make<ArtTestEntity>("ArtTestEntity");
    EXPECT_EQ(e->value188(), -1);
    EXPECT_STREQ(e->typeName(), "Test Art Marker");
    EXPECT_TRUE(e->activate());
    EXPECT_TRUE(e->modelPath().empty());
}

// MA 0x000fcf60 ResourceCache::FindOrCreateSubObject: one sub-object per
// name (no case) under the reference.
TEST_F(MissionEntities, ResourceCacheMakesOneSubObjectPerName) {
    EXPECT_EQ(ResourceCache::findOrCreateSubObject(nullptr, "x"), nullptr);
    MoeEntity* ref = make<MoeEntity>("MoeEntityReference");
    MoeEntity* a = ResourceCache::findOrCreateSubObject(ref, "TURRET");
    ASSERT_NE(a, nullptr);
    EXPECT_TRUE(a->isExactly(classId("MoeSubObject")));
    EXPECT_EQ(a->parent(), ref);
    EXPECT_EQ(a->description(), "TURRET");
    EXPECT_EQ(static_cast<engine::MoeSubObject*>(a)->name(), "TURRET");
    EXPECT_EQ(m_lib.findInUidMap(a->uid()), a);
    EXPECT_EQ(ResourceCache::findOrCreateSubObject(ref, "turret"), a);
    MoeEntity* b = ResourceCache::findOrCreateSubObject(ref, "Gun");
    EXPECT_NE(b, a);
    EXPECT_EQ(a->sibling(), b) << "appended";

    // Without a file manager nothing is found: the CRC is 0 and every
    // request fails.
    ResourceCache cache;
    EXPECT_EQ(cache.instantiateNode("\\Models\\none.node"), nullptr);
    EXPECT_FALSE(cache.preloadEffect("\\SpecialEffects\\none.cfx"));
    EXPECT_FALSE(cache.loadMtb("\\none.mtb"));
    EXPECT_EQ(cache.instantiateMtb("\\none.mtb", &m_lib), nullptr);
}
