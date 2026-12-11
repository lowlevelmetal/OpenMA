// Unit E10: the switch nodes, the facing node, the light nodes and their
// glows (docs/parity/E10-scene-node-types.md). Each test names the original
// function whose rule it checks; the reference values are computed from the
// listing's operations by hand.
#include "TestData.h"
#include "core/X87.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/scene/CameraNode.h"
#include "engine/scene/FacingNode.h"
#include "engine/scene/LightGlow.h"
#include "engine/scene/LightNode.h"
#include "engine/scene/SceneRenderer.h"
#include "engine/scene/SwitchNode.h"
#include "engine/spatial/BoundingVolume.h"
#include "engine/spatial/DummySDS.h"
#include "engine/spatial/Frustum.h"
#include "fmt/IniFile.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;
using namespace ma::engine::node_flags;

namespace {

// The engine's INI files end their lines with CR LF (IniFile::Parse splits on CR).
fmt::IniFile iniOf(std::string_view lines, std::string_view section) {
    std::string text;
    for (char c : lines) {
        if (c == '\n')
            text += '\r';
        text += c;
    }
    fmt::IniFile ini;
    ini.parse(test::bytesOf(text));
    EXPECT_TRUE(ini.findSection(section));
    return ini;
}

SceneNode* child(std::string_view name) {
    auto* node = new SceneNode();
    node->setName(name);
    return node;
}

// A LOD switch with `count` children and the given distances.
SwitchLODNode* lodSwitch(int count, float first, float last, float hysteresis) {
    auto* lod = new SwitchLODNode();
    lod->setDistances(first, last, hysteresis);
    for (int i = 0; i < count; ++i)
        lod->addChild(child("lod" + std::to_string(i)));
    return lod;
}

// What MA 0x00057bd0 stores: first² and the squares of 1 / (1/first - (i /
// (n - 2)) (1/first - 1/last)), each product and quotient at 53 bits, the
// three locals rounded to float.
std::vector<float> referenceThresholds(int children, float first, float last) {
    std::vector<float> t;
    const int count = children - 1;
    if (count > 0)
        t.push_back(static_cast<float>(static_cast<double>(first) * first));
    if (count > 1) {
        const float inverseFirst = static_cast<float>(1.0 / first);
        const float range = static_cast<float>(inverseFirst - 1.0 / last);
        const float steps = static_cast<float>(count - 1);
        for (int i = 1; i < count; ++i) {
            const double d = 1.0 / (inverseFirst - (static_cast<double>(i) / steps) * range);
            t.push_back(static_cast<float>(d * d));
        }
    }
    return t;
}

const Frustum kNoFrustum{};

} // namespace

// MA 0x000581b0 SwitchNode::SwitchNode, MA 0x00057de0 SwitchLODNode::SwitchLODNode
TEST(SwitchNodes, ConstructorsSetTypeNameAndDefaults) {
    SwitchNode basic;
    EXPECT_EQ(basic.type(), SceneNodeType::SwitchBasic);
    EXPECT_EQ(basic.name(), "Switch");
    EXPECT_EQ(basic.selected(), -1);
    SwitchLODNode lod;
    EXPECT_EQ(lod.type(), SceneNodeType::SwitchLod);
    EXPECT_EQ(lod.name(), "SwitchLOD");
    EXPECT_TRUE(lod.enabled());
    EXPECT_EQ(lod.firstSwitch(), 40.0f);
    EXPECT_EQ(lod.lastSwitch(), 300.0f);
    EXPECT_EQ(lod.hysteresis(), 0.1f);
    void* item = nullptr;
    ASSERT_TRUE(lod.getInterface(1, &item));
    EXPECT_EQ(item, static_cast<RenderItem*>(&lod));
    EXPECT_FALSE(lod.getInterface(2, &item));
}

