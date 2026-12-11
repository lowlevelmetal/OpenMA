// Unit G13's roads without game data (docs/parity/G13-ai-roads.md): the
// road pieces and their groups, the Variant conversions of a rotation, the
// rays of a road, the nodes of a [Roads] section and the joining of road
// pieces. Each test names the original function whose rule it checks.
#include "core/Matrix.h"
#include "core/Scalar.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "fmt/IniFile.h"
#include "game/world/WorldTestSupport.h"
#include "game/world/roads/MARoad.h"
#include "game/world/roads/MARoadGroup.h"
#include "game/world/roads/RoadDef.h"
#include "game/world/roads/TransformVariant.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

#include <bit>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::MoeEntity;
using engine::MoeEntityLibrary;
using moe::Variant;

namespace {

class Roads : public game::test::WorldTest {
protected:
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

    MoeEntityLibrary m_lib;
};

} // namespace
// MA 0x0011d640, 0x0011eff0
TEST_F(Roads, RotationVariants) {
    Transform t;
    t.setEuler(-1.5707963f, 0.25f, -0.5f);
    const Variant v = variantFromTransform(t);
    ASSERT_EQ(v.type(), moe::VariantType::Rotation);
    EXPECT_EQ(v.rotation().tag, 0x201u);
    EXPECT_EQ(v.rotation().words[0], std::bit_cast<std::uint32_t>(-1.5707963f));
    Transform back = variantAsTransform(v);
    float y = 0, p = 0, r = 0;
    back.getEuler(&y, &p, &r);
    EXPECT_EQ(y, -1.5707963f);
    EXPECT_EQ(p, 0.25f);
    EXPECT_EQ(r, -0.5f);
    EXPECT_EQ(back.matrix(), t.matrix());

    // As a stream stores it.
    const Variant stored = Variant::makeRotation(
        moe::VariantRotation::euler(std::bit_cast<std::uint32_t>(0.5f), std::bit_cast<std::uint32_t>(0.0f),
                                    std::bit_cast<std::uint32_t>(0.0f)));
    Transform fromStream = variantAsTransform(stored);
    Transform expected;
    expected.setEuler(0.5f, 0.0f, 0.0f);
    EXPECT_EQ(fromStream.matrix(), expected.matrix());

    Transform identity;
    identity.setIdentityEuler();
    EXPECT_EQ(variantFromTransform(identity).rotation().tag, 0x203u);
    EXPECT_EQ(variantAsTransform(variantFromTransform(identity)).matrix(), Mat44::identity());
    // OpenMA: another type would recurse without end in the original.
    EXPECT_EQ(variantAsTransform(Variant::makeFloat(1.0f)).matrix(), Mat44::identity());
}

// MA 0x0011d280: the ray placed by the rotation and the position; the
// placement world.md 9.3 verified against the Traffic.map.
TEST_F(Roads, RoadRayTransform) {
    RoadRay ray;
    ray.local.set({1.0f, 2.0f, 3.0f}, {0.0f, 0.0f, 1.0f});
    Transform rotation;
    const float yaw = 0.5f;
    rotation.setEuler(yaw, 0.0f, 0.0f); // dirty: rebuilt first
    ray.transform({10.0f, 20.0f, 30.0f}, rotation);
    EXPECT_EQ(ray.local.origin, Vec3(1.0f, 2.0f, 3.0f));
    const double c = std::cos(0.5);
    const double s = std::sin(0.5);
    EXPECT_NEAR(ray.world.origin.x, c * 1.0 + s * 3.0 + 10.0, 1e-5);
    EXPECT_NEAR(ray.world.origin.y, 22.0, 1e-5);
    EXPECT_NEAR(ray.world.origin.z, -s * 1.0 + c * 3.0 + 30.0, 1e-5);
    EXPECT_NEAR(ray.world.dir.x, s, 1e-6);
    EXPECT_NEAR(ray.world.dir.y, 0.0, 1e-6);
    EXPECT_NEAR(ray.world.dir.z, c, 1e-6);
}

