// Unit G19: the sky node, MASky and MASky2 (docs/parity/G19-sky-lights.md).
// Each test names the original function whose rule it checks.
#include "SkyTestSupport.h"
#include "core/X87.h"
#include "engine/scene/RootNode.h"
#include "game/world/sky/MASky.h"
#include "game/world/sky/MASky2.h"
#include "moe/PropertyBag.h"

#include <algorithm>
#include <bit>
#include <cmath>

using namespace ma;
using namespace ma::game;
using namespace ma::game::test;
using engine::MoeEntity;
using engine::SceneNode;
using moe::Variant;
namespace nf = engine::node_flags;

namespace {

void expectNear(const Mat44& m, const Mat44& expected, float tolerance) {
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
            EXPECT_NEAR(m.m[r][c], expected.m[r][c], tolerance) << "row " << r << " column " << c;
}

} // namespace

// MA 0x0018ebd0 SkyNode::SkyNode, slots 12, 13 (MA 0x00011b30), 19 and 20
// (MA 0x00213580), 21-23 (MA 0x0018e4c0, 0x0018e4e0, 0x0018e500).
TEST_F(SkyFixture, SkyNodeDefaults) {
    SkyNode node(nullptr, nullptr);
    EXPECT_EQ(node.type(), engine::SceneNodeType::Object3D);
    EXPECT_EQ(node.name(), "Sky Node");
    EXPECT_EQ(node.nameHash(), 0u) << "the name is assigned without its hash";
    EXPECT_EQ(node.flags() & (nf::kCollidable | nf::kCollidableChildren), 0u);
    EXPECT_EQ(node.flags() & nf::kCastsShadow, 0u);
    EXPECT_NE(node.flags() & nf::kBypassQueue, 0u) << "drawn while culling, before the queue";
    EXPECT_EQ(node.motionSpeed(), 1.0f);
    EXPECT_FALSE(node.fogOn());
    EXPECT_EQ(node.fogColour(), (std::array<std::uint8_t, 4>{0x50, 0x50, 0x50, 0x50}));
    EXPECT_EQ(node.fogStart(), 200.0f);
    EXPECT_EQ(node.fogEnd(), 500.0f);
    EXPECT_EQ(node.windDirection(), (Vec3{1.0f, 0.0f, 0.0f}));
    EXPECT_EQ(std::bit_cast<std::uint32_t>(node.windSpeed()), 0x3a83126fu);
    EXPECT_EQ(node.frameDtMs(), 0);
    EXPECT_EQ(node.model(), nullptr);

    engine::Frustum frustum{};
    EXPECT_EQ(node.testFrustum(frustum), 2);
    EXPECT_EQ(node.cullTest(frustum), 2);
    node.setPosition(Vec3{1.0f, 2.0f, 3.0f});
    EXPECT_EQ(node.position(), (Vec3{})) << "SetPosition is a no-op";
    std::vector<SceneNode*> found;
    EXPECT_EQ(node.find("x", engine::FindMode::Exact, 1), nullptr);
    EXPECT_EQ(node.findByHash(1, 1), nullptr);
    EXPECT_EQ(node.findAll("x", found, 1, engine::FindMode::Exact), 0);
    EXPECT_TRUE(node.updateTransforms(true)) << "no model: nothing to do";
    EXPECT_TRUE(node.render()) << "visible without a model";
    node.setFlags(node.flags() & ~nf::kVisible);
    EXPECT_FALSE(node.render()) << "an invisible sky draws nothing and says so";
}

