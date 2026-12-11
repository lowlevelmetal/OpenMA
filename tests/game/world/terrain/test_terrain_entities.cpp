// Unit G17's terrain entities without game data (docs/parity/G17-terrain.md):
// MATerrain's constructor, properties, creation order, globals and samplers,
// its validation and parents; MATerrainInfo's layers, channels and effects;
// the zone layers' bitfields and the world sampler's truncation and edge
// acceptance. Each test names the original function whose rule it checks.
#include "TerrainEntityTestSupport.h"
#include "core/Pending.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/terrain/Terrain.h"
#include "engine/terrain/TerrainSceneNode.h"
#include "game/world/WorldTestSupport.h"
#include "game/world/terrain/MATerrain.h"
#include "game/world/terrain/MATerrainInfo.h"
#include "game/world/terrain/TerrainLayer.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

#include <bit>
#include <cstdint>
#include <string>
#include <string_view>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::MoeEntity;
using engine::MoeEntityLibrary;
using moe::Variant;

namespace {

class TerrainEntities : public game::test::WorldTest {
protected:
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

    // A level's terrain: 17 x 17 samples (16 quads) at spacing 4 (64 m),
    // 8 quads per cell; the height of sample (x, j) is the byte x + j.
    static moe::PropertyBag terrainBag() {
        moe::PropertyBag bag;
        bag.set("TerrainWorldScale", Variant::makeFloat(4.0f));
        bag.set("TerrainCellSize", Variant::makeInt32(8));
        bag.set("TerrainMinHeight", Variant::makeFloat(0.0f));
        bag.set("TerrainMaxHeight", Variant::makeFloat(255.0f));
        bag.set("TerrainDetailMult", Variant::makeFloat(16.0f));
        bag.set("TerrainDetailBlend", Variant::makeFloat(0.5f));
        bag.set("TerrainDetailModulate", Variant::makeInt32(1));
        bag.set("TerrainBaseMap", Variant::makeString("Terrain\\Base.tif"));
        bag.set("TerrainHeight Field", Variant::makeBlob(terrain_test::makeHeightField(17, [](int x, int j) {
                    return static_cast<std::uint8_t>(x + j);
                })));
        return bag;
    }

    // The zone layer "Impassable": 32 x 32 pixels (pitch 64: a row's end is
    // the next row's start), pixel (x, y) = y * 256 + x; the channels Shallow
    // Water (the low nibble) and Impassable - All (bits 4-7).
    static moe::PropertyBag infoBag() {
        moe::PropertyBag bag;
        bag.set("nTextures", Variant::makeInt32(1));
        bag.set("TextureName0", Variant::makeString("Impassable"));
        bag.set("ImpassablenUsedBits", Variant::makeInt32(8));
        bag.set("ImpassableBitmap", Variant::makeBlob(terrain_test::makeZoneBitmap(32, 32, [](int x, int y) {
                    return static_cast<std::uint16_t>(y * 256 + x);
                })));
        bag.set("ImpassablenBitfields", Variant::makeInt32(2));
        bag.set("ImpassableBF0Name", Variant::makeString("Shallow Water"));
        bag.set("ImpassableBF0Mask", Variant::makeUInt32(0x0f));
        bag.set("ImpassableBF0Shift", Variant::makeInt32(0));
        bag.set("ImpassableBF0NBits", Variant::makeInt32(4));
        bag.set("ImpassableBF0Color0", Variant::makeColour(0x11223344));
        bag.set("ImpassableBF0Color1", Variant::makeColour(0x55667788));
        bag.set("ImpassableBF0Spread", Variant::makeBool(true));
        bag.set("ImpassableBF1Name", Variant::makeString("impassable - all")); // found without case
        bag.set("ImpassableBF1Mask", Variant::makeUInt32(0xf0));
        bag.set("ImpassableBF1Shift", Variant::makeInt32(4));
        return bag;
    }

    void TearDown() override {
        if (m_terrain != nullptr)
            m_terrain->onRemove();
        WorldTest::TearDown();
    }