// MA 0x00058080, 0x000580b0, 0x000580f0: mode 1 gives only the selected
// child, mode 2 all of them. MA 0x00058150 Select, MA 0x00057fb0
// SetActiveFlag, MA 0x00058020 AddChild.
TEST(SwitchNodes, ActiveChildrenAreTheSelectedOneAndCarryBit14) {
    auto* sw = new SwitchNode();
    SceneNode* a = child("a");
    SceneNode* b = child("b");
    SceneNode* grandchild = child("b1");
    b->addChild(grandchild);
    b->setFlags(b->flags() | kActiveInSwitch);
    sw->addChild(a);
    sw->addChild(b);
    EXPECT_EQ(b->flags() & kActiveInSwitch, 0u); // AddChild clears it
    EXPECT_EQ(sw->childCount(kActiveChildren), 0);
    EXPECT_EQ(sw->childCount(kAllChildren), 2);
    EXPECT_EQ(sw->childCount(3), 0);

    ChildIterator it = 0;
    sw->childBegin(it, kActiveChildren);
    EXPECT_EQ(sw->childNext(it, kActiveChildren), nullptr);

    sw->select(1);
    EXPECT_EQ(sw->selected(), 1);
    EXPECT_NE(b->flags() & kActiveInSwitch, 0u);
    EXPECT_NE(grandchild->flags() & kActiveInSwitch, 0u);
    EXPECT_EQ(a->flags() & kActiveInSwitch, 0u);
    EXPECT_EQ(sw->childCount(kActiveChildren), 1);
    sw->childBegin(it, kActiveChildren);
    EXPECT_EQ(sw->childNext(it, kActiveChildren), b);
    EXPECT_EQ(sw->childNext(it, kActiveChildren), nullptr);
    sw->childBegin(it, kAllChildren);
    EXPECT_EQ(sw->childNext(it, kAllChildren), a);
    EXPECT_EQ(sw->childNext(it, kAllChildren), b);
    EXPECT_EQ(sw->childNext(it, kAllChildren), nullptr);

    sw->select(0);
    EXPECT_EQ(b->flags() & kActiveInSwitch, 0u);
    EXPECT_EQ(grandchild->flags() & kActiveInSwitch, 0u);
    EXPECT_NE(a->flags() & kActiveInSwitch, 0u);
    // Selecting the same index again changes nothing.
    a->setFlags(a->flags() & ~kActiveInSwitch);
    sw->select(0);
    EXPECT_EQ(a->flags() & kActiveInSwitch, 0u);
    sw->destroyTree();
}

// MA 0x00057bd0 SwitchLODNode::BuildThresholds, through MA 0x00057d40
// AddChild: one threshold less than there are children.
TEST(SwitchNodes, LodThresholdsAreEvenlySpacedInInverseDistance) {
    for (int n = 0; n <= 6; ++n) {
        SwitchLODNode* lod = lodSwitch(n, 40.0f, 300.0f, 0.1f);
        EXPECT_EQ(lod->thresholds(), referenceThresholds(n, 40.0f, 300.0f)) << n;
        EXPECT_EQ(lod->selected(), n == 0 ? -1 : 0) << n;
        lod->destroyTree();
    }
    // The infantry's switches (scene.md 4.7): 100 and 250 with three LODs.
    SwitchLODNode* infantry = lodSwitch(3, 100.0f, 250.0f, 0.1f);
    ASSERT_EQ(infantry->thresholds().size(), 2u);
    EXPECT_EQ(infantry->thresholds()[0], 10000.0f);
    EXPECT_NEAR(infantry->thresholds()[1], 62500.0f, 0.01f);
    infantry->destroyTree();
}

// MA 0x00057d80 SwitchLODNode::LoadExtra: the keys are optional.
TEST(SwitchNodes, LodLoadExtraReadsTheDistances) {
    auto* lod = new SwitchLODNode();
    lod->addChild(child("a"));
    lod->addChild(child("b"));
    lod->addChild(child("c"));
    fmt::IniFile ini = iniOf("[n]\nfirst_switch = 100\nlast_switch = 250\n", "[n]");
    EXPECT_TRUE(lod->loadExtra(ini, 2.0f));
    EXPECT_EQ(lod->firstSwitch(), 100.0f);
    EXPECT_EQ(lod->lastSwitch(), 250.0f);
    EXPECT_EQ(lod->hysteresis(), 0.1f);
    EXPECT_EQ(lod->thresholds(), referenceThresholds(3, 100.0f, 250.0f));
    lod->destroyTree();
}