// MA 0x0018e430, 0x0018e450, 0x0018e470, 0x0018e480, 0x0018e4b0, 0x0018e740:
// the setters.
TEST_F(SkyFixture, SkyNodeSetters) {
    SkyNode node(nullptr, nullptr);
    EXPECT_TRUE(node.setSkyScale(Vec3{1.0f, 2.0f, 3.0f}));
    EXPECT_TRUE(node.setOffset(Vec3{0.0f, -50.0f, 0.0f}));
    EXPECT_TRUE(node.setMotionSpeed(0.5f));
    EXPECT_TRUE(node.setWind(Vec3{0.0f, 0.0f, 1.0f}, 2.0f));
    EXPECT_TRUE(node.setFrameDtMs(33));
    EXPECT_TRUE(node.setFog(true, 10.0f, 20.0f, {1, 2, 3, 4}));
    EXPECT_EQ(node.skyScale(), (Vec3{1.0f, 2.0f, 3.0f}));
    EXPECT_EQ(node.offset(), (Vec3{0.0f, -50.0f, 0.0f}));
    EXPECT_EQ(node.motionSpeed(), 0.5f);
    EXPECT_EQ(node.windDirection(), (Vec3{0.0f, 0.0f, 1.0f}));
    EXPECT_EQ(node.windSpeed(), 2.0f);
    EXPECT_EQ(node.frameDtMs(), 33);
    EXPECT_TRUE(node.fogOn());
    EXPECT_EQ(node.fogStart(), 10.0f);
    EXPECT_EQ(node.fogEnd(), 20.0f);
    EXPECT_EQ(node.fogColour(), (std::array<std::uint8_t, 4>{1, 2, 3, 4}));
}

// MA 0x0018e670 SkyNode::SetModel: an empty path gives no model, nor does
// a path without a scene manager to load it (OpenMA: the World's resource
// cache needs one); a model keeps its scale as the base scale and becomes
// unlit; a new model replaces the old one.
TEST_F(SkyFixture, SkyNodeSetModel) {
    makeRenderer();
    auto* node = new SkyNode(World::get().sceneMgr(), World::get().renderer());
    EXPECT_FALSE(node->setModel(""));
    EXPECT_FALSE(node->setModel(std::string("\0sky.node", 9))) << "read up to the first NUL";
    EXPECT_FALSE(node->setModel("\\none.node"));
    ASSERT_TRUE(node->setModelNode(loadSkyModel()));
    ASSERT_NE(node->model(), nullptr);
    EXPECT_EQ(node->baseScale(), (Vec3{1.0f, 2.0f, 1.0f}));
    EXPECT_NE(node->model()->renderState().mask & 1u, 0u);
    EXPECT_EQ(node->model()->renderState().bits & 3u, 1u) << "shading 1: no lighting";
    EXPECT_EQ(node->find("SkyModel", engine::FindMode::Exact, 1), node->model()) << "Find is the model's";
    EXPECT_TRUE(node->setModelNode(loadSkyModel())) << "the old model's tree destroyed";
    EXPECT_FALSE(node->setModel("\\sky.node")) << "no scene manager to load it";
    EXPECT_EQ(node->model(), nullptr);
    node->destroyTree();
}

// MA 0x0018e790 SkyNode::UpdateTransform: the model at the active camera
// plus the offset, rotated by the shared matrix (rows normalised, columns
// scaled by scale x base scale), with a unit scale of its own; the node keeps
// the position (+0x30). Without motion or wind the matrix stays the
// identity.
TEST_F(SkyFixture, SkyNodeFollowsTheCamera) {
    makeRenderer();
    auto* node = new SkyNode(World::get().sceneMgr(), World::get().renderer());
    ASSERT_TRUE(node->setModelNode(loadSkyModel()));
    node->setSkyScale(Vec3{2.0f, 3.0f, 4.0f});
    node->setOffset(Vec3{0.0f, -50.0f, 0.0f});
    node->setMotionSpeed(0.0f);
    node->setWind(Vec3{1.0f, 0.0f, 0.0f}, 0.0f);
    m_camera->setPosition(Vec3{10.0f, 20.0f, 30.0f});
    EXPECT_TRUE(node->updateTransforms(true));
    const SceneNode* model = node->model();
    EXPECT_EQ(model->position(), (Vec3{10.0f, -30.0f, 30.0f}));
    EXPECT_EQ(model->scale(), (Vec3{1.0f, 1.0f, 1.0f}));
    EXPECT_EQ(node->position(), (Vec3{10.0f, -30.0f, 30.0f}));
    EXPECT_EQ(SkyNode::skyRotation(), Mat44::identity());
    Mat44 expected = Mat44::scaling(Vec3{2.0f, 6.0f, 4.0f});
    expected.setRow(3, Vec3{10.0f, -30.0f, 30.0f});
    EXPECT_EQ(model->world(), expected);
    EXPECT_EQ(model->parent(), nullptr) << "the model is drawn by the node, outside the scene graph";
    node->destroyTree();
}