    MATerrain* activeTerrain() {
        MoeEntity* root = make<MoeEntity>("MARoot");
        m_lib.setRoot(root);
        m_terrain = make<MATerrain>("MATerrain", root);
        EXPECT_TRUE(m_terrain->loadProperties(terrainBag()));
        EXPECT_TRUE(m_terrain->activate());
        return m_terrain;
    }

    MoeEntityLibrary m_lib;
    MATerrain* m_terrain = nullptr;
};

} // namespace

// MA 0x000debc0 MATerrain::MATerrain, MA 0x000de5d0
TEST_F(TerrainEntities, TerrainConstructor) {
    MATerrain t;
    EXPECT_EQ(t.sampleSpacing(), 4.0f);
    EXPECT_EQ(t.minHeight(), -20.0f);
    EXPECT_EQ(t.maxHeight(), 100.0f);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(t.detailBlend()), 0x3ea8f5c3u);
    EXPECT_EQ(t.detailMultiplier(), 32.0f);
    EXPECT_FALSE(t.detailModulate());
    EXPECT_EQ(t.cellVerts(), 32);
    EXPECT_EQ(t.byte80(), 1);
    EXPECT_TRUE(t.isCollidable());
    EXPECT_TRUE(t.hasFlag(engine::moe_flag::Group));
    EXPECT_FALSE(t.hasFlag(engine::moe_flag::Templated));
    EXPECT_FALSE(t.hasFlag(engine::moe_flag::SetLike));
    EXPECT_EQ(std::string_view(t.typeName()), "Terrain");
    EXPECT_EQ(t.sceneNode(), nullptr);
    EXPECT_EQ(t.ownTerrain(), nullptr);
}

// MA 0x000dfc90 MATerrain::LoadProperties: the settings are kept and nothing
// reaches the engine before Activate; MA 0x000df550 SaveProperties.
TEST_F(TerrainEntities, TerrainPropertiesBeforeActivation) {
    MATerrain t;
    ASSERT_TRUE(t.loadProperties(terrainBag()));
    EXPECT_EQ(t.sampleSpacing(), 4.0f);
    EXPECT_EQ(t.cellVerts(), 8);
    EXPECT_EQ(t.minHeight(), 0.0f);
    EXPECT_EQ(t.maxHeight(), 255.0f);
    EXPECT_EQ(t.detailMultiplier(), 16.0f);
    EXPECT_EQ(t.detailBlend(), 0.5f);
    EXPECT_TRUE(t.detailModulate());
    EXPECT_EQ(t.baseMapName(), "Terrain\\Base.tif");
    EXPECT_EQ(t.detailMapName(), "");
    ASSERT_NE(t.heightBitmap(), nullptr); // kept until a terrain exists
    EXPECT_EQ(t.heightBitmap()->width, 17u);
    EXPECT_EQ(MATerrain::terrain(), nullptr);

    // Missing keys keep the current values.
    MATerrain u;
    ASSERT_TRUE(u.loadProperties(moe::PropertyBag{}));
    EXPECT_EQ(u.sampleSpacing(), 4.0f);
    EXPECT_EQ(u.cellVerts(), 32);
    EXPECT_EQ(u.heightBitmap(), nullptr);

    moe::PropertyBag saved;
    ASSERT_TRUE(t.saveProperties(saved));
    EXPECT_EQ(saved.get("TerrainCellSize", Variant()).type(), moe::VariantType::Int32);
    EXPECT_EQ(saved.get("TerrainCellSize", Variant()).asInt32(), 8);
    EXPECT_EQ(saved.get("TerrainDetailModulate", Variant()).asInt32(), 1);
    EXPECT_EQ(saved.get("TerrainBaseMap", Variant()).asString(), "Terrain\\Base.tif");
    // No terrain global: no height field saved.
    EXPECT_EQ(saved.find(moe::PropertyBag::hashKey("TerrainHeight Field")), nullptr);
}