// MA 0x000579f0 SwitchLODNode::SelectLOD: d² against (1 + h) t; a step back
// to a nearer LOD only below (1 - h) t; outside the last threshold the last
// child.
TEST(SwitchNodes, LodSelectionUsesSquaredDistanceWithHysteresis) {
    SwitchLODNode* lod = lodSwitch(3, 100.0f, 250.0f, 0.1f);
    lod->updateTransforms(true); // world position (0, 0, 0)
    const auto at = [&](float x) {
        lod->prepare(kNoFrustum, Vec3{x, 0.0f, 0.0f});
        return lod->selected();
    };
    EXPECT_EQ(at(10.0f), 0);
    // Up to sqrt(1.1) * 100 the near LOD stays.
    EXPECT_EQ(at(104.0f), 0);
    EXPECT_EQ(at(105.0f), 1);
    // Coming back, it stays the middle one down to sqrt(0.9) * 100.
    EXPECT_EQ(at(96.0f), 1);
    EXPECT_EQ(at(94.0f), 0);
    EXPECT_EQ(at(200.0f), 1);
    EXPECT_EQ(at(263.0f), 2);
    EXPECT_EQ(at(240.0f), 2);
    EXPECT_EQ(at(236.0f), 1);
    // From the far LOD a jump to the near band selects the near one.
    EXPECT_EQ(at(300.0f), 2);
    EXPECT_EQ(at(50.0f), 0);
    // Disabled, nothing changes.
    lod->setEnabled(false);
    EXPECT_EQ(at(400.0f), 0);
    lod->destroyTree();
}

// OpenMA (frame rate, PLAN 4.11): the LOD is chosen by the game frame's
// prepare pass (SceneRenderer::prepareView, at RenderScene's place) from the
// camera node's position; a drawn frame between game frames culls and draws
// without choosing, so what the game reads (the selected child, bit 14) does
// not depend on the display rate.
TEST(SwitchNodes, LodIsChosenByTheGameFrameNotADrawnFrame) {
    mgD3DRenderer d3d; // unit E03, not initialised
    SceneRenderer renderer(nullptr, &d3d);
    DummySDS sds;
    SceneNode root;
    CameraNode camera(nullptr); // no renderer camera: a frustum of no planes
    SwitchLODNode* lod = lodSwitch(3, 100.0f, 250.0f, 0.1f);
    lod->updateTransforms(true);
    sds.insert(lod, lod->worldSphere().center, lod->worldSphere().radius, kSdsStatic);
    camera.setPosition({300, 0, 0});
    EXPECT_TRUE(renderer.prepareView(&sds, &camera));
    EXPECT_EQ(lod->selected(), 2);
    camera.setPosition({10, 0, 0});
    SceneRenderer::setPrepareItems(false);
    EXPECT_TRUE(renderer.renderView(&root, &sds, &camera));
    SceneRenderer::setPrepareItems(true);
    EXPECT_EQ(lod->selected(), 2) << "a drawn frame chooses nothing";
    EXPECT_TRUE(renderer.prepareView(&sds, &camera));
    EXPECT_EQ(lod->selected(), 0);
    EXPECT_NE(lod->children()[0]->flags() & kActiveInSwitch, 0u);
    lod->destroyTree();
}

// OpenMA (frame rate, PLAN 4.11): a child a switch selects again was not
// updated while another was shown, so its matrices are those of its last
// selection. Select's update puts it where it is now, and that is where the
// drawn frames start: the first blend goes from there to the next game frame,
// not from where the child was left (a person's near LOD shown again after it
// ran a few metres as its far one).
TEST(SwitchNodes, ANewlySelectedChildIsDrawnFromWhereItIsNow) {
    auto* carrier = new SceneNode(); // the moving model the LOD switch is part of
    SwitchLODNode* lod = lodSwitch(2, 100.0f, 250.0f, 0.1f);
    SceneNode* part = child("part");
    lod->children()[0]->addChild(part);
    carrier->addChild(lod);
    carrier->updateTransforms(true);
    lod->select(1); // the far one while the carrier runs 6 m
    SceneNode::finishGameFrame();
    for (int frame = 1; frame <= 3; ++frame) {
        carrier->setPosition({2.0f * static_cast<float>(frame), 0.0f, 0.0f});
        carrier->updateTransforms(false);
        SceneNode::finishGameFrame();
    }
    EXPECT_EQ(part->world().m[3][0], 0.0f) << "not updated while not selected";
    // The prepare pass after the game frame selects the near one again.
    lod->select(0);
    EXPECT_EQ(part->world().m[3][0], 6.0f);
    EXPECT_EQ(part->drawWorld(0.5f).m[3][0], 6.0f) << "the drawn frames before the next game frame";
    // The next game frame moves the carrier 2 m: the drawn frames blend 6 to 8.
    carrier->setPosition({8.0f, 0.0f, 0.0f});
    carrier->updateTransforms(false);
    SceneNode::finishGameFrame();
    EXPECT_EQ(part->previousWorld().m[3][0], 6.0f);
    EXPECT_FLOAT_EQ(part->drawWorld(0.5f).m[3][0], 7.0f);
    EXPECT_FLOAT_EQ(lod->children()[0]->drawWorld(0.5f).m[3][0], 7.0f);
    carrier->destroyTree();
}

