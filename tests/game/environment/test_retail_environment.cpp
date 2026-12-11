// Unit G18 on the retail data (docs/parity/G18-weather.md): the MAEnvironment
// record of every level of Common.mgf loaded (MA 0x000da690
// LoadProperties) and compared with the record itself, saved again (MA
// 0x000d8350), and its precipitation template found in GlobalEntities.wdf as
// an MAPrecipitation; then Mission02 loaded through the entity library, its
// environment made by unit G18's factory. The reference values are read from
// the records. Skips without OPENMA_GAME_DATA.
#include "TestData.h"
#include "core/StringUtil.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeSystem.h"
#include "game/gui/ComponentColor.h"
#include "game/world/WorldTestSupport.h"
#include "game/world/environment/MAEnvironment.h"
#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/MgfArchive.h"

#include <format>
#include <iostream>
#include <map>
#include <optional>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::classId;
using moe::Variant;

namespace {

std::optional<moe::EntityStream> readStream(const vfs::MgfArchive& archive, std::size_t index) {
    const auto data = archive.openEntry(archive.entries()[index])->readAll();
    std::string error;
    auto stream = moe::readEntityStream(data, &error);
    EXPECT_TRUE(stream) << error;
    return stream;
}

std::string cString(const std::string& s) {
    return s.substr(0, s.find('\0'));
}

EnvColour colourOf(std::uint32_t packed) {
    const ColorF c = ColorF::fromPacked(packed);
    return {c.v[0], c.v[1], c.v[2], c.v[3]};
}

class RetailEnvironment : public game::test::WorldTest {};

} // namespace

TEST_F(RetailEnvironment, EveryLevelEnvironmentLoadsItsRecord) {
    MA_REQUIRE_GAME_DATA();
    const auto archive = ma::test::gameArchive("Common.mgf");
    ASSERT_TRUE(archive);

    // The templates of GlobalEntities.wdf by UID, with their class.
    std::map<std::uint32_t, std::uint32_t> templateClass;
    for (std::size_t i = 0; i < archive->entries().size(); ++i) {
        if (!str::iequals(archive->entryPath(i), "\\Templates\\GlobalEntities.wdf"))
            continue;
        const auto stream = readStream(*archive, i);
        ASSERT_TRUE(stream);
        for (const moe::EntityRecord& r : stream->entities)
            templateClass[r.makeBag().get("UID", Variant::makeUInt32(0)).asUInt32()] = r.classId;
    }
    ASSERT_FALSE(templateClass.empty());

    int levels = 0;
    int environments = 0;
    int rain = 0;
    int lightning = 0;
    for (std::size_t i = 0; i < archive->entries().size(); ++i) {
        const std::string path = archive->entryPath(i);
        if (!str::iendsWith(path, ".wdf") ||
            !(str::istartsWith(path, "\\Missions\\") || str::istartsWith(path, "\\Multiplay\\")))
            continue;
        SCOPED_TRACE(path);
        const auto stream = readStream(*archive, i);
        ASSERT_TRUE(stream);
        ++levels;
        int here = 0;
        for (const moe::EntityRecord& record : stream->entities) {
            if (record.classId != classId("MAEnvironment"))
                continue;
            ++here;
            ++environments;
            const moe::PropertyBag bag = record.makeBag();
            MAEnvironment env;
            ASSERT_TRUE(env.loadProperties(bag));
            const MAEnvironment defaults;
            auto f = [&](const char* key, float current) {
                return bag.get(key, Variant::makeFloat(current)).asFloat();
            };
            auto b = [&](const char* key, bool current) {
                return bag.get(key, Variant::makeInt32(current ? 1 : 0)).asInt32() != 0;
            };
            EXPECT_EQ(env.fogStart(), f("FogStart", defaults.fogStart()));
            EXPECT_EQ(env.fogEnd(), f("FogEnd", defaults.fogEnd()));
            EXPECT_EQ(env.fogOn(), b("FogOn", defaults.fogOn()));
            if (const moe::Variant* c = bag.find(moe::PropertyBag::hashKey("FogColor"))) {
                EXPECT_EQ(env.fogColour(), colourOf(c->asUInt32()));
            }
            if (const moe::Variant* c = bag.find(moe::PropertyBag::hashKey("LightAmbientColor"))) {
                EXPECT_EQ(env.ambientColor(), colourOf(c->asUInt32()));
            }
            EXPECT_EQ(env.enableRain(), b("EnableRain", false));
            EXPECT_EQ(env.lightFlash(), b("LightFlash", true));
            EXPECT_EQ(env.precipEffectId(), bag.get("PrecipEffectID", Variant::makeUInt32(0)).asUInt32());
            EXPECT_EQ(env.maxFlashes(), bag.get("MaxFlashes", Variant::makeUInt32(4)).asUInt32());
            EXPECT_EQ(env.shadowAlpha(), f("ShadowAlpha", defaults.shadowAlpha()));
            EXPECT_EQ(env.aiRange(), f("AIRange", defaults.aiRange()));
            EXPECT_EQ(env.windSpeed(), f("WindSpeed", defaults.windSpeed()));
            EXPECT_EQ(env.lightMapName(),
                      cString(bag.get("LightMapName", Variant::makeString("")).asString()));
            EXPECT_EQ(env.zoneCooling(MAEnvironment::kZoneLava), f("CoolingLava", 0.0f));
            EXPECT_EQ(env.zoneSpeed(MAEnvironment::kZoneDeep), f("SpeedDeep", 100.0f));
            const bool shadows = b("EnableShadows", true);
            const std::int32_t type = bag.get("EnvironmentMaxShadowType", Variant::makeInt32(2)).asInt32();
            EXPECT_EQ(env.maxShadowType(), shadows && type == 0 ? 2 : type);

            // Saved again, the scalars come back as they were read.
            moe::PropertyBag out;
            ASSERT_TRUE(env.saveProperties(out));
            for (const char* key :
                 {"FogStart", "FogEnd", "BlinnDistance", "NoShadowDistance", "ShadowAlpha", "MaxShadowAngle",
                  "WindSpeed", "AIRange", "CoolingShallow", "DamageLava", "JumpDeep", "SpeedWaterway"}) {
                if (bag.find(moe::PropertyBag::hashKey(key)) != nullptr) {
                    EXPECT_EQ(out.get(key, Variant()).asFloat(), bag.get(key, Variant()).asFloat()) << key;
                }
            }
            for (const char* key : {"PrecipEffectID", "MaxFlashes", "FlashTimeMax", "FlashTimeMin",
                                    "InstanceTimeMin", "InstanceTimeMax"}) {
                if (bag.find(moe::PropertyBag::hashKey(key)) != nullptr) {
                    EXPECT_EQ(out.get(key, Variant()).asUInt32(), bag.get(key, Variant()).asUInt32()) << key;
                }
            }

            if (env.enableRain() && env.precipEffectId() != 0) {
                ++rain;
                const auto it = templateClass.find(env.precipEffectId());
                ASSERT_NE(it, templateClass.end()) << std::format("{:#x}", env.precipEffectId());
                EXPECT_EQ(it->second, classId("MAPrecipitation"));
            }
            if (env.lightFlash()) {
                ++lightning;
                std::cout << std::format("  {}: LightFlash, {} flashes, {}-{} ms between bursts\n", path,
                                         env.maxFlashes(), env.flashTimeMin(), env.flashTimeMax());
            }
        }
        // MAEnvironment::Validate: at most one per level.
        EXPECT_LE(here, 1);
    }
    std::cout << std::format("  {} levels, {} environments, {} with precipitation, {} with lightning\n",
                             levels, environments, rain, lightning);
    EXPECT_GT(levels, 40);
    EXPECT_GT(environments, 40);
    EXPECT_GT(rain, 0);
    EXPECT_GT(lightning, 0);
    // The globals back to the executable's values for the other tests.
    moe::PropertyBag reset;
    reset.set("RainEffect", Variant::makeInt32(0));
    reset.set("EnableMechDarken", Variant::makeInt32(1));
    MAEnvironment().loadProperties(reset);
}