// MA 0x000dea40 MATerrain::Activate, MA 0x000de8a0 ApplySettings, MA
// 0x000de500 ApplyHeightBitmap, MA 0x000de640 (OnRemove).
TEST_F(TerrainEntities, ActivateMakesTheTerrainInOrder) {
    MATerrain* t = activeTerrain();
    engine::Terrain* terrain = MATerrain::terrain();
    ASSERT_NE(terrain, nullptr);
    EXPECT_EQ(terrain, t->ownTerrain());
    EXPECT_EQ(MATerrain::instance(), t);
    ASSERT_NE(t->sceneNode(), nullptr);
    EXPECT_EQ(t->sceneNode()->terrain(), terrain);
    EXPECT_EQ(t->sceneNode()->owner(), static_cast<MoeEntity*>(t));
    EXPECT_TRUE(terrain->isLit());
    EXPECT_NE(terrain->flags() & engine::Terrain::kInitialized, 0u);
    EXPECT_NE(terrain->flags() & engine::Terrain::kDetailModulate, 0u);
    EXPECT_EQ(terrain->sampleSpacing(), 4.0);
    EXPECT_EQ(terrain->cellVerts(), 8);
    EXPECT_EQ(terrain->detailMultiplier(), 16.0f);
    EXPECT_EQ(terrain->detailBlend(), 0.5f);
    EXPECT_EQ(terrain->quadsX(), 16);
    EXPECT_EQ(terrain->quadsZ(), 16);
    // The bitmap went to the terrain; the cells are the samples over the
    // cell size (17 / 8).
    EXPECT_EQ(t->heightBitmap(), nullptr);
    EXPECT_EQ(t->cellsX(), 2);
    EXPECT_EQ(t->cellsZ(), 2);

    // A second activation makes nothing new (MA 0x00387d28).
    EXPECT_TRUE(t->activate());
    EXPECT_EQ(MATerrain::terrain(), terrain);

    t->onRemove();
    EXPECT_EQ(MATerrain::terrain(), nullptr);
    EXPECT_EQ(t->ownTerrain(), nullptr);
    EXPECT_EQ(t->sceneNode(), nullptr);
    // The entity global is not cleared by OnRemove.
    EXPECT_EQ(MATerrain::instance(), t);
    m_terrain = nullptr;
}

// MA 0x000de590 MATerrain::GetHeight, MA 0x000de970 GetHeightXZ, MA
// 0x000de9d0 GetNormal: the terrain's samplers on a copy, 0 without one.
TEST_F(TerrainEntities, StaticSamplers) {
    Vec3 out{1.0f, 2.0f, 3.0f};
    EXPECT_EQ(MATerrain::getHeight(Vec3{10.0f, 5.0f, 10.0f}), 0.0);
    EXPECT_EQ(MATerrain::getHeightXZ(10.0f, 10.0f), 0.0);
    MATerrain::getNormal(out, Vec3{10.0f, 5.0f, 10.0f});
    EXPECT_EQ(out.x, 0.0f);
    EXPECT_EQ(out.y, 0.0f);
    EXPECT_EQ(out.z, 0.0f);

    activeTerrain();
    engine::Terrain* terrain = MATerrain::terrain();
    for (const Vec3 p : {Vec3{10.0f, 99.0f, 10.0f}, Vec3{33.3f, -4.0f, 17.25f}, Vec3{58.0f, 0.0f, 3.5f}}) {
        const Vec3 before = p;
        Vec3 probe = p;
        const float want = terrain->getHeight(probe);
        EXPECT_EQ(std::bit_cast<std::uint64_t>(MATerrain::getHeight(p)),
                  std::bit_cast<std::uint64_t>(X87{want}));
        EXPECT_EQ(MATerrain::getHeightXZ(p.x, p.z), X87{want});
        EXPECT_EQ(p.y, before.y); // the position is not written
        Vec3 q = p;
        Vec3 n;
        terrain->getHeightAndNormal(q, n);
        MATerrain::getNormal(out, p);
        EXPECT_EQ(out.x, n.x);
        EXPECT_EQ(out.y, n.y);
        EXPECT_EQ(out.z, n.z);
        EXPECT_GT(out.y, 0.0f);
    }
    // Outside the heightfield the normal is (0, 0, 0) (OpenMA).
    MATerrain::getNormal(out, Vec3{-50.0f, 0.0f, -50.0f});
    EXPECT_EQ(out.y, 0.0f);
}