// MA 0x0018e790: a horizontal move rolls the shared matrix about the axis
// across it by the 3D distance moved times the motion speed (2 pi per 1000
// units): 250 units along +x at speed 1 is a quarter turn about +z
// (D3DXMatrixRotationAxis: row 0 becomes (0, 1, 0)). A vertical move alone
// does not roll it.
TEST_F(SkyFixture, SkyNodeRollsAsTheCameraMoves) {
    makeRenderer();
    auto* node = new SkyNode(World::get().sceneMgr(), World::get().renderer());
    ASSERT_TRUE(node->setModelNode(loadSkyModel()));
    node->setSkyScale(Vec3{1.0f, 1.0f, 1.0f});
    node->setOffset(Vec3{});
    node->setWind(Vec3{1.0f, 0.0f, 0.0f}, 0.0f);
    m_camera->setPosition(Vec3{0.0f, 100.0f, 0.0f});
    node->updateTransforms(false);
    EXPECT_EQ(SkyNode::skyRotation(), Mat44::identity()) << "a vertical move alone";
    m_camera->setPosition(Vec3{250.0f, 100.0f, 0.0f});
    node->updateTransforms(false);
    Mat44 quarter;
    quarter.m[0][0] = 0.0f;
    quarter.m[0][1] = 1.0f;
    quarter.m[1][0] = -1.0f;
    quarter.m[1][1] = 0.0f;
    expectNear(SkyNode::skyRotation(), quarter, 1e-6f);
    m_camera->setPosition(Vec3{250.0f, 100.0f, 250.0f});
    node->updateTransforms(false);
    // A quarter turn about the axis across +z, (-1, -0, 0), after the first.
    Mat44 aboutX;
    aboutX.m[1][1] = 0.0f;
    aboutX.m[1][2] = -1.0f;
    aboutX.m[2][1] = 1.0f;
    aboutX.m[2][2] = 0.0f;
    expectNear(SkyNode::skyRotation(), quarter * aboutX, 1e-6f);
    node->destroyTree();
}

// MA 0x0018e790: a wind spins the shared matrix by the frame step (integer
// ms) times the speed (2 pi per 1000 ms) about the axis across the wind,
// every call; a zero wind direction does not.
TEST_F(SkyFixture, SkyNodeSpinsWithTheWind) {
    makeRenderer();
    auto* node = new SkyNode(World::get().sceneMgr(), World::get().renderer());
    ASSERT_TRUE(node->setModelNode(loadSkyModel()));
    node->setSkyScale(Vec3{1.0f, 1.0f, 1.0f});
    node->setOffset(Vec3{});
    node->setMotionSpeed(0.0f); // the camera starts at (0, 0, -5): no roll from that move
    node->setWind(Vec3{}, 1.0f);
    node->setFrameDtMs(250);
    node->updateTransforms(false);
    EXPECT_EQ(SkyNode::skyRotation(), Mat44::identity()) << "no wind direction";
    node->setWind(Vec3{1.0f, 0.0f, 0.0f}, 1.0f);
    node->updateTransforms(false);
    Mat44 quarter;
    quarter.m[0][0] = 0.0f;
    quarter.m[0][1] = 1.0f;
    quarter.m[1][0] = -1.0f;
    quarter.m[1][1] = 0.0f;
    expectNear(SkyNode::skyRotation(), quarter, 1e-6f);
    // The model's rotation is the matrix with its rows normalised and its
    // columns scaled.
    node->setSkyScale(Vec3{2.0f, 1.0f, 1.0f});
    node->setWind(Vec3{1.0f, 0.0f, 0.0f}, 0.0f);
    node->updateTransforms(false);
    const Mat44& world = node->model()->world();
    EXPECT_NEAR(world.m[1][0], -2.0f, 1e-6f) << "column 0 times 2 * base 1";
    EXPECT_NEAR(world.m[0][1], 2.0f, 1e-6f) << "column 1 times 1 * base 2";
    node->destroyTree();
}