// MA 0x0011d7d0, 0x0011d450, 0x0011d7a0, 0x0011d4a0: attachments within 0.1
// on every axis join; the links are cleared first.
TEST_F(Roads, RoadPiecesJoin) {
    auto* group = make<MARoadGroup>("MARoadGroup");
    auto* a = make<MARoad>("MARoad", group);
    auto* b = make<MARoad>("MARoad", group);
    auto* c = make<MARoad>("MARoad", group);
    const auto attach = [](MARoad* road, Vec3 at) {
        RoadRay ray;
        ray.local.set(at, {0.0f, 0.0f, 1.0f});
        ray.world = ray.local;
        ray.owner = road;
        ray.link = road; // stale: cleared by the first walk
        road->definition().attachments.push_back(ray);
    };
    attach(a, {100.0f, 5.0f, 100.0f});
    attach(a, {0.0f, 0.0f, 0.0f});
    attach(b, {100.09f, 4.95f, 99.95f});
    attach(c, {0.0f, 0.0f, 0.1f}); // not within 0.1 (0.1 is not less)
    linkRoads(group);
    EXPECT_EQ(a->definition().attachments[0].link, b);
    EXPECT_EQ(b->definition().attachments[0].link, a);
    EXPECT_EQ(a->definition().attachments[1].link, nullptr);
    EXPECT_EQ(c->definition().attachments[0].link, nullptr);
    linkRoads(nullptr); // OpenMA: nothing for an empty level
}

// MA 0x0011d4a0: each difference is rounded to a float (FSTP to the stack
// argument of Math::Abs) before the comparison with 0.1f. 0.1f - 1e-9 is
// below 0.1f, but rounds to 0.1f, which is not less: no join.
TEST_F(Roads, RoadJoinComparesFloatRoundedDifferences) {
    auto* group = make<MARoadGroup>("MARoadGroup");
    auto* a = make<MARoad>("MARoad", group);
    auto* b = make<MARoad>("MARoad", group);
    const auto attach = [](MARoad* road, Vec3 at) {
        RoadRay ray;
        ray.local.set(at, {0.0f, 0.0f, 1.0f});
        ray.world = ray.local;
        ray.owner = road;
        road->definition().attachments.push_back(ray);
    };
    const float tiny = 1e-9f;
    ASSERT_LT(static_cast<double>(0.1f) - tiny, static_cast<double>(0.1f));
    ASSERT_EQ(static_cast<float>(static_cast<double>(0.1f) - tiny), 0.1f);
    for (int axis = 0; axis < 3; ++axis) {
        a->definition().attachments.clear();
        b->definition().attachments.clear();
        Vec3 pa{5.0f, 5.0f, 5.0f};
        Vec3 pb = pa;
        (axis == 0 ? pa.x : axis == 1 ? pa.y : pa.z) = 0.1f;
        (axis == 0 ? pb.x : axis == 1 ? pb.y : pb.z) = tiny;
        attach(a, pa);
        attach(b, pb);
        linkRoads(group);
        EXPECT_EQ(a->definition().attachments[0].link, nullptr) << "axis " << axis;
        EXPECT_EQ(b->definition().attachments[0].link, nullptr) << "axis " << axis;
    }
    // Just inside: 0.0999999f apart joins.
    a->definition().attachments[0].local.origin.z = 0.0999999f;
    a->definition().attachments[0].world.origin.z = 0.0999999f;
    b->definition().attachments[0].world.origin.z = 0.0f;
    linkRoads(group);
    EXPECT_EQ(a->definition().attachments[0].link, b);
    EXPECT_EQ(b->definition().attachments[0].link, a);
}

// MA 0x0011ee30, 0x0011ea60, 0x0011f400, 0x0011f240, 0x0011eb30
TEST_F(Roads, RoadPieceFieldsAndProperties) {
    MARoad road;
    EXPECT_FALSE(road.hasFlag(engine::moe_flag::Templated));
    EXPECT_EQ(road.shadowReceiverType(), 1);
    EXPECT_EQ(road.byte80(), 1);
    EXPECT_EQ(road.roadRotation().flags(), 0x201u);
    EXPECT_EQ(road.modelNode(), nullptr);
    EXPECT_STREQ(road.typeName(), "Road Piece");
    std::string error;
    EXPECT_FALSE(road.validate(nullptr, error));
    EXPECT_EQ(error, "MARoad requires a 'MARoadGroup' parent");

    auto* group = make<MARoadGroup>("MARoadGroup");
    auto* r = make<MARoad>("MARoad", group);
    error.clear();
    EXPECT_TRUE(r->validate(nullptr, error));
    EXPECT_FALSE(group->hasFlag(engine::moe_flag::Templated));
    EXPECT_STREQ(group->typeName(), "Road Group");

    moe::PropertyBag bag;
    bag.set("RoadDefinition", Variant::makeString(std::string("roads\\country\\end.road\0junk", 28)));
    bag.set("RoadPosition", Variant::makeVec3({1.0f, 2.0f, 3.0f}));
    bag.set("RoadRotation",
            Variant::makeRotation(moe::VariantRotation::euler(std::bit_cast<std::uint32_t>(-1.5f), 0, 0)));
    ASSERT_TRUE(road.loadProperties(bag));
    EXPECT_EQ(road.definitionPath(), "roads\\country\\end.road");
    EXPECT_EQ(road.roadPosition(), Vec3(1.0f, 2.0f, 3.0f));
    float y = 0, p = 0, rr = 0;
    road.roadRotation().getEuler(&y, &p, &rr);
    EXPECT_EQ(y, -1.5f);
    // RoadOrientation wins over RoadRotation when present.
    bag.set("RoadOrientation", Variant::makeFloat(0.25f));
    ASSERT_TRUE(road.loadProperties(bag));
    road.roadRotation().getEuler(&y, &p, &rr);
    EXPECT_EQ(y, 0.25f);
    EXPECT_EQ(road.roadRotation().flags(), 0x201u);

    moe::PropertyBag out;
    ASSERT_TRUE(road.saveProperties(out));
    EXPECT_EQ(out.get("RoadDefinition", Variant()).asString(), "roads\\country\\end.road");
    EXPECT_EQ(out.get("RoadRotation", Variant()).type(), moe::VariantType::Rotation);
    EXPECT_EQ(out.get("RoadPosition", Variant()).asVec3(), Vec3(1.0f, 2.0f, 3.0f));

    MARoad copy;
    copy.copyFrom(road, true);
    EXPECT_EQ(copy.definitionPath(), road.definitionPath());
    EXPECT_EQ(copy.roadPosition(), road.roadPosition());
}