// MA 0x000dee70 MATerrain::Validate
TEST_F(TerrainEntities, Validate) {
    MoeEntity* root = make<MoeEntity>("MARoot");
    m_lib.setRoot(root);
    MoeEntity* group = make<MoeEntity>("MAGroup", root);
    auto* misplaced = make<MATerrain>("MATerrain", group);
    std::string error;
    EXPECT_FALSE(misplaced->validate(nullptr, error));
    EXPECT_EQ(error, "MATerrain parent must be the root node");

    auto* t = make<MATerrain>("MATerrain", root);
    error.clear();
    EXPECT_FALSE(t->validate(nullptr, error)); // two in the library
    EXPECT_EQ(error, "Only one MATerrain can exist in the database");

    misplaced->detach();
    m_lib.destroyEntityTree(*misplaced);
    error.clear();
    EXPECT_TRUE(t->validate(nullptr, error)) << error;

    moe::PropertyBag bag;
    bag.set("TerrainDetailMap 1", Variant::makeString("Terrain\\Detail1.tif"));
    t->loadProperties(bag);
    error.clear();
    EXPECT_FALSE(t->validate(nullptr, error)); // no file manager: nothing exists
    EXPECT_EQ(error, "'Detail Texture 1' file is not found 'Terrain\\Detail1.tif'");
    bag = moe::PropertyBag{};
    bag.set("TerrainBaseMap", Variant::makeString("Terrain\\Base.tif"));
    t->loadProperties(bag);
    error.clear();
    EXPECT_FALSE(t->validate(nullptr, error));
    EXPECT_EQ(error, "'Base Texture' file is not found 'Terrain\\Base.tif'");
}

// MA 0x000de5e0 (the IsValidParent slot): the library's root, without an
// MATerrain child.
TEST_F(TerrainEntities, ValidParent) {
    MoeEntity* root = make<MoeEntity>("MARoot");
    m_lib.setRoot(root);
    MoeEntity* group = make<MoeEntity>("MAGroup", root);
    MATerrain t;
    EXPECT_FALSE(t.isValidParent(nullptr));
    EXPECT_FALSE(t.isValidParent(group));
    EXPECT_TRUE(t.isValidParent(root));
    make<MATerrain>("MATerrain", root);
    EXPECT_FALSE(t.isValidParent(root));
}

// MA 0x0013c1e0 MATerrainInfo::MATerrainInfo, MA 0x0013b9e0, MA 0x0013ba00,
// MA 0x0013ba30 (the zone table 0x0034ccf0)
TEST_F(TerrainEntities, InfoConstructorAndTables) {
    MATerrainInfo info;
    EXPECT_EQ(std::string_view(info.typeName()), "MATerrainInfo");
    const std::string splash = "\\SpecialEffects\\ENV_Splash1_Mech\\Env_Splash1_Mech.cfx";
    for (int c = 0; c < 9; ++c)
        EXPECT_EQ(info.effectPath(c), (c == 3 || c == 5) ? splash : std::string()) << c;
    EXPECT_EQ(info.effectPath(-1), "");
    EXPECT_EQ(info.effectPath(9), "");
    EXPECT_EQ(MATerrainInfo::effectTemplate(-1, 0), 0x68db);
    EXPECT_EQ(MATerrainInfo::effectTemplate(-1, 1), 0x68dc);
    EXPECT_EQ(MATerrainInfo::effectTemplate(3, 0), 0x68dd);
    EXPECT_EQ(MATerrainInfo::effectTemplate(3, 1), 0x68de);
    EXPECT_EQ(MATerrainInfo::effectTemplate(5, 0), 0x68dd);
    EXPECT_EQ(MATerrainInfo::effectTemplate(5, 1), 0x68de);
    EXPECT_EQ(MATerrainInfo::effectTemplate(4, 0), -1);
    EXPECT_EQ(MATerrainInfo::effectTemplate(3, 2), -1);
    EXPECT_EQ(info.channel(0, 0), nullptr);
    EXPECT_EQ(info.isInZone(0, 0, 1.0f, 1.0f), 0u);
    EXPECT_EQ(info.zoneBitsAt(1.0f, 1.0f), 0u);
}