// MA 0x0018e560 SkyNode::RenderWithSkyFog: the renderer's fog is the sky's
// during the draw and comes back afterwards, switch and parameters.
TEST_F(SkyFixture, SkyNodeRestoresTheFog) {
    makeRenderer();
    engine::mgD3DRenderer* renderer = World::get().renderer();
    const std::uint8_t before[4] = {0x11, 0x22, 0x33, 0x44};
    renderer->setFog(before, 12.0f, 34.0f);
    renderer->setFogEnable(true);
    auto* node = new SkyNode(World::get().sceneMgr(), renderer);
    ASSERT_TRUE(node->setModelNode(loadSkyModel()));
    node->setFog(true, 100.0f, 200.0f, {1, 2, 3, 4});
    EXPECT_TRUE(node->render());
    EXPECT_TRUE(renderer->isFogEnabled());
    std::uint8_t colour[4] = {};
    float start = 0.0f;
    float end = 0.0f;
    renderer->getFog(colour, &start, &end);
    EXPECT_EQ(colour[0], 0x11);
    EXPECT_EQ(colour[3], 0x44);
    EXPECT_EQ(start, 12.0f);
    EXPECT_EQ(end, 34.0f);
    renderer->setFogEnable(false);
    node->setFog(false, 100.0f, 200.0f, {1, 2, 3, 4});
    EXPECT_TRUE(node->render());
    EXPECT_FALSE(renderer->isFogEnabled());
    node->destroyTree();
}

// --- MASky ---------------------------------------------------------------------------------

// MA 0x0012e3c0 MASky::MASky, 0x0012dd80.
TEST_F(SkyFixture, MASkyDefaults) {
    MASky sky;
    EXPECT_STREQ(sky.typeName(), "Sky");
    EXPECT_EQ(sky.classInfo()->name, "MASky");
    EXPECT_EQ(sky.flags() & 0xa8u, 0xa8u);
    EXPECT_EQ(sky.byte80(), 1);
    EXPECT_EQ(sky.skyNode(), nullptr);
    EXPECT_EQ(sky.skyScale(), (Vec3{1.0f, 1.0f, 1.0f}));
    EXPECT_EQ(sky.offset(), (Vec3{}));
    EXPECT_EQ(sky.fogColour(), (std::array<float, 4>{1.0f, 0.5f, 0.5f, 0.5f}));
    EXPECT_FALSE(sky.fogOn());
    EXPECT_EQ(sky.fogStart(), 200.0f);
    EXPECT_EQ(sky.fogEnd(), 500.0f);
    EXPECT_EQ(sky.motionSpeed(), 1.0f);
    EXPECT_EQ(sky.windDirection(), (Vec3{1.0f, 0.0f, 0.0f}));
    EXPECT_EQ(std::bit_cast<std::uint32_t>(sky.windSpeed()), 0x3a83126fu);
}