// MA 0x00057ad0 SwitchLODNode::CopyFrom, MA 0x00057eb0 Clone
TEST(SwitchNodes, LodCloneCopiesDistancesAndThresholds) {
    SwitchLODNode* lod = lodSwitch(4, 30.0f, 120.0f, 0.2f);
    lod->select(2);
    SceneNode* copy = lod->cloneTree();
    ASSERT_NE(copy, nullptr);
    auto* lodCopy = static_cast<SwitchLODNode*>(copy);
    EXPECT_EQ(lodCopy->type(), SceneNodeType::SwitchLod);
    EXPECT_EQ(lodCopy->firstSwitch(), 30.0f);
    EXPECT_EQ(lodCopy->lastSwitch(), 120.0f);
    EXPECT_EQ(lodCopy->hysteresis(), 0.2f);
    EXPECT_EQ(lodCopy->thresholds(), lod->thresholds());
    EXPECT_EQ(lodCopy->children().size(), 4u);
    lod->destroyTree();
    copy->destroyTree();
}

// MA 0x000582e0 FacingNode::FacingNode, MA 0x00058470 SetRotation
TEST(FacingNodes, NeitherCollidesNorCastsAShadowAndRemembersARotation) {
    FacingNode facing(nullptr);
    EXPECT_EQ(facing.type(), SceneNodeType::Facing);
    EXPECT_EQ(facing.flags() & (kCollidable | kCastsShadow), 0u);
    EXPECT_EQ(facing.facingFlags(), 0u);
    Transform t;
    t.setEuler(0.0f, 0.0f, 0.5f);
    facing.setRotation(t);
    EXPECT_EQ(facing.facingFlags(), FacingNode::kRotationSet);
    EXPECT_NE(facing.flags() & kTransformSet, 0u);
}

// MA 0x0005b9e0 LightNode::LightNode and the four kinds' constructors and
// slot 47.
TEST(LightNodes, ConstructorsSetKindNameAndTheSphereVolume) {
    DirectionalLightNode directional(nullptr);
    PointLightNode point(nullptr);
    SpotLightNode spot(nullptr);
    FakeLightNode fake(nullptr);
    EXPECT_EQ(directional.kind(), 2);
    EXPECT_EQ(point.kind(), 3);
    EXPECT_EQ(spot.kind(), 4);
    EXPECT_EQ(fake.kind(), 5);
    EXPECT_EQ(directional.name(), "Directional light");
    EXPECT_EQ(point.name(), "Point light");
    EXPECT_EQ(spot.name(), "Spot light");
    EXPECT_EQ(fake.name(), "Fake light");
    for (const LightNode* light :
         {static_cast<const LightNode*>(&directional), static_cast<const LightNode*>(&point)}) {
        EXPECT_EQ(light->type(), SceneNodeType::Light);
        EXPECT_EQ(light->flags() & kCollidable, 0u);
        ASSERT_NE(light->volume(), nullptr);
        EXPECT_EQ(light->volume()->kind(), VolumeKind::Sphere);
        EXPECT_EQ(light->glow(), nullptr);
        EXPECT_FALSE(light->castsLightmap());
    }
    void* item = nullptr;
    ASSERT_TRUE(point.getInterface(1, &item));
    EXPECT_EQ(item, static_cast<RenderItem*>(&point));
    ASSERT_TRUE(point.getInterface(2, &item));
    EXPECT_EQ(item, static_cast<LightItem*>(&point));
    EXPECT_FALSE(point.getInterface(3, &item));
    EXPECT_TRUE(point.isTransparent());
}