// MA 0x0013c560 MATerrainInfo::LoadProperties, MA 0x00192180, MA 0x0019b300,
// MA 0x0013c370 MATerrainInfo::Activate, MA 0x0013bc00 FindLayer, MA
// 0x00191240 FindBitfield, MA 0x0013b9f0 Get, MA 0x0013ba70.
TEST_F(TerrainEntities, InfoLoadAndActivate) {
    auto* info = make<MATerrainInfo>("MATerrainInfo");
    ASSERT_TRUE(info->loadProperties(infoBag()));
    ASSERT_EQ(info->layers().size(), 1u);
    const TerrainLayer& layer = *info->layers()[0];
    EXPECT_EQ(layer.name(), "Impassable");
    EXPECT_EQ(layer.usedBits(), 8);
    ASSERT_NE(layer.bitmap(), nullptr);
    EXPECT_EQ(layer.bitmap()->width, 32u);
    EXPECT_EQ(layer.bitmap()->pitch, 64u);
    ASSERT_EQ(layer.bitfields().size(), 2u);
    const TerrainBitfield& water = layer.bitfields()[0];
    EXPECT_EQ(water.name, "Shallow Water");
    EXPECT_EQ(water.mask, 0x0fu);
    EXPECT_EQ(water.nBits, 4);
    EXPECT_TRUE(water.spread);
    ASSERT_EQ(water.colours.size(), 2u);
    EXPECT_EQ(water.colours[0], 0x11223344u);
    EXPECT_EQ(water.colours[1], 0x55667788u);
    // Missing keys take the loader's fixed defaults, not the constructor's.
    const TerrainBitfield& all = layer.bitfields()[1];
    EXPECT_EQ(all.nBits, 1);
    EXPECT_FALSE(all.spread);
    EXPECT_EQ(all.colours, (std::vector<std::uint32_t>{0u, 0u}));

    EXPECT_EQ(MATerrainInfo::get(), nullptr);
    ASSERT_TRUE(info->activate());
    EXPECT_EQ(MATerrainInfo::get(), info);
    EXPECT_EQ(info->impassableLayer(), &layer);
    EXPECT_EQ(info->findLayer("IMPASSABLE"), &layer);
    EXPECT_EQ(info->channel(0, MATerrainInfo::ShallowWater), &water);
    EXPECT_EQ(info->channel(0, MATerrainInfo::ImpassableAll), &all);
    EXPECT_EQ(info->channel(0, MATerrainInfo::DeepWater), nullptr);
    EXPECT_EQ(info->channel(1, 0), nullptr);
    EXPECT_EQ(info->channel(0, 9), nullptr);
    EXPECT_EQ(info->defaultEffect(), "\\SpecialEffects\\env_footstep_dust_mech\\env_footstep_dust_mech.cfx");
    EXPECT_EQ(info->effectPath(12), info->defaultEffect());

    // MA 0x0013be60: the singleton goes with the entity.
    info->detach();
    m_lib.destroyEntityTree(*info);
    EXPECT_EQ(MATerrainInfo::get(), nullptr);
}