// MA 0x0012f1c0 MASky::LoadProperties: the keys; the colour bytes default to
// ftol(colour * 255) and become byte / 255, so a load without them turns 0.5
// into 127/255; the alpha is kept. MAEntity's keys are not read.
TEST_F(SkyFixture, MASkyLoadProperties) {
    MASky sky;
    moe::PropertyBag empty;
    ASSERT_TRUE(sky.loadProperties(empty));
    const auto inv255 = std::bit_cast<float>(0x3b808081u);
    const auto c127 = static_cast<float>(static_cast<X87>(127) * inv255);
    EXPECT_EQ(sky.fogColour(), (std::array<float, 4>{1.0f, c127, c127, c127}));

    moe::PropertyBag bag;
    bag.set("TerrainSky", Variant::makeString(std::string("\\Sky.node\0junk", 14)));
    bag.set("TerrainSkyScale", Variant::makeVec3(Vec3{350.0f, 400.0f, 350.0f}));
    bag.set("TerrainSkyOffset", Variant::makeVec3(Vec3{0.0f, -75.0f, 0.0f}));
    bag.set("FogColorRed", Variant::makeUInt8(200));
    bag.set("FogColorGreen", Variant::makeUInt8(100));
    bag.set("FogColorBlue", Variant::makeUInt8(0));
    bag.set("FogOn", Variant::makeInt32(1));
    bag.set("FogStart", Variant::makeFloat(300.0f));
    bag.set("FogEnd", Variant::makeFloat(900.0f));
    bag.set("MotionSpeed", Variant::makeFloat(0.0f));
    bag.set("WindDirection", Variant::makeVec3(Vec3{0.0f, 0.0f, 2.0f}));
    bag.set("WindSpeed", Variant::makeFloat(0.0f));
    bag.set("MAMaxHitPoints", Variant::makeInt32(77));
    ASSERT_TRUE(sky.loadProperties(bag));
    EXPECT_EQ(sky.modelPath(), "\\Sky.node");
    EXPECT_EQ(sky.skyScale(), (Vec3{350.0f, 400.0f, 350.0f}));
    EXPECT_EQ(sky.offset(), (Vec3{0.0f, -75.0f, 0.0f}));
    EXPECT_EQ(sky.fogColour()[0], 1.0f);
    EXPECT_EQ(sky.fogColour()[1], static_cast<float>(static_cast<X87>(200) * inv255));
    EXPECT_EQ(sky.fogColour()[2], static_cast<float>(static_cast<X87>(100) * inv255));
    EXPECT_EQ(sky.fogColour()[3], 0.0f);
    EXPECT_TRUE(sky.fogOn());
    EXPECT_EQ(sky.fogStart(), 300.0f);
    EXPECT_EQ(sky.fogEnd(), 900.0f);
    EXPECT_EQ(sky.motionSpeed(), 0.0f);
    EXPECT_EQ(sky.windDirection(), (Vec3{0.0f, 0.0f, 2.0f}));
    EXPECT_EQ(sky.windSpeed(), 0.0f);
    EXPECT_EQ(sky.maxHitPoints(), 1) << "MAEntity's keys are not read";
}

// MA 0x0012ea50 MASky::SaveProperties: the colour as ftol(c * 255) bytes;
// MAEntity's keys are not saved.
TEST_F(SkyFixture, MASkySaveProperties) {
    MASky sky;
    moe::PropertyBag bag;
    ASSERT_TRUE(sky.saveProperties(bag));
    EXPECT_EQ(bag.get("TerrainSky", Variant()).asString(), "");
    EXPECT_EQ(bag.get("FogColorRed", Variant()).type(), moe::VariantType::UInt8);
    EXPECT_EQ(bag.get("FogColorRed", Variant()).asUInt8(), 127) << "ftol(127.5)";
    EXPECT_EQ(bag.get("FogOn", Variant()).type(), moe::VariantType::Int32);
    EXPECT_EQ(bag.get("FogStart", Variant()).asFloat(), 200.0f);
    EXPECT_EQ(bag.get("WindDirection", Variant()).asVec3(), (Vec3{1.0f, 0.0f, 0.0f}));
    EXPECT_EQ(bag.find(moe::PropertyBag::hashKey("MAMaxHitPoints")), nullptr);
    EXPECT_EQ(bag.size(), 12u);
}