// MA 0x001203f0, 0x00120330: without a definition there is no model and the
// piece activates; a definition that does not load fails the activation.
TEST_F(Roads, RoadPieceActivation) {
    MARoad::clearDefinitionCache();
    auto* group = make<MARoadGroup>("MARoadGroup");
    auto* road = make<MARoad>("MARoad", group);
    EXPECT_TRUE(road->activate());
    EXPECT_EQ(road->modelNode(), nullptr);
    auto* missing = make<MARoad>("MARoad", group);
    moe::PropertyBag bag;
    bag.set("RoadDefinition", Variant::makeString("roads\\nowhere.road"));
    missing->loadProperties(bag);
    EXPECT_FALSE(missing->activate());
    EXPECT_EQ(MARoad::cachedDefinitionCount(), 0u);
}

// MA 0x0011faa0: the nodes of a [Roads] section, their rays at their points
// facing +z; a broken section leaves none.
TEST_F(Roads, RoadNodesFromASection) {
    fmt::IniFile ini;
    ini.parse(
        std::string_view("[Roads]\r\nnPoints = 2\r\npoint = 1, 2, 3\r\ntype = PATHNODE_ROAD\r\n"
                         "flags = PATHNODE_ENTRANCE|PATHNODE_EXIT\r\nnConnects = 1\r\nconnect = 1\r\n"
                         "point = 4, 5, 6\r\ntype = PATHNODE_SIDEWALK\r\nflags = 0\r\nnConnects = 0\r\n"));
    std::vector<RoadNode> nodes;
    ASSERT_TRUE(parseRoadNodes(ini, nodes, 0x77));
    ASSERT_EQ(nodes.size(), 2u);
    EXPECT_EQ(nodes[0].type, 1);
    EXPECT_EQ(nodes[0].flags, 3);
    EXPECT_EQ(nodes[0].ownerUid, 0x77u);
    EXPECT_EQ(nodes[0].ray.local.origin, Vec3(1.0f, 2.0f, 3.0f));
    EXPECT_EQ(nodes[0].ray.local.dir, Vec3(0.0f, 0.0f, 1.0f));
    EXPECT_EQ(nodes[0].connects, (std::vector<std::int32_t>{1}));
    EXPECT_EQ(nodes[1].type, 2);

    fmt::IniFile broken;
    broken.parse(std::string_view("[Roads]\r\nnPoints = 1\r\npoint = 1, 2\r\n"));
    EXPECT_FALSE(parseRoadNodes(broken, nodes, 0));
    EXPECT_TRUE(nodes.empty());
}

// MA 0x00120480 (a road group under a terrain, a road group or a group),
// 0x0021cca0 (nothing under a road piece)
TEST_F(Roads, ValidParents) {
    auto* roads = make<MARoadGroup>("MARoadGroup");
    auto* road = make<MARoad>("MARoad", roads);
    MoeEntity* mgroup = m_lib.createEntity(classId("MAGroup"));
    MoeEntity* other = m_lib.createEntity(classId("MATrigger"));
    EXPECT_TRUE(roads->isValidParent(mgroup));
    EXPECT_TRUE(roads->isValidParent(roads));
    EXPECT_FALSE(roads->isValidParent(other));
    EXPECT_FALSE(roads->isValidParent(nullptr));
    EXPECT_FALSE(road->isValidParent(roads));
}