// Mission02 (rain and lightning) loaded through the entity library: the
// root's environment is an MAEnvironment (unit G18's factory) with the
// record's settings.
TEST_F(RetailEnvironment, Mission02LoadsAnEnvironment) {
    MA_REQUIRE_GAME_DATA();
    vfs::GameSource source = *ma::test::gameSource();
    std::string error;
    std::vector<std::string> packages = vfs::bootPackagePaths();
    packages.push_back("D:\\Mission02.mgf");
    const auto files = vfs::mountPackages(source, packages, false, &error);
    ASSERT_TRUE(files) << error;
    engine::MoeSystem global;
    ASSERT_TRUE(global.createLibrary());
    global.setFileManager(files.get());
    ASSERT_TRUE(global.loadRoot("\\Templates\\GlobalEntities.wdf"));
    engine::MoeSystem level;
    ASSERT_TRUE(level.createLibrary());
    level.setFileManager(files.get());
    engine::MoeEntityLibrary& lib = *level.library();
    lib.setTemplateLibrary(global.library());
    ASSERT_TRUE(level.loadRoot("\\Missions\\Mission02.wdf"));
    ASSERT_NE(lib.root(), nullptr);
    MAEnvironment* env = nullptr;
    for (engine::MoeEntity* c = lib.root()->child(); c != nullptr; c = c->sibling()) {
        if (c->isKindOf(classId("MAEnvironment"))) {
            ASSERT_EQ(env, nullptr) << "one environment per level";
            env = static_cast<MAEnvironment*>(c);
        }
    }
    ASSERT_NE(env, nullptr);
    EXPECT_TRUE(env->isExactly(classId("MAEnvironment")));
    std::cout << std::format("  Mission02: rain {} (template {:#x}), LightFlash {}, fog {} {}-{}, map '{}'\n",
                             env->enableRain(), env->precipEffectId(), env->lightFlash(), env->fogOn(),
                             env->fogStart(), env->fogEnd(), env->lightMapName());
    EXPECT_TRUE(env->enableRain());
    EXPECT_NE(env->precipEffectId(), 0u);
    EXPECT_TRUE(env->lightFlash());
    moe::PropertyBag reset;
    reset.set("RainEffect", Variant::makeInt32(0));
    reset.set("EnableMechDarken", Variant::makeInt32(1));
    MAEnvironment().loadProperties(reset);
}