// MA 0x0012e950 MASky::CopyFrom: every setting.
TEST_F(SkyFixture, MASkyCopyFrom) {
    MASky a;
    MASky b;
    moe::PropertyBag bag;
    bag.set("TerrainSky", Variant::makeString("\\a.node"));
    bag.set("FogOn", Variant::makeInt32(1));
    bag.set("WindSpeed", Variant::makeFloat(3.0f));
    bag.set("TerrainSkyOffset", Variant::makeVec3(Vec3{1.0f, 2.0f, 3.0f}));
    a.loadProperties(bag);
    b.copyFrom(a, true);
    EXPECT_EQ(b.modelPath(), "\\a.node");
    EXPECT_TRUE(b.fogOn());
    EXPECT_EQ(b.windSpeed(), 3.0f);
    EXPECT_EQ(b.offset(), (Vec3{1.0f, 2.0f, 3.0f}));
    EXPECT_EQ(b.fogColour(), a.fogColour());
}

// MA 0x0012e600 MASky::Validate: under the root, and one per library.
TEST_F(SkyFixture, MASkyValidate) {
    MoeEntity* root = make("MARoot");
    m_library->setRoot(root);
    MoeEntity* group = make("MAGroup", root);
    auto* sky = static_cast<MASky*>(make("MASky", group));
    std::string error;
    EXPECT_FALSE(sky->validate(nullptr, error));
    EXPECT_EQ(error, "MASky parent must be the root node");
    sky->detach();
    sky->attachTo(root, true);
    error.clear();
    EXPECT_TRUE(sky->validate(nullptr, error)) << error;
    make("MASky", root);
    EXPECT_FALSE(sky->validate(nullptr, error));
    EXPECT_EQ(error, "Only one MASky can exist in the database");
}

// MA 0x0012ddf0 MASky::Activate: the node made once; without a scene to add
// it to (OpenMA) and without a model the activation fails, and the settings
// are not handed over. The settings path is checked on the retail sky
// (test_retail_sky.cpp). MA 0x0012db60: the frame step; MA 0x0012db20: the
// node destroyed on removal.
TEST_F(SkyFixture, MASkyActivate) {
    makeRenderer();
    auto* sky = static_cast<MASky*>(make("MASky"));
    moe::PropertyBag bag;
    bag.set("TerrainSky", Variant::makeString("\\sky.node"));
    bag.set("WindDirection", Variant::makeVec3(Vec3{3.0f, 0.0f, 4.0f}));
    sky->loadProperties(bag);
    EXPECT_FALSE(sky->activate());
    ASSERT_NE(sky->skyNode(), nullptr);
    SkyNode* first = sky->skyNode();
    EXPECT_EQ(first->parent(), nullptr) << "no scene";
    EXPECT_EQ(first->flags() & nf::kDynamic, 0u);
    EXPECT_EQ(sky->windDirection(), (Vec3{3.0f, 0.0f, 4.0f})) << "not normalised: the activation stopped";
    EXPECT_FALSE(sky->activate());
    EXPECT_EQ(sky->skyNode(), first) << "made once";
    sky->update(40);
    EXPECT_EQ(first->frameDtMs(), 40);
    sky->updateSkyTransform(); // MA 0x0012dd90: no model, nothing
    sky->onRemove();
    EXPECT_EQ(sky->skyNode(), nullptr);
}