// MA 0x00191180 TerrainLayer::SampleWorld, MA 0x00191140 ReadBitfield, MA
// 0x0013baa0 IsInZone, MA 0x0013bb00: px = ftol(32 / 64 * x), accepted for
// 0 <= px <= 32 (32 reads the next row's first pixel), no row flip.
TEST_F(TerrainEntities, ZoneSampling) {
    auto* info = make<MATerrainInfo>("MATerrainInfo");
    ASSERT_TRUE(info->loadProperties(infoBag()));
    ASSERT_TRUE(info->activate());
    // Without a terrain nothing is in any zone (OpenMA).
    EXPECT_EQ(info->zoneBitsAt(10.0f, 10.0f), 0u);
    activeTerrain(); // 64 m across
    const auto pixel = [](int x, int y) { return static_cast<std::uint32_t>(y * 256 + x); };
    EXPECT_EQ(info->zoneBitsAt(10.0f, 20.0f), pixel(5, 10));
    EXPECT_EQ(info->zoneBitsAt(10.99f, 21.99f), pixel(5, 10)); // truncation
    EXPECT_EQ(info->zoneBitsAt(0.0f, 63.99f), pixel(0, 31));
    EXPECT_EQ(info->zoneBitsAt(-1.99f, 4.0f), pixel(0, 2)); // -0.995 truncates to 0
    EXPECT_EQ(info->zoneBitsAt(-2.0f, 4.0f), 0u);           // px = -1
    EXPECT_EQ(info->zoneBitsAt(64.0f, 4.0f), pixel(0, 3));  // px = 32: the next row's first pixel
    EXPECT_EQ(info->zoneBitsAt(66.0f, 4.0f), 0u);           // px = 33
    EXPECT_EQ(info->zoneBitsAt(4.0f, 64.0f), 0u);           // pz = 32: past the bitmap (OpenMA: 0)
    // The channels: Shallow Water is the low nibble, Impassable - All the
    // next one.
    EXPECT_EQ(info->isInZone(0, MATerrainInfo::ShallowWater, 30.0f, 4.0f), 15u);
    EXPECT_EQ(info->isInZone(0, MATerrainInfo::ImpassableAll, 62.0f, 0.0f), 1u);
    EXPECT_EQ(info->isInZone(0, MATerrainInfo::ImpassableAll, 30.0f, 0.0f), 0u);
    EXPECT_EQ(info->isInZone(0, MATerrainInfo::DeepWater, 30.0f, 4.0f), 0u); // no such channel
    EXPECT_EQ(info->isInZone(1, MATerrainInfo::ShallowWater, 30.0f, 4.0f), 0u);
    info->detach();
    m_lib.destroyEntityTree(*info);
}

// MA 0x00191140 TerrainLayer::ReadBitfield: without a bitfield the pixel,
// else (pixel & mask) >> (shift & 31).
TEST_F(TerrainEntities, ReadBitfield) {
    TerrainLayer layer("L");
    auto image = fmt::readPic(terrain_test::makeZoneBitmap(
        32, 2, [](int x, int y) { return static_cast<std::uint16_t>(0xa5c3 + x + y); }));
    ASSERT_TRUE(image);
    layer.setBitmap(std::make_unique<fmt::PicImage>(std::move(*image)));
    TerrainBitfield bf;
    bf.mask = 0xff00;
    bf.shift = 40; // & 31: 8
    EXPECT_EQ(layer.readBitfield(nullptr, 0, 0), 0xa5c3u);
    EXPECT_EQ(layer.readBitfield(&bf, 0, 0), 0xa5u);
    EXPECT_EQ(layer.readBitfield(nullptr, 3, 1), 0xa5c7u);
    EXPECT_EQ(layer.readBitfield(nullptr, 32, 0), 0xa5c4u); // the next row's first pixel
    EXPECT_EQ(layer.readBitfield(nullptr, 0, 2), 0u);       // OpenMA: past the bitmap
}