// MA 0x0005bd40 LightNode::LoadExtra, MA 0x00057250 PointLightNode::LoadExtra,
// MA 0x0005bea0 SetOn, MA 0x0005b680 LoadLightmapParams without the key.
TEST(LightNodes, PointLightLoadsOnColorRadiusAndDefaultLightmap) {
    PointLightNode light(nullptr);
    fmt::IniFile ini = iniOf("[l]\nlight_on = true\nlight_color = 255, 128, 0\nlight_radius = 12\n", "[l]");
    ASSERT_TRUE(light.loadExtra(ini, 2.0f));
    EXPECT_EQ(light.flags() & (kVisible | kTraverse), kVisible | kTraverse);
    // On, without a glow: the defaults, black colours.
    EXPECT_TRUE(light.castsLightmap());
    EXPECT_EQ(light.lightmapMinHeight(), 2.0f);
    EXPECT_EQ(light.lightmapMaxHeight(), 30.0f);
    EXPECT_EQ(light.lightmapMinRadius(), 8.0f);
    EXPECT_EQ(light.lightmapMaxRadius(), 48.0f);
    for (int i = 0; i < 4; ++i) {
        EXPECT_EQ(light.lightmapMinColor()[i], 0) << i;
        EXPECT_EQ(light.lightmapMaxColor()[i], 0) << i;
    }

    PointLightNode off(nullptr);
    fmt::IniFile offIni = iniOf("[l]\nlight_on = false\nlight_color = 1, 2, 3\nlight_radius = 1\n", "[l]");
    ASSERT_TRUE(off.loadExtra(offIni, 2.0f));
    EXPECT_EQ(off.flags() & (kVisible | kTraverse), 0u);
    EXPECT_FALSE(off.castsLightmap());

    // light_on, light_color and light_radius are required.
    for (std::string_view text : {"[l]\nlight_color = 1, 2, 3\nlight_radius = 1\n",
                                  "[l]\nlight_on = true\nlight_color = 1, 2\nlight_radius = 1\n",
                                  "[l]\nlight_on = true\nlight_color = 1, 2, 3\n"}) {
        PointLightNode bad(nullptr);
        fmt::IniFile badIni = iniOf(text, "[l]");
        EXPECT_FALSE(bad.loadExtra(badIni, 2.0f)) << text;
    }
}

// MA 0x0005b680 LightNode::LoadLightmapParams with light_lightmap: the
// missing keys default to 5 and grey; a given colour keeps its alpha.
TEST(LightNodes, LightmapKeysDefaultToFiveAndGrey) {
    FakeLightNode light(nullptr);
    fmt::IniFile ini = iniOf("[l]\nlight_lightmap = true\nlight_lightmap_max_radius = 20\n"
                             "light_lightmap_min_color = 10, 20, 30\n",
                             "[l]");
    ASSERT_TRUE(light.loadLightmapParams(ini));
    EXPECT_TRUE(light.castsLightmap());
    EXPECT_EQ(light.lightmapMinRadius(), 5.0f);
    EXPECT_EQ(light.lightmapMaxRadius(), 20.0f);
    EXPECT_EQ(light.lightmapMinHeight(), 5.0f);
    EXPECT_EQ(light.lightmapMaxHeight(), 5.0f);
    // B, G, R, A: the given colour leaves the alpha as it was (0).
    EXPECT_EQ(light.lightmapMinColor()[0], 30);
    EXPECT_EQ(light.lightmapMinColor()[1], 20);
    EXPECT_EQ(light.lightmapMinColor()[2], 10);
    EXPECT_EQ(light.lightmapMinColor()[3], 0);
    EXPECT_EQ(light.lightmapMaxColor()[0], 0x80);
    EXPECT_EQ(light.lightmapMaxColor()[1], 0x80);
    EXPECT_EQ(light.lightmapMaxColor()[2], 0x80);
    EXPECT_EQ(light.lightmapMaxColor()[3], 0xff);

    // light_lightmap = false changes nothing.
    FakeLightNode off(nullptr);
    fmt::IniFile offIni = iniOf("[l]\nlight_lightmap = false\n", "[l]");
    ASSERT_TRUE(off.loadLightmapParams(offIni));
    EXPECT_FALSE(off.castsLightmap());
    EXPECT_EQ(off.lightmapMinHeight(), 0.0f);
}