// MA 0x0012dda0 GetFog, 0x0012e200 GetFogColorPacked, 0x0012e290
// SetFogColorPacked, 0x0012e2f0 SetFog: the fog the lightning flash reads and
// changes, given to the node.
TEST_F(SkyFixture, MASkyFogAccess) {
    makeRenderer();
    auto* sky = static_cast<MASky*>(make("MASky"));
    sky->setFog(true, {1.0f, 0.5f, 0.5f, 0.5f}, 1.0f, 2.0f);
    EXPECT_TRUE(sky->fogOn()) << "no node: the settings only";
    EXPECT_FALSE(sky->activate());
    SkyNode* node = sky->skyNode();
    ASSERT_NE(node, nullptr);

    sky->setFog(true, {1.0f, 1.0f, 0.5f, 0.25f}, 50.0f, 60.0f);
    EXPECT_TRUE(node->fogOn());
    EXPECT_EQ(node->fogStart(), 50.0f);
    EXPECT_EQ(node->fogEnd(), 60.0f);
    EXPECT_EQ(node->fogColour(), (std::array<std::uint8_t, 4>{63, 127, 255, 255}));
    EXPECT_EQ(sky->fogColorPacked(), node->fogColour());
    bool on = false;
    float colour[4] = {};
    float start = 0.0f;
    float end = 0.0f;
    sky->getFog(&on, colour, &start, &end);
    EXPECT_TRUE(on);
    EXPECT_EQ(colour[2], 0.5f);
    EXPECT_EQ(start, 50.0f);
    EXPECT_EQ(end, 60.0f);

    sky->setFogColorPacked(0x80ff4020u);
    EXPECT_EQ(node->fogColour(), (std::array<std::uint8_t, 4>{0x20, 0x40, 0xff, 0x80}));
    const auto inv255 = std::bit_cast<float>(0x3b808081u);
    EXPECT_EQ(sky->fogColour()[0], static_cast<float>(static_cast<X87>(0x80) * inv255));
    EXPECT_EQ(sky->fogColour()[1], 1.0f);
    EXPECT_EQ(sky->fogColorPacked(), node->fogColour()) << "255 * (c / 255) packs back exactly";
}

// --- MASky2 --------------------------------------------------------------------------------

// MA 0x0011ae10 MASky2::MASky2, 0x0011abc0.
TEST_F(SkyFixture, MASky2Defaults) {
    MASky2 sky;
    namespace cf = corporal_flag;
    EXPECT_STREQ(sky.typeName(), "Sky Object");
    EXPECT_EQ(sky.classInfo()->name, "MASky2");
    EXPECT_TRUE(sky.indestructible());
    EXPECT_FALSE(sky.isCollidable());
    EXPECT_NE(sky.flags() & engine::moe_flag::Group, 0u);
    EXPECT_EQ(sky.corporalFlags() & (cf::CastShadows | cf::ForceLandHeight | 0x4000u), 0u);
    EXPECT_EQ(sky.offset(), (Vec3{0.0f, -50.0f, 0.0f}));
    EXPECT_EQ(sky.nodeScale(), (Vec3{1.0f, 1.0f, 1.0f}));
    EXPECT_EQ(sky.skyScale(), (Vec3{500.0f, 400.0f, 500.0f}));
    EXPECT_EQ(sky.windDirection(), (Vec3{}));
    EXPECT_EQ(sky.fogColour(), (std::array<std::uint8_t, 4>{0x50, 0x50, 0x50, 0x00}));
    EXPECT_FALSE(sky.fogOn());
    EXPECT_EQ(sky.fogStart(), 200.0f);
    EXPECT_EQ(sky.fogEnd(), 500.0f);
    EXPECT_EQ(sky.windSpeed(), 0.0f);
    EXPECT_EQ(sky.motionSpeed(), 1.0f);
    EXPECT_TRUE(sky.syncModelToBody(33)) << "slot 21: true";
}