// MA 0x0019b240 (the bitfield record's constructor) and MA 0x0019b9e0 /
// 0x0019b300 (save and load round trip); MA 0x001916e0 (the layer's keys).
TEST_F(TerrainEntities, BitfieldDefaultsAndRoundTrip) {
    const TerrainBitfield fresh;
    EXPECT_EQ(fresh.nBits, 1);
    EXPECT_EQ(fresh.mask, 1u);
    EXPECT_EQ(fresh.shift, 0);
    EXPECT_TRUE(fresh.spread);
    EXPECT_EQ(fresh.colours.size(), 2u);

    TerrainBitfield bf;
    bf.name = "Deep Lava";
    bf.nBits = 2;
    bf.mask = 0x300;
    bf.shift = 8;
    bf.spread = false;
    bf.colours = {0xff0000ffu, 0x00ff00ffu, 0x12345678u};
    moe::PropertyBag bag;
    ASSERT_TRUE(bf.saveProperties(bag, "Impassable", 3));
    EXPECT_EQ(bag.get("ImpassableBF3Shift", Variant()).type(), moe::VariantType::UInt32);
    EXPECT_EQ(bag.get("ImpassableBF3Color1", Variant()).colour(), 0x12345678u); // the last colour
    TerrainBitfield back;
    ASSERT_TRUE(back.loadProperties(bag, "Impassable", 3));
    EXPECT_EQ(back.name, "Deep Lava");
    EXPECT_EQ(back.nBits, 2);
    EXPECT_EQ(back.mask, 0x300u);
    EXPECT_EQ(back.shift, 8);
    EXPECT_FALSE(back.spread);
    EXPECT_EQ(back.colours, (std::vector<std::uint32_t>{0xff0000ffu, 0x12345678u}));

    MATerrainInfo info;
    ASSERT_TRUE(info.loadProperties(infoBag()));
    moe::PropertyBag saved;
    ASSERT_TRUE(info.saveProperties(saved));
    EXPECT_EQ(saved.get("nTextures", Variant()).asInt32(), 1);
    EXPECT_EQ(saved.get("TextureName0", Variant()).asString(), "Impassable");
    EXPECT_EQ(saved.get("ImpassablenBits", Variant()).asInt32(), 16);
    EXPECT_EQ(saved.get("ImpassableWidth", Variant()).asInt32(), 32);
    EXPECT_EQ(saved.get("ImpassableHeight", Variant()).asInt32(), 32);
    EXPECT_EQ(saved.get("ImpassablenBitfields", Variant()).asInt32(), 2);
    EXPECT_EQ(saved.get("ImpassableBF1Name", Variant()).asString(), "impassable - all");
    EXPECT_TRUE(pending::wasReported(0x001fd710)); // the bitmap's blob is fmt's (pending)
}

// MA 0x0013c040 MATerrainInfo::CopyFrom, MA 0x00191fd0: the layers appended,
// the pixels copied unless the identity is kept (then cleared, same size).
TEST_F(TerrainEntities, InfoCopyFrom) {
    MATerrainInfo src;
    ASSERT_TRUE(src.loadProperties(infoBag()));
    MATerrainInfo copy;
    copy.copyFrom(src, false);
    ASSERT_EQ(copy.layers().size(), 1u);
    const TerrainLayer& a = *copy.layers()[0];
    EXPECT_EQ(a.name(), "Impassable");
    EXPECT_EQ(a.usedBits(), 8);
    ASSERT_EQ(a.bitfields().size(), 2u);
    EXPECT_EQ(a.bitfields()[0].name, "Shallow Water");
    EXPECT_EQ(a.bitmap()->bits, src.layers()[0]->bitmap()->bits);
    copy.copyFrom(src, true);
    ASSERT_EQ(copy.layers().size(), 2u); // appended
    const TerrainLayer& b = *copy.layers()[1];
    EXPECT_EQ(b.bitmap()->width, 32u);
    EXPECT_EQ(b.bitmap()->height, 32u);
    EXPECT_EQ(b.bitmap()->pixelFormat(), fmt::pic::kA4R4G4B4);
    EXPECT_EQ(b.readBitfield(nullptr, 5, 10), 0u);
}

// MA 0x0013bb30 (the PreActivate slot): true when every preloaded corporal
// pre-activates; nothing spawns without the templates.
TEST_F(TerrainEntities, InfoPreActivate) {
    auto* info = make<MATerrainInfo>("MATerrainInfo");
    EXPECT_TRUE(info->preActivate());
}