// MA 0x0005c080 LightGlow::LightGlow, MA 0x0005bf10, MA 0x0005c4f0 Load
// without a renderer (the map is not found), MA 0x0005bec0.
TEST(LightGlows, DefaultsRadiusAndTheSharedShader) {
    {
        LightGlow glow;
        EXPECT_FALSE(glow.enabled());
        EXPECT_EQ(glow.scale(), 1.0f);
        EXPECT_EQ(glow.maxScale(), 3.0f);
        EXPECT_EQ(glow.radius(), 0.0f);
        std::uint8_t c[4] = {1, 1, 1, 1};
        glow.color(c);
        EXPECT_EQ(c[0], 0x80);
        EXPECT_EQ(c[1], 0x80);
        EXPECT_EQ(c[2], 0x80);
        ASSERT_NE(LightGlow::sharedShader(), nullptr);
        EXPECT_EQ(LightGlow::sharedShader()->refCount(), 1);
        {
            LightGlow second;
            EXPECT_EQ(LightGlow::sharedShader()->refCount(), 2);
        }
        EXPECT_EQ(LightGlow::sharedShader()->refCount(), 1);

        fmt::IniFile ini = iniOf("[l]\nlight_glow_dynamic = true\nlight_glow_maxscale = 4\n"
                                 "light_glow_radius = 2.5\nlight_glow_map = \"glow.tif\"\n"
                                 "light_glow_color = 10, 20, 30\n",
                                 "[l]");
        EXPECT_FALSE(glow.load(ini, 2.0f, nullptr));
        EXPECT_FALSE(glow.enabled());
        EXPECT_TRUE(glow.dynamic());
        EXPECT_FALSE(glow.facing());
        EXPECT_EQ(glow.maxScale(), 4.0f);
        EXPECT_EQ(glow.radius(), 2.5f);
        glow.color(c);
        EXPECT_EQ(c[0], 30);
        EXPECT_EQ(c[1], 20);
        EXPECT_EQ(c[2], 10);
        EXPECT_EQ(c[3], 0x80);
        EXPECT_EQ(glow.maxRadius(), 10.0);
    }
    // The last glow released the shader.
    EXPECT_EQ(LightGlow::sharedShader(), nullptr);
}

// MA 0x0005c7a0 LightGlowShader::SetColor: each byte * (1 / 255.0f).
TEST(LightGlows, ShaderColourIsTheBytesOverTwoFiftyFive) {
    LightGlowShader shader;
    shader.setColor(0x80ff4000u); // A 0x80, R 0xff, G 0x40, B 0
    EXPECT_EQ(shader.color()[0], static_cast<float>(255.0 * 0.003921569f));
    EXPECT_EQ(shader.color()[1], static_cast<float>(64.0 * 0.003921569f));
    EXPECT_EQ(shader.color()[2], 0.0f);
    EXPECT_EQ(shader.color()[3], static_cast<float>(128.0 * 0.003921569f));
    EXPECT_EQ(shader.fvf(), 0x1001u);
}

// MA 0x0005bc90 (named LightNode::UpdateGlowBounds) through MA 0x0005bea0
// SetOn and MA 0x0005bd40 LoadExtra: no glow leaves the default sphere;
// a glow that does not load is deleted.
TEST(LightNodes, WithoutAGlowTheVolumeKeepsItsRadiusAndABadGlowIsDeleted) {
    FakeLightNode light(nullptr);
    fmt::IniFile ini = iniOf("[l]\nlight_on = true\nlight_color = 1, 2, 3\n", "[l]");
    ASSERT_TRUE(light.loadExtra(ini, 2.0f));
    // Without a glow the volume keeps its default radius.
    const auto* volume = static_cast<const SphereVolume*>(light.volume());
    EXPECT_EQ(volume->local().radius, 0.0002f);
    // A glow that failed to load is deleted (MA 0x0005bd40).
    FakeLightNode glowing(nullptr);
    fmt::IniFile glowIni = iniOf("[l]\nlight_on = true\nlight_color = 1, 2, 3\nlight_glow = true\n"
                                 "light_glow_radius = 3\nlight_glow_map = \"g.tif\"\n",
                                 "[l]");
    EXPECT_FALSE(glowing.loadExtra(glowIni, 2.0f));
    EXPECT_EQ(glowing.glow(), nullptr);
}