// MA 0x0011bf50 LoadProperties, 0x0011b790 SaveProperties: the sky keys,
// then MACorporal's.
TEST_F(SkyFixture, MASky2Properties) {
    MASky2 sky;
    moe::PropertyBag bag;
    bag.set("SkyTerrainSkyScale", Variant::makeVec3(Vec3{440.0f, 450.0f, 440.0f}));
    bag.set("SkyTerrainSkyOffset", Variant::makeVec3(Vec3{0.0f, -60.0f, 0.0f}));
    bag.set("SkyFogColorRed", Variant::makeUInt8(49));
    bag.set("SkyFogColorGreen", Variant::makeUInt8(74));
    bag.set("SkyFogColorBlue", Variant::makeUInt8(100));
    bag.set("SkyFogOn", Variant::makeInt32(1));
    bag.set("SkyFogStart", Variant::makeFloat(505.0f));
    bag.set("SkyFogEnd", Variant::makeFloat(506.0f));
    bag.set("SkyMotionSpeed", Variant::makeFloat(0.0f));
    bag.set("SkyWindDirection", Variant::makeVec3(Vec3{0.0f, 0.0f, 1.0f}));
    bag.set("SkyWindSpeed", Variant::makeFloat(2.0f));
    bag.set("Corporal3DObj", Variant::makeString("\\sky.node"));
    ASSERT_TRUE(sky.loadProperties(bag));
    EXPECT_EQ(sky.skyScale(), (Vec3{440.0f, 450.0f, 440.0f}));
    EXPECT_EQ(sky.offset(), (Vec3{0.0f, -60.0f, 0.0f}));
    EXPECT_EQ(sky.fogColour(), (std::array<std::uint8_t, 4>{100, 74, 49, 0x00}));
    EXPECT_TRUE(sky.fogOn());
    EXPECT_EQ(sky.fogStart(), 505.0f);
    EXPECT_EQ(sky.fogEnd(), 506.0f);
    EXPECT_EQ(sky.motionSpeed(), 0.0f);
    EXPECT_EQ(sky.windDirection(), (Vec3{0.0f, 0.0f, 1.0f}));
    EXPECT_EQ(sky.windSpeed(), 2.0f);
    EXPECT_EQ(sky.modelPath(), "\\sky.node") << "MACorporal's keys too";

    moe::PropertyBag out;
    ASSERT_TRUE(sky.saveProperties(out));
    EXPECT_EQ(out.get("SkyFogColorRed", Variant()).asUInt8(), 49);
    EXPECT_EQ(out.get("SkyFogColorBlue", Variant()).asUInt8(), 100);
    EXPECT_EQ(out.get("SkyWindSpeed", Variant()).asFloat(), 2.0f);
    EXPECT_EQ(out.get("Corporal3DObj", Variant()).asString(), "\\sky.node");

    MASky2 copy;
    copy.copyFrom(sky, true);
    EXPECT_EQ(copy.fogColour(), sky.fogColour());
    EXPECT_EQ(copy.skyScale(), sky.skyScale());
    EXPECT_EQ(copy.windSpeed(), 2.0f);
}

// MA 0x0011be80 MASky2::Validate: one per library.
TEST_F(SkyFixture, MASky2Validate) {
    MoeEntity* root = make("MARoot");
    m_library->setRoot(root);
    MoeEntity* group = make("MAGroup", root); // MACorporal's parent rule
    auto* sky = static_cast<MASky2*>(make("MASky2", group));
    std::string error;
    EXPECT_TRUE(sky->validate(nullptr, error)) << error;
    make("MASky2", group);
    EXPECT_FALSE(sky->validate(nullptr, error));
    EXPECT_EQ(error, "Only one MASky2 can exist in the database");
}

// MA 0x0011b030 MASky2::CreateSkyNode (its LoadModel), through MACorporal's
// Activate: no model path, no node and true; a model that cannot be made (no
// scene manager here) destroys the node again and fails the activation. The
// node with a model is checked on the retail sky (test_retail_sky.cpp).
// MA 0x0011adb0 MASky2::Update: no node, nothing but MAEntity's.
TEST_F(SkyFixture, MASky2CreatesItsSkyNode) {
    makeRenderer();
    auto* none = static_cast<MASky2*>(make("MASky2"));
    EXPECT_TRUE(none->activate());
    EXPECT_EQ(none->sceneNode(), nullptr);
    none->update(25);
    none->updateSkyTransform();

    auto* sky = static_cast<MASky2*>(make("MASky2"));
    moe::PropertyBag bag;
    bag.set("Corporal3DObj", Variant::makeString("\\sky.node"));
    bag.set("SkyWindDirection", Variant::makeVec3(Vec3{0.0f, 2.0f, 0.0f}));
    sky->loadProperties(bag);
    EXPECT_FALSE(sky->activate());
    EXPECT_EQ(sky->sceneNode(), nullptr);
    EXPECT_EQ(sky->skyNode(), nullptr);
    EXPECT_EQ(sky->windDirection(), (Vec3{0.0f, 2.0f, 0.0f})) << "the settings were not handed over";
}
